#pragma once

#include "core/Status.h"
#include <filesystem>

namespace daw {
class IExporter {
public:
    virtual ~IExporter() = default;
    virtual Status exportWav(const std::filesystem::path& file) = 0;
};
}  // namespace daw
