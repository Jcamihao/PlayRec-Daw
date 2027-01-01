// Versão e manifesto da atualização (core/Update.h).
// cl /std:c++20 /EHsc /utf-8 /I. tests/update_test.cpp
#include "core/Update.h"

#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FALHA " << what << '\n';
        ++failures;
    }
}
}  // namespace

int main()
{
    using daw::update::isNewer;
    using daw::update::parseManifest;
    check(isNewer("0.2.0", "0.1.0") && isNewer("0.10.0", "0.9.9") && isNewer("1.0.0", "0.99.99"), "maior");
    check(!isNewer("0.1.0", "0.1.0") && !isNewer("0.0.9", "0.1.0"), "igual e downgrade");
    check(!isNewer("1.0", "0.1.0") && !isNewer("v1.0.0", "0.1.0") && !isNewer("1.0.0-beta", "0.1.0")
              && !isNewer("1.0.-1", "0.1.0"),
          "formato");
    const std::string hash(64, 'a');
    const std::string good = "playrec-update 1\r\nversion=0.2.0\nfile=Setup-0.2.0.exe\nsize=10\nsha256=" + hash
                             + "\nnotes=um\nnotes=dois\n";
    const auto parsed = parseManifest(good);
    check(parsed.ok() && parsed.value().version == "0.2.0" && parsed.value().size == 10 && parsed.value().notes == "um\ndois\n",
          "manifesto");
    for (const auto* name : {"..\\x.exe", "a/b.exe", "http://x.exe", ".x.exe", "x.bat", ""}) {
        const auto bad = "playrec-update 1\nversion=0.2.0\nfile=" + std::string{name} + "\nsize=10\nsha256=" + hash;
        check(!parseManifest(bad).ok(), "nome de arquivo");
    }
    check(!parseManifest("outra coisa").ok(), "cabeçalho");
    check(!parseManifest("playrec-update 1\nversion=0.2.0\nfile=a.exe\nsize=0\nsha256=" + hash).ok(), "tamanho");
    std::cout << (failures == 0 ? "ok\n" : "falhou\n");
    return failures == 0 ? 0 : 1;
}
