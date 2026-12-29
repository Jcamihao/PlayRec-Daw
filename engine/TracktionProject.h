#pragma once

#include "core/ports/IProject.h"

namespace daw {
class EngineContext;

class TracktionProject : public IProject {
public:
    explicit TracktionProject(EngineContext& context) : context_(context) {}

    Status create(const std::filesystem::path& path) override;
    Status open(const std::filesystem::path& path) override;
    Status save() override;
    Status createUntitled() override;
    Status saveAs(const std::filesystem::path& path, bool overwrite) override;
    bool isUntitled() const override;
    Status close() override;
    bool hasUnsavedChanges() const override;
    Result<std::filesystem::path> path() const override;
    void addListener(IChangeListener& listener) override;
    void removeListener(IChangeListener& listener) override;

private:
    EngineContext& context_;
};
}  // namespace daw
