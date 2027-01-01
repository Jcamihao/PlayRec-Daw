#include "engine/Updater.h"

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <bcrypt.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <winhttp.h>

#include <cstring>
#include <memory>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")

namespace daw {
namespace {
struct HttpCloser {
    void operator()(void* handle) const { WinHttpCloseHandle(handle); }
};
using Http = std::unique_ptr<void, HttpCloser>;

struct HandleCloser {
    void operator()(void* handle) const { CloseHandle(handle); }
};
using Handle = std::unique_ptr<void, HandleCloser>;

std::wstring widen(const std::string& text)
{
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
    return out;
}

bool allowedAddress(const std::wstring& url, bool allowLocalHttp)
{
    return url.starts_with(L"https://") || (allowLocalHttp && url.starts_with(L"http://127.0.0.1:"));
}

using Sink = std::function<bool(const char*, std::size_t)>;  // false: parar

// GET por HTTPS. O WinHTTP segue redirecionamentos, mas nunca de HTTPS para HTTP.
Status get(const std::string& address, bool allowLocalHttp, const std::atomic<bool>& cancel, const Sink& sink)
{
    const auto url = widen(address);
    if (!allowedAddress(url, allowLocalHttp)) {
        return Error{"endereço de atualização sem HTTPS"};
    }
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts)) {
        return Error{"endereço de atualização inválido"};
    }
    const std::wstring host{parts.lpszHostName, parts.dwHostNameLength};
    const std::wstring path = std::wstring{parts.lpszUrlPath, parts.dwUrlPathLength}
                              + std::wstring{parts.lpszExtraInfo, parts.dwExtraInfoLength};
    const Http session{WinHttpOpen(L"PlayRecDAW", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session) {
        return Error{"rede indisponível"};
    }
    WinHttpSetTimeouts(session.get(), 5000, 5000, 10000, 10000);
    const Http connection{WinHttpConnect(session.get(), host.c_str(), parts.nPort, 0)};
    const Http request{connection ? WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, nullptr, nullptr,
                                                       parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0)
                                  : nullptr};
    if (!request) {
        return Error{"rede indisponível"};
    }
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    if (!WinHttpSetOption(request.get(), WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy))
        || !WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0)
        || !WinHttpReceiveResponse(request.get(), nullptr)) {
        return Error{"não foi possível conectar ao servidor de atualização"};
    }
    DWORD code = 0;
    DWORD size = sizeof(code);
    if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &size,
                             nullptr)
        || code != 200) {
        return Error{"o servidor de atualização respondeu " + std::to_string(code)};
    }
    wchar_t final[4096];
    DWORD finalSize = sizeof(final);
    if (!WinHttpQueryOption(request.get(), WINHTTP_OPTION_URL, final, &finalSize) || !allowedAddress(final, allowLocalHttp)) {
        return Error{"redirecionamento para endereço sem HTTPS recusado"};
    }
    std::vector<char> block(64 * 1024);
    for (;;) {
        if (cancel) {
            return Error{"cancelado"};
        }
        DWORD read = 0;
        if (!WinHttpReadData(request.get(), block.data(), static_cast<DWORD>(block.size()), &read)) {
            return Error{"a conexão caiu durante o download"};
        }
        if (read == 0) {
            return std::monostate{};
        }
        if (!sink(block.data(), read)) {
            return Error{"resposta maior que o esperado"};
        }
    }
}

Result<std::string> getText(const std::string& url, bool allowLocalHttp, const std::atomic<bool>& cancel)
{
    std::string out;
    const auto status = get(url, allowLocalHttp, cancel, [&out](const char* data, std::size_t size) {
        out.append(data, size);
        return out.size() <= 64 * 1024;
    });
    if (!status.ok()) {
        return status.error();
    }
    return out;
}

class Sha256 {
public:
    Sha256() { BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash_, nullptr, 0, nullptr, 0, 0); }
    ~Sha256() { BCryptDestroyHash(hash_); }
    Sha256(const Sha256&) = delete;
    Sha256& operator=(const Sha256&) = delete;
    void add(const char* data, std::size_t size)
    {
        BCryptHashData(hash_, reinterpret_cast<PUCHAR>(const_cast<char*>(data)), static_cast<ULONG>(size), 0);
    }
    std::array<UCHAR, 32> finish()
    {
        std::array<UCHAR, 32> out{};
        BCryptFinishHash(hash_, out.data(), static_cast<ULONG>(out.size()), 0);
        return out;
    }

private:
    BCRYPT_HASH_HANDLE hash_ = nullptr;
};

std::string hex(const std::array<UCHAR, 32>& bytes)
{
    std::string out;
    for (const auto byte : bytes) {
        out += "0123456789abcdef"[byte >> 4];
        out += "0123456789abcdef"[byte & 15];
    }
    return out;
}

std::vector<UCHAR> decode(const std::string& text, DWORD format)
{
    DWORD size = 0;
    if (!CryptStringToBinaryA(text.c_str(), 0, format, nullptr, &size, nullptr, nullptr)) {
        return {};
    }
    std::vector<UCHAR> out(size);
    if (!CryptStringToBinaryA(text.c_str(), 0, format, out.data(), &size, nullptr, nullptr)) {
        return {};
    }
    out.resize(size);
    return out;
}

// ECDSA P-256 sobre o SHA-256 do texto inteiro do manifesto.
bool signedByOwner(const std::string& text, const std::string& signatureBase64, const std::string& publicKeyHex)
{
    const auto point = decode(publicKeyHex, CRYPT_STRING_HEXRAW);
    auto signature = decode(signatureBase64, CRYPT_STRING_BASE64);
    if (point.size() != 64 || signature.size() != 64) {
        return false;
    }
    std::vector<UCHAR> blob(sizeof(BCRYPT_ECCKEY_BLOB) + point.size());
    const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
    std::memcpy(blob.data(), &header, sizeof(header));
    std::memcpy(blob.data() + sizeof(header), point.data(), point.size());
    BCRYPT_KEY_HANDLE key = nullptr;
    if (!BCRYPT_SUCCESS(BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, blob.data(),
                                            static_cast<ULONG>(blob.size()), 0))) {
        return false;
    }
    Sha256 sha;
    sha.add(text.data(), text.size());
    auto digest = sha.finish();
    const bool ok = BCRYPT_SUCCESS(BCryptVerifySignature(key, nullptr, digest.data(), static_cast<ULONG>(digest.size()),
                                                         signature.data(), static_cast<ULONG>(signature.size()), 0));
    BCryptDestroyKey(key);
    return ok;
}
}  // namespace

Result<std::optional<update::Manifest>> Updater::check(const std::atomic<bool>& cancel) const
{
    const auto text = getText(config_.manifestUrl, config_.allowLocalHttp, cancel);
    if (!text.ok()) {
        return text.error();
    }
    const auto signature = getText(config_.manifestUrl + ".sig", config_.allowLocalHttp, cancel);
    if (!signature.ok()) {
        return signature.error();
    }
    if (!signedByOwner(text.value(), signature.value(), config_.publicKeyHex)) {
        return Error{"a assinatura da atualização não confere; nada foi baixado"};
    }
    const auto manifest = update::parseManifest(text.value());
    if (!manifest.ok()) {
        return manifest.error();
    }
    if (!update::isNewer(manifest.value().version, config_.currentVersion)) {
        return std::optional<update::Manifest>{};
    }
    return std::optional<update::Manifest>{manifest.value()};
}

Result<std::filesystem::path> Updater::download(const update::Manifest& manifest, const std::filesystem::path& folder,
                                                const std::function<void(std::uint64_t, std::uint64_t)>& progress,
                                                const std::atomic<bool>& cancel) const
{
    if (!update::isNewer(manifest.version, config_.currentVersion)) {
        return Error{"versão igual ou anterior: recusada"};
    }
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    const auto target = folder / manifest.file;
    std::filesystem::remove(target, error);
    Handle file{CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (file.get() == INVALID_HANDLE_VALUE) {
        return Error{"não foi possível gravar a atualização"};
    }
    Sha256 sha;
    std::uint64_t done = 0;
    const auto url = config_.manifestUrl.substr(0, config_.manifestUrl.rfind('/') + 1) + manifest.file;
    const auto status = get(url, config_.allowLocalHttp, cancel, [&](const char* data, std::size_t size) {
        done += size;
        DWORD written = 0;
        if (done > manifest.size || !WriteFile(file.get(), data, static_cast<DWORD>(size), &written, nullptr) || written != size) {
            return false;
        }
        sha.add(data, size);
        progress(done, manifest.size);
        return true;
    });
    const bool matches = status.ok() && done == manifest.size && hex(sha.finish()) == manifest.sha256;
    if (!matches) {
        file.reset();
        std::filesystem::remove(target, error);
        if (!status.ok()) {
            return status.error();
        }
        return Error{"o arquivo baixado não confere com a release assinada e foi apagado"};
    }
    return target;
}

Status Updater::launch(const update::Manifest& manifest, const std::filesystem::path& setup,
                       const std::wstring& arguments) const
{
    if (!update::isNewer(manifest.version, config_.currentVersion)) {
        return Error{"versão igual ou anterior: recusada"};
    }
    // Só leitura compartilhada: ninguém troca o arquivo entre a conferência e a execução.
    const Handle file{CreateFileW(setup.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)};
    if (file.get() == INVALID_HANDLE_VALUE) {
        return Error{"a atualização baixada não está mais lá"};
    }
    Sha256 sha;
    std::vector<char> block(64 * 1024);
    std::uint64_t total = 0;
    DWORD read = 0;
    while (ReadFile(file.get(), block.data(), static_cast<DWORD>(block.size()), &read, nullptr) && read > 0) {
        sha.add(block.data(), read);
        total += read;
    }
    if (total != manifest.size || hex(sha.finish()) != manifest.sha256) {
        return Error{"a atualização baixada foi alterada: não vai ser executada"};
    }
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOASYNC;
    info.lpVerb = L"open";
    info.lpFile = setup.c_str();
    info.lpParameters = arguments.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info)) {
        return Error{"a atualização não foi iniciada (permissão negada?)"};
    }
    return std::monostate{};
}
}  // namespace daw
