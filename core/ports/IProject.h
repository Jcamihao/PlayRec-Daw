#pragma once

#include "core/Result.h"
#include "core/Status.h"
#include "core/ports/IChangeListener.h"
#include <filesystem>

namespace daw {
class IProject {
public:
    virtual ~IProject() = default;
    virtual Status create(const std::filesystem::path& path) = 0;
    virtual Status open(const std::filesystem::path& path) = 0;
    virtual Status save() = 0;
    virtual Status close() = 0;
    virtual bool hasUnsavedChanges() const = 0;  // false sem projeto aberto
    virtual Result<std::filesystem::path> path() const = 0;  // arquivo do projeto aberto
    virtual void addListener(IChangeListener& listener) = 0;
    virtual void removeListener(IChangeListener& listener) = 0;
};
}  // namespace daw
