#include "engine/TracktionTransport.h"

#include "core/ProjectLayout.h"
#include "core/RecordQuantise.h"
#include "engine/ProjectFiles.h"
#include "engine/EdgeFade.h"
#include "engine/EngineContext.h"
#include "engine/NoteIds.h"
#include "engine/RecordingInputs.h"
#include "engine/Slots.h"
#include "engine/Takes.h"

#include <algorithm>
#include <cmath>

namespace daw {
// Ouve o transporte porque a gravação não para só pelo stop: trocar de dispositivo, por exemplo, também para.
class RecordingCapture : private tracktion::TransportControl::Listener {
public:
    explicit RecordingCapture(EngineContext& context) : context_(context) {}
    ~RecordingCapture() override { detach(); }

    void attach(tracktion::Edit& edit)
    {
        if (!edit.getTransport().isRecording()) {  // restos de um rec que falhou
            recorded_.clear();
            stopping_ = false;
        }
        edit_ = &edit;
        edit.getTransport().addListener(this);  // a lista ignora repetidos
    }

    void setQuantiseGrid(double beats) { grid_ = beats; }

private:
    // "Acertar o MIDI ao gravar": antes de virar take, no mesmo passo de desfazer.
    void quantiseRecorded(tracktion::Edit& edit)
    {
        if (!(grid_ > 0.0)) {
            return;
        }
        for (auto* track : tracktion::getAudioTracks(edit)) {
            for (auto* clip : track->getClips()) {
                auto* midi = dynamic_cast<tracktion::MidiClip*>(clip);
                if (midi == nullptr
                    || std::find(recorded_.begin(), recorded_.end(), clipIdOf(*clip)) == recorded_.end()) {
                    continue;
                }
                const double offset = midi->getOffsetInBeats().inBeats();
                const double origin = toBeats(edit, midi->getPosition().time.getStart()).value - offset;
                for (auto* note : midi->getSequence().getNotes()) {
                    const double start = snapRecordedStart(note->getStartBeat().inBeats(), origin, offset, grid_);
                    note->setStartAndLength(tracktion::BeatPosition::fromBeats(start), note->getLengthBeats(),
                                            &edit.getUndoManager());
                }
            }
        }
    }

    void detach()
    {
        if (edit_ != nullptr) {
            edit_->getTransport().removeListener(this);
            edit_ = nullptr;
        }
        recorded_.clear();
        stopping_ = false;
    }

    void recordingAboutToStop(tracktion::InputDeviceInstance&, tracktion::EditItemID) override
    {
        if (!stopping_) {
            stopping_ = true;
            context_.beginChange(*edit_);  // clipes gravados, takes e cortes: um passo de undo
        }
    }

    void recordingFinished(tracktion::InputDeviceInstance&, tracktion::EditItemID,
                           const juce::ReferenceCountedArray<tracktion::Clip>& clips) override
    {
        for (auto* clip : clips) {
            recorded_.push_back(clipIdOf(*clip));
        }
    }

    void recordingStopped(tracktion::SyncPoint, bool) override
    {
        if (!recorded_.empty()) {
            quantiseRecorded(*edit_);
            captureRecording(*edit_, recorded_);
            if (context_.edgeFade()) {
                fadeRecorded();
            }
            assignMissingNoteIds(*edit_);
            context_.markChanged();
        }
        detach();
    }

    void fadeRecorded()
    {
        for (auto* track : tracktion::getAudioTracks(*edit_)) {
            for (auto* clip : track->getClips()) {
                auto* audio = dynamic_cast<tracktion::AudioClipBase*>(clip);
                if (audio != nullptr
                    && std::find(recorded_.begin(), recorded_.end(), Id{clip->itemID.getRawID()}) != recorded_.end()) {
                    fadeEdges(*audio);
                }
            }
        }
    }

    EngineContext& context_;
    tracktion::SafeSelectable<tracktion::Edit> edit_;  // fraca: um rec que falha pode deixar o ouvinte num Edit já fechado
    std::vector<Id> recorded_;
    bool stopping_ = false;
    double grid_ = 0.0;  // em tempos; 0 = desligado
};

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

TracktionTransport::TracktionTransport(EngineContext& context)
    : context_(context), capture_(std::make_unique<RecordingCapture>(context))
{
}

TracktionTransport::~TracktionTransport() = default;

Status TracktionTransport::play()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        context_.takeWarning();
        edit.getTransport().play(false);
        if (!edit.getTransport().isPlaying()) {
            return engineError(context_, "não foi possível tocar");
        }
        syncMonitors(edit);  // o play pode ter alocado o contexto, com instâncias de entrada novas
        return success();
    });
}

Status TracktionTransport::stop()
{
    return context_.withEdit([this](tracktion::Edit& edit) -> Status {
        context_.takeWarning();
        stopSlotsAndWait(edit);  // antes de parar o transporte
        edit.getTransport().stop(false, false);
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
        syncMonitors(edit);  // o contexto pode ter sido alocado agora
        if (!connected.ok()) {
            return connected;
        }
        const auto ready = checkArmedTracksHaveInput(edit);
        if (!ready.ok()) {
            return ready;
        }
        context_.takeWarning();
        auto& transport = edit.getTransport();
        // Entrando no loop já tocando, o motor dividiria as voltas no lugar errado.
        if (transport.looping && transport.isPlaying() && !transport.isRecording()) {
            return Error{"com loop ligado, pare antes de gravar (stop)"};
        }
        // Projeto com pasta própria grava direto em Gravações.
        for (auto* input : edit.getAllInputDevices()) {
            if (auto* wave = dynamic_cast<tracktion::WaveInputDevice*>(&input->getInputDevice())) {
                if (isStructured(edit.state)) {
                    wave->setFilenameMask("%projectdir%" + juce::File::getSeparatorString()
                                          + juce::String::fromUTF8(layout::kRecordings)
                                          + juce::File::getSeparatorString() + "%edit%_%track%_%take%");
                } else {
                    wave->setFilenameMaskToDefault();
                }
            }
        }
        capture_->attach(edit);
        transport.record(false);
        if (!transport.isRecording()) {
            return engineError(context_, "não foi possível gravar");
        }
        context_.markChanged();  // fechar durante a gravação a descartaria
        return success();
    });
}

Status TracktionTransport::seek(Seconds position)
{
    return context_.withEdit([position](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);  // mudar a posição encerraria a gravação
        if (!idle.ok()) {
            return idle;
        }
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

Status TracktionTransport::setTempo(Bpm tempo, bool continuing)
{
    return context_.withEdit([this, tempo, continuing](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        continuing ? context_.markChanged() : context_.beginChange(edit);
        edit.tempoSequence.getTempo(0)->setBpm(tempo.value());
        return success();
    });
}

Status TracktionTransport::setLoop(Beats from, Beats to)
{
    return context_.withEdit([this, from, to](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);  // o loop define como a gravação vira takes
        if (!idle.ok()) {
            return idle;
        }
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
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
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

void TracktionTransport::setRecordQuantise(int division)
{
    capture_->setQuantiseGrid(recordGridBeats(division));
}

Status TracktionTransport::setCountIn(CountIn countIn)
{
    return context_.withEdit([this, countIn](tracktion::Edit& edit) -> Status {
        context_.markChanged();  // sem undo
        edit.setCountInMode(toTracktion(countIn));
        return success();
    });
}
Result<TransportState> TracktionTransport::state() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<TransportState> {
        const auto& transport = edit.getTransport();
        if (transport.isRecording()) {
            return TransportState::recording;
        }
        if (transport.isPlaying()) {
            return TransportState::playing;
        }
        return TransportState::stopped;
    });
}

Result<Bpm> TracktionTransport::tempo() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<Bpm> {
        const auto bpm = Bpm::from(edit.tempoSequence.getTempo(0)->getBpm());
        if (!bpm) {
            return Error{"andamento fora da faixa do projeto"};
        }
        return *bpm;
    });
}

Result<LoopInfo> TracktionTransport::loop() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<LoopInfo> {
        const auto& transport = edit.getTransport();
        const auto range = transport.getLoopRange();
        const auto from = edit.tempoSequence.toBeats(range.getStart());
        const auto to = edit.tempoSequence.toBeats(range.getEnd());
        return LoopInfo{Beats{from.inBeats()}, Beats{to.inBeats()}, transport.looping.get()};
    });
}

Result<bool> TracktionTransport::metronome() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<bool> {
        return edit.clickTrackEnabled.get();
    });
}

Result<CountIn> TracktionTransport::countIn() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<CountIn> {
        switch (edit.getCountInMode()) {
            case tracktion::Edit::CountIn::oneBar: return CountIn::oneBar;
            case tracktion::Edit::CountIn::twoBar: return CountIn::twoBars;
            default: break;
        }
        return CountIn::off;
    });
}

Result<Beats> TracktionTransport::beats() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<Beats> {
        const auto beats = edit.tempoSequence.toBeats(edit.getTransport().getPosition());
        return Beats{beats.inBeats()};
    });
}
}  // namespace daw
