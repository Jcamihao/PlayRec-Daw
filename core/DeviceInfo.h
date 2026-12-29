#pragma once

#include <string>

namespace daw {
struct DeviceInfo {
    std::string name;
    bool input;
    bool midi;
};
}  // namespace daw
