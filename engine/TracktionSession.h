#pragma once

#include "core/ports/ISession.h"

namespace daw {
class EngineContext;

class TracktionSession : public ISession {
public:
    explicit TracktionSession(EngineContext& context) : context_(context) {}

    Status ensureScenes(int count) override;
    Result<Id> addMidiClip(Id track, int scene, Beats length) override;
    Result<Id> importAudio(Id track, int scene, const std::filesystem::path& file) override;
    Status launchClip(Id track, int scene) override;
    Status launchScene(int scene) override;
    Status stopTrack(Id track) override;
    Status stopAll() override;
    Status setQuantisation(Quantisation quantisation) override;

private:
    EngineContext& context_;
};
}  // namespace daw
