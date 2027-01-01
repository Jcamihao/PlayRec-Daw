#pragma once

#include "core/Status.h"
#include "core/Update.h"

#include <atomic>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace daw {
struct UpdaterConfig {
    std::string manifestUrl;     // a assinatura fica no mesmo endereço, com ".sig" no fim
    std::string publicKeyHex;    // ECDSA P-256, X e Y (128 hexadecimais)
    std::string currentVersion;
    bool allowLocalHttp = false;  // só nos testes: http em 127.0.0.1
};

// Procura, baixa e executa a atualização. Nada é executado sem a assinatura do dono conferida.
// As chamadas bloqueiam (rede): usar fora da thread da janela.
class Updater {
public:
    explicit Updater(UpdaterConfig config) : config_(std::move(config)) {}

    // nullopt: já está na versão mais nova (versão igual ou menor nunca é oferecida).
    Result<std::optional<update::Manifest>> check(const std::atomic<bool>& cancel) const;
    // Baixa o Setup do manifesto (vindo de check) e confere tamanho e SHA-256.
    Result<std::filesystem::path> download(const update::Manifest& manifest, const std::filesystem::path& folder,
                                           const std::function<void(std::uint64_t, std::uint64_t)>& progress,
                                           const std::atomic<bool>& cancel) const;
    // Confere de novo, com o arquivo travado para escrita, e executa.
    Status launch(const update::Manifest& manifest, const std::filesystem::path& setup, const std::wstring& arguments) const;

private:
    UpdaterConfig config_;
};
}  // namespace daw
