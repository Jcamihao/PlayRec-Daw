#include "ui/instrument/InstrumentController.h"
#include "ui/options/Behaviour.h"

#include "engine/Backend.h"

namespace daw::ui {
namespace {
// Tempo para a tela desenhar "Carregando" antes da abertura, que ocupa a thread de interface.
constexpr int kPaintMs = 80;
}  // namespace

std::string InstrumentController::trackName(Id track) const
{
    if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
        for (const auto& info : tracks.value()) {
            if (info.id == track) {
                return info.name;
            }
        }
    }
    return {};
}

void InstrumentController::notify(const InstrumentNotice& notice)
{
    if (onNotice) {
        onNotice(notice);
    }
}

void InstrumentController::changed()
{
    if (onChanged) {
        onChanged();
    }
}

const InstrumentLoad* InstrumentController::loadOn(Id track) const
{
    const auto found = loads_.find(track);
    return found == loads_.end() ? nullptr : &found->second;
}

void InstrumentController::choose(Id track, const InstrumentChoice& choice)
{
    const auto state = backend_.transport().state();
    if (state.ok() && state.value() == TransportState::recording) {
        notify(noticeRecording());
        return;
    }
    const auto tracks = backend_.tracks().list();
    if (!tracks.ok()) {
        return;
    }
    for (const auto& info : tracks.value()) {
        if (info.id == track && info.kind != TrackKind::midi) {
            retryChoice_ = choice;
            notify(noticeAudioTrack(info.name));
            return;
        }
    }
    loads_.erase(track);  // escolher outro no meio cancela o que estava abrindo
    const auto current = backend_.instruments().current(track);
    if (sameInstrument(choice, current)) {
        changed();
        return;
    }
    if (onPlaced) {
        onPlaced();
    }
    if (choice.source != InstrumentSource::vst) {
        apply(track, choice);
        return;
    }
    const auto previous = current.source == InstrumentSource::none ? std::string{} : current.name;
    loads_[track] = {choice, previous, now(), false};
    changed();
    startTimer(kPaintMs);
}

void InstrumentController::timerCallback()
{
    stopTimer();
    // copia: apply() mexe no mapa
    const auto pending = loads_;
    for (const auto& [track, load] : pending) {
        if (!load.failed) {
            apply(track, load.next);
        }
    }
}

void InstrumentController::apply(Id track, const InstrumentChoice& choice)
{
    const auto current = backend_.instruments().current(track);
    const auto previous = current.source == InstrumentSource::none ? std::string{} : current.name;
    const auto status = backend_.instruments().choose(track, choice);
    const auto name = trackName(track);
    if (status.ok()) {
        loads_.erase(track);
        notify(choice.source == InstrumentSource::none ? noticeRemoved(name) : noticePlaced(choice.name, name, previous));
        if (choice.source == InstrumentSource::vst) {  // abre a tela do próprio plugin
            const auto window = showPluginWindow(backend_, backend_.instruments().current(track).id, true);
            if (!window.ok() && onError) {
                onError(window.error().message);
            }
        }
    } else if (choice.source != InstrumentSource::vst) {
        if (onError) {
            onError(status.error().message);
        }
    } else if (previous.empty()) {
        loads_[track] = {choice, previous, now(), true};  // sem antigo, o cartão fica na cadeia
    } else {
        loads_.erase(track);
        retryTrack_ = track;
        retryChoice_ = choice;
        notify(noticeFailed(choice.name, previous, name));
    }
    changed();
}

void InstrumentController::cancel(Id track)
{
    loads_.erase(track);
    changed();
}

void InstrumentController::retry(Id track)
{
    if (const auto found = loads_.find(track); found != loads_.end()) {
        const auto next = found->second.next;
        choose(track, next);
    }
}

void InstrumentController::runNotice(InstrumentNotice::Action action)
{
    if (action == InstrumentNotice::Action::undo) {
        backend_.history().undo();
    } else if (action == InstrumentNotice::Action::retry && retryTrack_) {
        choose(*retryTrack_, retryChoice_);
        return;
    } else if (action == InstrumentNotice::Action::createTrack) {
        const auto tracks = backend_.tracks().list();
        const auto name = "MIDI " + std::to_string(tracks.ok() ? tracks.value().size() + 1 : 1);
        if (const auto added = addTrackWithDefaults(backend_, TrackKind::midi, name); added.ok()) {
            choose(added.value(), retryChoice_);
        }
    }
    changed();
}
}  // namespace daw::ui
