#pragma once

#include <string>

namespace daw {
struct PluginDesc {
    std::string identifier;
    std::string name;
    bool instrument;
    std::string manufacturer{};  // fabricante e categoria do VST3, para agrupar no navegador
    std::string category{};
    std::string file{};  // caminho do .vst3, para achar a linha na pasta de Lugares
};
}  // namespace daw
