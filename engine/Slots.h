#pragma once

#include "engine/EngineContext.h"

#include <optional>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Chama a operação para cada clipe de slot da faixa, com o índice da cena.
template <class Operation>
void forEachSlotClip(tracktion::AudioTrack& track, Operation&& operation)
{
    const auto slots = track.getClipSlotList().getClipSlots();
    for (int scene = 0; scene < slots.size(); ++scene) {
        if (auto* clip = slots[scene]->getClip()) {
            operation(*clip, scene);
        }
    }
}

// Para (ou tira da fila) os clipes de slot da faixa; sem posição, para já.
inline void stopSlotClips(tracktion::AudioTrack& track, std::optional<tracktion::MonotonicBeat> at,
                          const tracktion::Clip* keep = nullptr)
{
    forEachSlotClip(track, [at, keep](tracktion::Clip& clip, int) {
        if (const auto handle = clip.getLaunchHandle(); handle != nullptr && &clip != keep) {
            handle->stop(at);
        }
    });
}

inline bool isAnySlotPlaying(tracktion::Edit& edit)
{
    bool playing = false;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        forEachSlotClip(*track, [&playing](tracktion::Clip& clip, int) {
            const auto handle = clip.getLaunchHandle();
            playing = playing
                      || (handle != nullptr
                          && handle->getPlayingStatus() == tracktion::LaunchHandle::PlayState::playing);
        });
    }
    return playing;
}

// Para todos os slots e, com o transporte rodando, espera o áudio aplicar (limite de 100 ms).
// Sem a espera, o Tracktion ainda os vê tocando e religa playSlotClips depois do stop.
inline void stopSlotsAndWait(tracktion::Edit& edit)
{
    for (auto* track : tracktion::getAudioTracks(edit)) {
        stopSlotClips(*track, std::nullopt);
    }
    const auto start = juce::Time::getMillisecondCounter();
    while (edit.getTransport().isPlaying() && isAnySlotPlaying(edit)
           && juce::Time::getMillisecondCounter() - start < 100) {
        juce::Thread::sleep(1);
    }
}

// Devolve as faixas à timeline; true se alguma estava nos slots.
inline bool returnToTimeline(tracktion::Edit& edit)
{
    bool changed = false;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (track->playSlotClips.get()) {
            track->playSlotClips = false;
            changed = true;
        }
    }
    return changed;
}
}  // namespace daw
