#pragma once

#include <string>

namespace daw {
struct PluginDesc {
    std::string identifier;
    std::string name;
    bool instrument;
    std::string manufacturer{};  // fabricante e categoria do VST3, para agrupar no navegador
    std::string category{};
};
}  // namespace daw
