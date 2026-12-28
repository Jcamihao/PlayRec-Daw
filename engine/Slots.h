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

// Para os slots e devolve as faixas à timeline; true se alguma estava nos slots.
inline bool returnToTimeline(tracktion::Edit& edit)
{
    bool changed = false;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        stopSlotClips(*track, std::nullopt);
        if (track->playSlotClips.get()) {
            track->playSlotClips = false;
            changed = true;
        }
    }
    return changed;
}
}  // namespace daw
