#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Quantisation.h"
#include "core/Result.h"
#include "core/Status.h"
#include <filesystem>

namespace daw {
class ISession {
public:
    virtual ~ISession() = default;
    virtual Status ensureScenes(int count) = 0;
    virtual Result<Id> addMidiClip(Id track, int scene, Beats length) = 0;
    virtual Result<Id> importAudio(Id track, int scene, const std::filesystem::path& file) = 0;
    virtual Status launchClip(Id track, int scene) = 0;
    virtual Status launchScene(int scene) = 0;
    virtual Status stopTrack(Id track) = 0;
    virtual Status stopAll() = 0;
    virtual Status setQuantisation(Quantisation quantisation) = 0;
};
}  // namespace daw
