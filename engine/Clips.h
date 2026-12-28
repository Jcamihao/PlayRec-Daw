#pragma once

#include "engine/EngineContext.h"

#include <cmath>

// Interno ao engine/: não incluir de app/.
namespace daw {
// nullptr se o id não existe (inclusive depois de um undo).
inline tracktion::Clip* findClip(tracktion::Edit& edit, Id id)
{
    return tracktion::findClipForID(edit, tracktion::EditItemID::fromRawID(id));
}

inline bool isValidPosition(Beats beats)
{
    return std::isfinite(beats.value) && beats.value >= 0.0;
}

inline bool isValidLength(Beats beats)
{
    return std::isfinite(beats.value) && beats.value > 0.0;
}

inline tracktion::TimePosition toTime(tracktion::Edit& edit, Beats beats)
{
    return edit.tempoSequence.toTime(tracktion::BeatPosition::fromBeats(beats.value));
}

inline Beats toBeats(tracktion::Edit& edit, tracktion::TimePosition time)
{
    return Beats{edit.tempoSequence.toBeats(time).inBeats()};
}
}  // namespace daw
