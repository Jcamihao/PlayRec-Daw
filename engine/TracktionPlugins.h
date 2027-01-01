#pragma once

#include "core/ports/IPlugins.h"

#include <atomic>
#include <mutex>
#include <set>
#include <thread>

namespace daw {
class EngineContext;

// Hospedagem de VST3.
class TracktionPlugins : public IPlugins {
public:
    explicit TracktionPlugins(EngineContext& context) : context_(context) {}
    ~TracktionPlugins() override;

    Status startScan(const std::vector<std::filesystem::path>& extra) override;
    ScanProgress scanProgress() const override;
    void cancelScan() override;
    std::vector<std::filesystem::path> blocked() const override;
    void unblock(const std::filesystem::path& file) override;
    void showOnlyTrackWindows(Id track) override;
    void closeOtherWindows(Id plugin) override;

    Result<std::vector<PluginDesc>> scan(const std::vector<std::filesystem::path>& extra) override;
    std::vector<PluginDesc> known() const override;
    Result<Id> load(Id track, const std::string& identifier) override;
    Status remove(Id plugin) override;
    Status showWindow(Id plugin) override;
    Result<std::vector<PluginInfo>> list(Id track) const override;

private:
    EngineContext& context_;
    std::thread scanThread_;
    std::atomic<bool> scanning_{false}, cancel_{false};
    mutable std::mutex progressMutex_;
    ScanProgress progress_;
    std::set<Id> hiddenWindows_;  // fechadas por troca de faixa: reabrem quando a faixa volta
};
}  // namespace daw
