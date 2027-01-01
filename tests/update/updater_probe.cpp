// Chamado por teste_updater.py: procura, baixa e confere contra um servidor local falso.
// daw_update_probe <url do manifesto> <chave pública> <versão atual> <pasta> [producao]
#include "engine/Updater.h"

#include <cstdio>
#include <fstream>
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc < 5) {
        return 2;
    }
    const daw::Updater updater{{argv[1], argv[2], argv[3], argc < 6}};
    const std::atomic<bool> cancel{false};
    const auto found = updater.check(cancel);
    if (!found.ok()) {
        std::cout << "ERRO " << found.error().message << '\n';
        return 1;
    }
    if (!found.value()) {
        std::cout << "ATUAL\n";
        return 0;
    }
    const auto setup = updater.download(*found.value(), argv[4], [](std::uint64_t, std::uint64_t) {}, cancel);
    if (!setup.ok()) {
        std::cout << "ERRO " << setup.error().message << '\n';
        return 1;
    }
    std::cout << "BAIXADO " << found.value()->version << '\n';
    // Alterado depois do download: launch tem de recusar (nada é executado).
    std::ofstream(setup.value(), std::ios::app) << "x";
    const auto launched = updater.launch(*found.value(), setup.value(), L"");
    std::cout << (launched.ok() ? "EXECUTOU\n" : "RECUSADO " + launched.error().message + "\n");
    return 0;
}
