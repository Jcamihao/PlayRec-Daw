#pragma once

#include "core/ports/IPlugins.h"

namespace daw {
class EngineContext;

// Hospedagem de VST3.
class TracktionPlugins : public IPlugins {
public:
    explicit TracktionPlugins(EngineContext& context) : context_(context) {}

    Result<std::vector<PluginDesc>> scan(const std::vector<std::filesystem::path>& extra) override;
    std::vector<PluginDesc> known() const override;
    Result<Id> load(Id track, const std::string& identifier) override;
    Status remove(Id plugin) override;
    Status showWindow(Id plugin) override;
    Result<std::vector<PluginInfo>> list(Id track) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
