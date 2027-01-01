#pragma once

#include "core/ports/IProject.h"
#include "engine/Conversions.h"

namespace daw {
class EngineContext;

class TracktionProject : public IProject {
public:
    explicit TracktionProject(EngineContext& context) : context_(context) {}

    Status create(const std::filesystem::path& path) override;
    Status open(const std::filesystem::path& path) override;
    Status save() override;
    Status saveCopy(const std::filesystem::path& file) override;
    Status createUntitled() override;
    Status saveAs(const std::filesystem::path& path, bool overwrite) override;
    bool isUntitled() const override;
    Status close() override;
    std::vector<std::string> takeSaveWarnings() override;
    Result<std::filesystem::path> exportFolder() const override;
    bool hasUnsavedChanges() const override;
    Result<std::filesystem::path> path() const override;
    void addListener(IChangeListener& listener) override;
    void removeListener(IChangeListener& listener) override;

private:
    Status write(tracktion::Edit& edit, const juce::File& file, bool structured);
    void markSaved(tracktion::Edit& edit);

    EngineContext& context_;
    std::vector<std::string> warnings_;  // arquivos que o último salvar não levou para a pasta
};
}  // namespace daw
