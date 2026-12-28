#include "engine/TracktionTransport.h"

#include "engine/EngineContext.h"

#include <algorithm>
#include <cmath>

namespace daw {
namespace {
bool isValidTime(double value)
{
    return std::isfinite(value) && value >= 0.0;
}

tracktion::Edit::CountIn toTracktion(CountIn countIn)
{
    switch (countIn) {
        case CountIn::oneBar: return tracktion::Edit::CountIn::oneBar;
        case CountIn::twoBars: return tracktion::Edit::CountIn::twoBar;
        case CountIn::off: break;
    }
    return tracktion::Edit::CountIn::none;
}

Error engineError(EngineContext& context, const std::string& fallback)
{
    const auto warning = context.takeWarning();
    return Error{warning.empty() ? fallback : warning};
}

// Exige contexto de reprodução alocado: as instâncias de entrada só existem com ele.
Status checkReadyToRecord(tracktion::Edit& edit)
{
    edit.getTransport().ensureContextAllocated();
    const auto inputs = edit.getAllInputDevices();
    if (inputs.isEmpty()) {
        return Error{"nenhum dispositivo de entrada ativo; use in ou midiin"};
    }
    const bool armed = std::any_of(inputs.begin(), inputs.end(),
                                   [](auto* input) { return input->isRecordingActive(); });
    if (!armed) {
        return Error{"nenhuma faixa armada"};
    }
    return success();
}
}  // namespace

Status TracktionTransport::play()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        context_.takeWarning();
        edit.getTransport().play(false);
        if (!edit.getTransport().isPlaying()) {
            return engineError(context_, "não foi possível tocar");
        }
        return success();
    });
}

Status TracktionTransport::stop()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        context_.takeWarning();
        if (edit.getTransport().isRecording()) {
            context_.markChanged();  // parar cria os clipes gravados
        }
        edit.getTransport().stop(false, false);
        const auto warning = context_.takeWarning();
        if (!warning.empty()) {
            return Error{warning};
        }
        return success();
    });
}

Status TracktionTransport::record()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        const auto ready = checkReadyToRecord(edit);
        if (!ready.ok()) {
            return ready;
        }
        context_.takeWarning();
        edit.getTransport().record(false);
        if (!edit.getTransport().isRecording()) {
            return engineError(context_, "não foi possível gravar");
        }
        context_.markChanged();  // fechar durante a gravação a descartaria
        return success();
    });
}

Status TracktionTransport::seek(Seconds position)
{
    return context_.withEdit([position](tracktion::Edit& edit) -> Status {
        if (!isValidTime(position.value)) {
            return Error{"posição inválida"};
        }
        edit.getTransport().setPosition(tracktion::TimePosition::fromSeconds(position.value));
        return success();
    });
}

Result<Seconds> TracktionTransport::position() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<Seconds> {
        return Seconds{edit.getTransport().getPosition().inSeconds()};
    });
}

Status TracktionTransport::setTempo(Bpm tempo)
{
    return context_.withEdit([this, tempo](tracktion::Edit& edit) -> Status {
        context_.beginChange(edit);
        edit.tempoSequence.getTempo(0)->setBpm(tempo.value());
        return success();
    });
}

Status TracktionTransport::setLoop(Beats from, Beats to)
{
    return context_.withEdit([this, from, to](tracktion::Edit& edit) -> Status {
        if (!isValidTime(from.value) || !isValidTime(to.value) || to.value <= from.value) {
            return Error{"loop inválido: use 0 <= início < fim"};
        }
        const auto toTime = [&edit](Beats beats) {
            return edit.tempoSequence.toTime(tracktion::BeatPosition::fromBeats(beats.value));
        };
        if (toTime(to) > tracktion::Edit::getMaximumEditEnd()) {
            return Error{"loop inválido: fim além do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        // O CachedValue do transporte não usa UndoManager: escrever no estado para ter undo.
        auto& state = edit.getTransport().state;
        auto* undoManager = &edit.getUndoManager();
        state.setProperty(tracktion::IDs::loopPoint1, toTime(from).inSeconds(), undoManager);
        state.setProperty(tracktion::IDs::loopPoint2, toTime(to).inSeconds(), undoManager);
        return success();
    });
}

Status TracktionTransport::setLoopEnabled(bool enabled)
{
    return context_.withEdit([this, enabled](tracktion::Edit& edit) -> Status {
        context_.beginChange(edit);
        edit.getTransport().state.setProperty(tracktion::IDs::looping, enabled, &edit.getUndoManager());
        return success();
    });
}

Status TracktionTransport::setMetronome(bool enabled)
{
    return context_.withEdit([this, enabled](tracktion::Edit& edit) -> Status {
        context_.markChanged();  // sem undo
        edit.clickTrackEnabled = enabled;
        return success();
    });
}

Status TracktionTransport::setCountIn(CountIn countIn)
{
    return context_.withEdit([countIn](tracktion::Edit& edit) -> Status {
        edit.setCountInMode(toTracktion(countIn));
        return success();
    });
}
}  // namespace daw
