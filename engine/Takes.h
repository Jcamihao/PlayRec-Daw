#pragma once

#include "core/Id.h"
#include "core/Status.h"
#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/Tracks.h"

#include <optional>
#include <set>
#include <vector>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Takes ficam no estado da faixa (filho dawTakes); cada clipe de origem guarda o id do take em dawTake.
inline const juce::Identifier takesType{"dawTakes"};
inline const juce::Identifier takeType{"dawTakeEntry"};
inline const juce::Identifier takeNoteType{"dawTakeNote"};
inline const juce::Identifier takeIdProperty{"dawTakeId"};
inline const juce::Identifier takeNameProperty{"dawTakeName"};
inline const juce::Identifier takeStartProperty{"dawTakeStart"};    // beats: acompanha o tempo, como os clipes
inline const juce::Identifier takeLengthProperty{"dawTakeLength"};  // segundos no áudio, beats no MIDI
inline const juce::Identifier takeOffsetProperty{"dawTakeOffset"};  // segundos na fonte (áudio)
inline const juce::Identifier takeFileProperty{"dawTakeFile"};      // arquivo de áudio (áudio)
inline const juce::Identifier takeNextProperty{"dawTakeNext"};      // próximo número: nunca reutilizado
inline const juce::Identifier takeNoteStartProperty{"dawTakeNoteStart"};    // beats, a partir do início do take
inline const juce::Identifier takeNoteLengthProperty{"dawTakeNoteLength"};  // beats
inline const juce::Identifier takeNotePitchProperty{"dawTakeNotePitch"};
inline const juce::Identifier takeNoteVelocityProperty{"dawTakeNoteVelocity"};
inline const juce::Identifier clipTakeProperty{"dawTake"};  // no clipe: id do take de origem

struct TakeRef {
    tracktion::AudioTrack* track;
    juce::ValueTree node;
};

inline Id takeIdOf(const juce::ValueTree& node)
{
    return static_cast<Id>(static_cast<juce::int64>(node.getProperty(takeIdProperty)));
}

inline double numberOf(const juce::ValueTree& node, const juce::Identifier& property)
{
    return static_cast<double>(node.getProperty(property));
}

// Onde o take fica na timeline no tempo atual do projeto.
inline tracktion::TimeRange takeRange(tracktion::Edit& edit, const juce::ValueTree& node)
{
    const double beat = numberOf(node, takeStartProperty);
    const double length = numberOf(node, takeLengthProperty);
    const auto start = toTime(edit, Beats{beat});
    const auto end = node.hasProperty(takeFileProperty) ? start + tracktion::TimeDuration::fromSeconds(length)
                                                        : toTime(edit, Beats{beat + length});
    return {start, end};
}

inline Id clipIdOf(const tracktion::Clip& clip)
{
    return static_cast<Id>(clip.itemID.getRawID());
}

// Take de origem do clipe; nullopt se o clipe não veio de um take.
inline std::optional<Id> takeOfClip(const tracktion::Clip& clip)
{
    const auto value = clip.state.getProperty(clipTakeProperty);
    if (value.isVoid()) {
        return std::nullopt;
    }
    return static_cast<Id>(static_cast<juce::int64>(value));
}

// Take e faixa dele; nullopt se o id não existe.
std::optional<TakeRef> findTake(tracktion::Edit& edit, Id id);

// Cria o take a partir do clipe inteiro (fonte, offset e posição; MIDI: cópia das notas) e marca o clipe com ele.
Id createTake(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::Clip& clip);

// Tira da timeline o trecho: clipe cujo conteúdo não está num take da faixa vira take antes; keep ficam de fora.
void cutRegion(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::TimeRange range,
               const std::set<Id>& keep);

// Põe no comp o trecho do take (dentro do take): áudio pelo arquivo com offset; MIDI com as notas recortadas.
Status placeTake(tracktion::Edit& edit, tracktion::AudioTrack& track, const juce::ValueTree& node,
                 tracktion::TimeRange range);

// Depois de parar uma gravação: os clipes gravados viram takes (um por volta, com loop) e cortam o que havia no trecho.
void captureRecording(tracktion::Edit& edit, const std::vector<Id>& recorded);
}  // namespace daw
