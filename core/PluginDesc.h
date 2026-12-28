#pragma once

#include <string>

namespace daw {
struct PluginDesc {
    std::string identifier;
    std::string name;
    bool instrument;
};
}  // namespace daw
