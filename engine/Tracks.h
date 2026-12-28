#pragma once

#include "core/Id.h"
#include "core/TrackKind.h"
#include "engine/EngineContext.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Propriedades próprias no estado da faixa; salvas junto com o projeto.
inline const juce::Identifier kindProperty{"dawKind"};
inline const juce::Identifier armedProperty{"dawArmed"};
inline const juce::String midiKind{"midi"};

inline TrackKind kindOf(const tracktion::AudioTrack& track)
{
    return track.state[kindProperty].toString() == midiKind ? TrackKind::midi : TrackKind::audio;
}

inline bool isArmed(const tracktion::AudioTrack& track)
{
    return static_cast<bool>(track.state[armedProperty]);
}

// Faixas do usuário são todas AudioTrack; nullptr se o id não existe.
inline tracktion::AudioTrack* findTrack(tracktion::Edit& edit, Id id)
{
    return tracktion::findAudioTrackForID(edit, tracktion::EditItemID::fromRawID(id));
}

inline Result<tracktion::AudioTrack*> findTrackOfKind(tracktion::Edit& edit, Id id, TrackKind kind)
{
    auto* track = findTrack(edit, id);
    if (track == nullptr) {
        return Error{"faixa não encontrada"};
    }
    if (kindOf(*track) != kind) {
        return Error{kind == TrackKind::midi ? "a faixa não é MIDI" : "a faixa não é de áudio"};
    }
    return track;
}

// Executa a operação na faixa do projeto atual; sem projeto ou sem faixa devolve erro.
template <class Operation>
Status withTrack(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Status {
        auto* track = findTrack(edit, id);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        return operation(edit, *track);
    });
}
}  // namespace daw
