#pragma once

#include "core/ports/IClips.h"

#include <optional>

namespace daw {
class EngineContext;

class TracktionClips : public IClips {
public:
    explicit TracktionClips(EngineContext& context) : context_(context) {}

    Result<Id> importAudio(Id track, const std::filesystem::path& file, Beats at) override;
    Result<Id> addMidi(Id track, Beats at, Beats length) override;
    Status move(Id clip, Id track, Beats at) override;
    Result<Id> split(Id clip, Beats at) override;
    Status remove(Id clip) override;
    Status removeAll(const std::vector<Id>& clips) override;
    Status setColour(Id clip, std::optional<Colour> colour) override;
    Result<Id> consolidate(const std::vector<Id>& clips) override;
    Result<std::vector<ClipInfo>> list() const override;

private:
    EngineContext& context_;
};
}  // namespace daw
