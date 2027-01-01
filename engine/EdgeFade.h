#pragma once

#include <tracktion_engine/tracktion_engine.h>

// Interno ao engine/.
namespace daw {
// 5 ms: tira o estalo sem comer o ataque.
inline void fadeEdges(tracktion::AudioClipBase& clip)
{
    const auto fade = tracktion::TimeDuration::fromSeconds(0.005);
    clip.setFadeIn(fade);
    clip.setFadeOut(fade);
}
}  // namespace daw
