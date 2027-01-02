#pragma once

#include "core/ports/ITracks.h"

namespace daw {
class EngineContext;

class TracktionTracks : public ITracks {
public:
    explicit TracktionTracks(EngineContext& context) : context_(context) {}

    Result<Id> add(TrackKind kind, const std::string& name) override;
    Status addForInputs(const std::vector<ChannelTrack>& tracks) override;
    Status remove(Id track) override;
    Status removeAll(const std::vector<Id>& tracks) override;
    Status rename(Id track, const std::string& name) override;
    Status move(Id track, int index) override;
    Status arm(Id track, bool armed) override;
    Status setColour(Id track, std::optional<Colour> colour) override;
    Status setIcon(Id track, std::optional<std::string> icon) override;
    Status setInput(Id track, std::optional<std::string> device) override;
    Status setMonitor(Id track, MonitorMode mode) override;
    Result<std::vector<TrackInfo>> list() const override;

private:
    EngineContext& context_;
};
}  // namespace daw
