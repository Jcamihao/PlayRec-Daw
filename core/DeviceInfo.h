#pragma once

#include <string>

namespace daw {
struct DeviceInfo {
    std::string name;
    bool input;
    bool midi;
    bool enabled = false;  // só entradas MIDI: já ligada
};
}  // namespace daw
