#pragma once

#include "core/PluginDesc.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <string>
#include <tuple>
#include <vector>

// Scan de plugins nas pastas do usuário: o que mostrar e o que dizer. Puro.
namespace daw {
// O mesmo plugin instalado em duas pastas aparece uma vez (a primeira).
inline std::vector<PluginDesc> uniquePlugins(std::vector<PluginDesc> plugins)
{
    const auto lower = [](std::string text) {
        std::transform(text.begin(), text.end(), text.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return text;
    };
    std::set<std::tuple<std::string, std::string, bool>> seen;
    std::erase_if(plugins, [&](const PluginDesc& plugin) {
        return !seen.insert({lower(plugin.name), lower(plugin.manufacturer), plugin.instrument}).second;
    });
    return plugins;
}

// Pasta sem nenhum .vst3 mas com .dll: é VST2, que o app não abre.
inline bool onlyVst2(int vst3, int dll) { return vst3 == 0 && dll > 0; }

inline std::string scanSummary(std::size_t found, const std::vector<std::string>& vst2Folders)
{
    std::string text = found == 0 ? std::string{"Nenhum plugin VST3 encontrado."}
                                  : std::to_string(found) + (found == 1 ? " plugin VST3 encontrado." : " plugins VST3 encontrados.");
    for (const auto& folder : vst2Folders) {
        text += " A pasta " + folder + " só tem .dll (VST2), que não é suportado.";
    }
    return text;
}
}  // namespace daw
