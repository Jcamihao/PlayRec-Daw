#include "core/PluginFolders.h"

#include <cstdio>
#include <cstdlib>

using namespace daw;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FALHOU: %s\n", what);
        std::exit(1);
    }
}

int main()
{
    const auto unique = uniquePlugins({{"a", "TONEX", false, "IK"}, {"b", "tonex", false, "ik"}, {"c", "TONEX", true, "IK"}});
    check(unique.size() == 2 && unique[0].identifier == "a", "duas pastas, um plugin; instrumento é outro");
    check(onlyVst2(0, 3) && !onlyVst2(1, 3) && !onlyVst2(0, 0), "só dll");
    check(scanSummary(0, {}) == "Nenhum plugin VST3 encontrado.", "vazio");
    check(scanSummary(1, {}) == "1 plugin VST3 encontrado.", "singular");
    check(scanSummary(2, {"VSTPlugins"}).find("VST2") != std::string::npos, "aviso de VST2");
    std::puts("ok");
}
