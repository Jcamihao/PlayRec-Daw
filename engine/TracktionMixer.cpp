#include "engine/TracktionMixer.h"

#include "engine/MixerParameters.h"
#include "engine/Tracks.h"

namespace daw {
namespace {
// O fader do Tracktion termina em +6 dB, abaixo do limite do GainDb.
constexpr double kMaximumFaderDb = 6.0;

Status checkFaderRange(GainDb gain)
{
    if (gain.value() > kMaximumFaderDb) {
        return Error{"ganho máximo é +6 dB"};
    }
    return success();
}

float toSliderPosition(GainDb gain)
{
    return tracktion::decibelsToVolumeFaderPosition(static_cast<float>(gain.value()));
}

template <class Operation>
Status withVolumePlugin(const EngineContext& context, Id id, Operation&& operation)
{
    return withTrack(context, id, [&operation](tracktion::Edit& edit, tracktion::AudioTrack& track) -> Status {
        auto* plugin = track.getVolumePlugin();
        if (plugin == nullptr) {
            return Error{"faixa sem controle de volume"};
        }
        return operation(edit, *plugin);
    });
}
}  // namespace

Status TracktionMixer::setGain(Id track, GainDb gain)
{
    return withVolumePlugin(context_, track,
                            [this, gain](tracktion::Edit& edit, tracktion::VolumeAndPanPlugin& plugin) {
        const auto inRange = checkFaderRange(gain);
        if (!inRange.ok()) {
            return inRange;
        }
        context_.beginChange(edit);
        writeVolume(plugin, toSliderPosition(gain));
        return success();
    });
}

Status TracktionMixer::setPan(Id track, Pan pan)
{
    return withVolumePlugin(context_, track,
                            [this, pan](tracktion::Edit& edit, tracktion::VolumeAndPanPlugin& plugin) {
        context_.beginChange(edit);
        writePan(plugin, static_cast<float>(pan.value()));
        return success();
    });
}

Status TracktionMixer::setMute(Id track, bool muted)
{
    return setTrackFlag(track, "mute", muted);
}

Status TracktionMixer::setSolo(Id track, bool soloed)
{
    return setTrackFlag(track, "solo", soloed);
}

Status TracktionMixer::setMasterGain(GainDb gain)
{
    return context_.withEdit([this, gain](tracktion::Edit& edit) -> Status {
        const auto inRange = checkFaderRange(gain);
        if (!inRange.ok()) {
            return inRange;
        }
        const auto master = edit.getMasterVolumePlugin();
        if (master == nullptr) {
            return Error{"projeto sem volume master"};
        }
        context_.beginChange(edit);
        writeVolume(*master, toSliderPosition(gain));
        return success();
    });
}

// setMute/setSolo do Tracktion não usam UndoManager: escrever no estado para ter undo.
Status TracktionMixer::setTrackFlag(Id id, const char* property, bool enabled)
{
    return withTrack(context_, id, [this, property, enabled](tracktion::Edit& edit, tracktion::AudioTrack& track) {
        context_.beginChange(edit);
        track.state.setProperty(juce::Identifier{property}, enabled, &edit.getUndoManager());
        return success();
    });
}
}  // namespace daw
