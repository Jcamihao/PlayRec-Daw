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
    void setAdvanceOnLaunch(bool advance) override { advance_ = advance; }
    int selectedScene() const override { return selected_; }
    Status launchSelectedScene() override { return launchScene(selected_); }
    Result<int> sceneCount() const override;
    Result<Quantisation> quantisation() const override;
    Result<std::vector<SlotLaunch>> launches() const override;
    Result<std::vector<Id>> tracksInSession() const override;

private:
    EngineContext& context_;
    bool advance_ = false;
    int selected_ = 0;
};
}  // namespace daw
