#pragma once

#include "core/Beats.h"
#include "engine/EngineContext.h"

#include <cmath>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Posições além do limite do Edit (48 h) são recusadas em vez de cortadas em silêncio.
inline bool fitsInEdit(tracktion::TimePosition end)
{
    return end <= tracktion::Edit::getMaximumEditEnd();
}

inline Result<Id> idOf(const tracktion::Clip* clip, const std::string& failure)
{
    if (clip == nullptr) {
        return Error{failure};
    }
    return Id{clip->itemID.getRawID()};
}

// Duração do arquivo; erro se não existe ou o formato não é suportado.
inline Result<tracktion::TimeDuration> audioLength(tracktion::Engine& engine, const juce::File& file)
{
    if (!file.existsAsFile()) {
        return Error{"arquivo de áudio não encontrado"};
    }
    const tracktion::AudioFile audio(engine, file);
    if (!audio.isValid() || audio.getLength() <= 0.0) {
        return Error{"arquivo de áudio inválido ou não suportado"};
    }
    return tracktion::TimeDuration::fromSeconds(audio.getLength());
}

// O Tracktion só calcula o próximo id na primeira alocação e conta os clipes presentes naquele momento.
// Alocar antes de tirar clipes evita que um id de clipe removido seja reutilizado (o desfazer o traz de volta).
inline void reserveItemIds(tracktion::Edit& edit)
{
    (void)edit.createNewItemID();
}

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
