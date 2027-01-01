#pragma once

#include <filesystem>
#include <string>

namespace daw {
// Zona de sampler: arquivo tocado para as notas entre low e high; root é a nota de altura original.
struct SamplerZone {
    int index = 0;
    std::filesystem::path file;
    int low = 0;
    int root = 0;
    int high = 0;
};

constexpr int kMaxSamplerZones = 64;

inline bool validZoneNotes(int low, int root, int high)
{
    return low >= 0 && high <= 127 && low <= root && root <= high;
}
}  // namespace daw
