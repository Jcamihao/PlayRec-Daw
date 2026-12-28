#pragma once

#include "engine/EngineContext.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Faixas do usuário são todas AudioTrack; nullptr se o id não existe.
inline tracktion::AudioTrack* findTrack(tracktion::Edit& edit, Id id)
{
    return tracktion::findAudioTrackForID(edit, tracktion::EditItemID::fromRawID(id));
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
