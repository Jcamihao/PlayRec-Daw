#pragma once

#include "core/ports/IClips.h"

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
    Result<std::vector<ClipInfo>> list() const override;

private:
    EngineContext& context_;
};
}  // namespace daw
