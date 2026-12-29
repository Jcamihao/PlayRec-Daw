#include "engine/TracktionTransport.h"

#include "engine/EngineContext.h"
#include "engine/NoteIds.h"
#include "engine/RecordingInputs.h"
#include "engine/Slots.h"
#include "engine/Takes.h"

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
        const bool wasRecording = edit.getTransport().isRecording();
        if (wasRecording) {
            context_.beginChange(edit);  // parar cria os clipes gravados: um passo de undo
        }
        stopSlotsAndWait(edit);  // antes de parar o transporte
        edit.getTransport().stop(false, false);
        if (wasRecording && clipsBeforeRecording_) {
            captureRecording(edit, *clipsBeforeRecording_);  // cada gravação vira take e corta o trecho antigo
        }
        clipsBeforeRecording_.reset();
        if (returnToTimeline(edit)) {  // o próximo play toca a timeline
            context_.markChanged();
        }
        if (assignMissingNoteIds(edit)) {  // notas recém-gravadas
            context_.markChanged();
        }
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
        const auto connected = connectArmedInputs(edit);
        if (!connected.ok()) {
            return connected;
        }
        const auto ready = checkArmedTracksHaveInput(edit);
        if (!ready.ok()) {
            return ready;
        }
        context_.takeWarning();
        auto before = timelineClipIds(edit);
        edit.getTransport().record(false);
        if (!edit.getTransport().isRecording()) {
            return engineError(context_, "não foi possível gravar");
        }
        clipsBeforeRecording_ = std::move(before);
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
