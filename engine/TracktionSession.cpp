#include "engine/TracktionSession.h"

#include "engine/Clips.h"
#include "engine/Slots.h"
#include "engine/Tracks.h"

#include <algorithm>
#include <cmath>

namespace daw {
namespace {
constexpr int maximumScenes = 256;
constexpr double beatTolerance = 1.0e-6;

bool hasScene(tracktion::Edit& edit, int scene)
{
    return scene >= 0 && scene < edit.getSceneList().getNumScenes();
}

tracktion::ClipSlot* slotAt(tracktion::AudioTrack& track, int scene)
{
    return track.getClipSlotList().getClipSlots()[scene];  // nullptr fora do intervalo
}

Result<tracktion::ClipSlot*> findEmptySlot(tracktion::Edit& edit, Id trackId, int scene, TrackKind kind)
{
    const auto track = findTrackOfKind(edit, trackId, kind);
    if (!track.ok()) {
        return track.error();
    }
    auto* slot = hasScene(edit, scene) ? slotAt(*track.value(), scene) : nullptr;
    if (slot == nullptr) {
        return Error{"cena não encontrada (use scene count)"};
    }
    if (slot->getClip() != nullptr) {
        return Error{"o slot já tem um clipe (apague com clip rm)"};
    }
    return slot;
}

// O LaunchQType do Tracktion não tem grade de um tempo (quarter cai a cada 1/4 de tempo):
// quarter marca "tempo" no projeto e o arredondamento é feito aqui.
tracktion::LaunchQType toTracktion(Quantisation quantisation)
{
    switch (quantisation) {
        case Quantisation::beat: return tracktion::LaunchQType::quarter;
        case Quantisation::bar: return tracktion::LaunchQType::bar;
        case Quantisation::twoBars: return tracktion::LaunchQType::twoBars;
        case Quantisation::fourBars: return tracktion::LaunchQType::fourBars;
        case Quantisation::none: break;
    }
    return tracktion::LaunchQType::none;
}

tracktion::BeatPosition nextLaunchBeat(tracktion::Edit& edit, tracktion::BeatPosition now)
{
    auto& quantisation = edit.getLaunchQuantisation();
    if (quantisation.type.get() == tracktion::LaunchQType::quarter) {
        return tracktion::BeatPosition::fromBeats(std::ceil(now.inBeats() - beatTolerance));
    }
    return quantisation.getNext(now);
}

// Quando aplicar o lançamento; vazio = imediatamente.
std::optional<tracktion::MonotonicBeat> launchPosition(tracktion::Edit& edit)
{
    auto& transport = edit.getTransport();
    auto* playback = transport.getCurrentPlaybackContext();
    if (!transport.isPlaying() || playback == nullptr
        || edit.getLaunchQuantisation().type.get() == tracktion::LaunchQType::none) {
        return std::nullopt;
    }
    const auto sync = playback->getSyncPoint();
    if (!sync) {
        return std::nullopt;
    }
    auto target = nextLaunchBeat(edit, sync->beat);
    if (transport.looping) {
        const auto loopEnd = edit.tempoSequence.toBeats(transport.getLoopRange().getEnd());
        if (sync->beat < loopEnd) {
            target = std::min(target, loopEnd);  // a grade depois do loop nunca chegaria
        }
    }
    const auto wait = std::max(0.0, target.inBeats() - sync->beat.inBeats());
    return tracktion::MonotonicBeat{sync->monotonicBeat.v + tracktion::BeatDuration::fromBeats(wait)};
}

Quantisation fromTracktion(tracktion::LaunchQType type)
{
    switch (type) {
        case tracktion::LaunchQType::quarter: return Quantisation::beat;
        case tracktion::LaunchQType::bar: return Quantisation::bar;
        case tracktion::LaunchQType::twoBars: return Quantisation::twoBars;
        case tracktion::LaunchQType::fourBars: return Quantisation::fourBars;
        default: break;
    }
    return Quantisation::none;
}

// Enfileira o clipe e para os outros da faixa; clip nulo só para a faixa.
void queueOnTrack(tracktion::AudioTrack& track, tracktion::Clip* clip,
                  std::optional<tracktion::MonotonicBeat> at)
{
    stopSlotClips(track, at, clip);
    if (clip != nullptr) {
        if (const auto handle = clip->getLaunchHandle()) {
            handle->play(at);
        }
    }
}

// Os clipes já estão na fila: começam juntos no primeiro bloco.
Status startTransport(EngineContext& context, tracktion::Edit& edit)
{
    auto& transport = edit.getTransport();
    if (transport.isPlaying()) {
        return success();
    }
    context.takeWarning();
    transport.play(false);
    if (transport.isPlaying()) {
        return success();
    }
    for (auto* track : tracktion::getAudioTracks(edit)) {
        stopSlotClips(*track, std::nullopt);
    }
    const auto warning = context.takeWarning();
    return Error{warning.empty() ? "não foi possível tocar" : warning};
}
}  // namespace

Status TracktionSession::ensureScenes(int count)
{
    return context_.withEdit([this, count](tracktion::Edit& edit) -> Status {
        if (count < 1 || count > maximumScenes) {
            return Error{"número de cenas inválido (1 a 256)"};
        }
        if (count > edit.getSceneList().getNumScenes()) {
            context_.beginChange(edit);
            edit.getSceneList().ensureNumberOfScenes(count);
        }
        return success();
    });
}

Result<Id> TracktionSession::addMidiClip(Id trackId, int scene, Beats length)
{
    return context_.withEdit([this, trackId, scene, length](tracktion::Edit& edit) -> Result<Id> {
        const auto slot = findEmptySlot(edit, trackId, scene, TrackKind::midi);
        if (!slot.ok()) {
            return slot.error();
        }
        if (!isValidLength(length)) {
            return Error{"duração inválida"};
        }
        const auto end = toTime(edit, length);
        if (!fitsInEdit(end) || end <= tracktion::TimePosition{}) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        const auto clip = tracktion::insertMIDIClip(*slot.value(), {tracktion::TimePosition{}, end});
        if (auto* track = clip != nullptr ? clip->getTrack() : nullptr) {
            clip->setName(track->getName());  // o padrão do motor é em inglês
        }
        return idOf(clip.get(), "não foi possível criar o clipe");
    });
}

Result<Id> TracktionSession::importAudio(Id trackId, int scene, const std::filesystem::path& path)
{
    return context_.withEdit([this, trackId, scene, &path](tracktion::Edit& edit) -> Result<Id> {
        const auto slot = findEmptySlot(edit, trackId, scene, TrackKind::audio);
        if (!slot.ok()) {
            return slot.error();
        }
        const auto file = toJuceFile(path);
        const auto length = audioLength(edit.engine, file);
        if (!length.ok()) {
            return length.error();
        }
        const auto end = tracktion::TimePosition{} + length.value();
        if (!fitsInEdit(end)) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        // O Tracktion põe o clipe de slot em loop e no andamento do projeto.
        const auto clip = tracktion::insertWaveClip(*slot.value(), file.getFileNameWithoutExtension(), file,
                                                    {{tracktion::TimePosition{}, end}, {}},
                                                    tracktion::DeleteExistingClips::no);
        return idOf(clip.get(), "não foi possível importar o áudio");
    });
}

Status TracktionSession::launchClip(Id trackId, int scene)
{
    return context_.withEdit([this, trackId, scene](tracktion::Edit& edit) -> Status {
        const auto found = findAudioTrack(edit, trackId);
        if (!found.ok()) {
            return found.error();
        }
        auto* track = found.value();
        if (!hasScene(edit, scene)) {
            return Error{"cena não encontrada"};
        }
        auto* slot = slotAt(*track, scene);
        auto* clip = slot != nullptr ? slot->getClip() : nullptr;
        if (clip == nullptr) {
            return Error{"slot vazio"};
        }
        queueOnTrack(*track, clip, launchPosition(edit));
        return startTransport(context_, edit);
    });
}

Status TracktionSession::launchScene(int scene)
{
    return context_.withEdit([this, scene](tracktion::Edit& edit) -> Status {
        if (!hasScene(edit, scene)) {
            return Error{"cena não encontrada"};
        }
        const auto at = launchPosition(edit);
        bool launched = false;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            auto* slot = slotAt(*track, scene);
            auto* clip = slot != nullptr ? slot->getClip() : nullptr;
            queueOnTrack(*track, clip, at);  // slot vazio para a faixa, como no Ableton
            launched = launched || clip != nullptr;
        }
        const auto status = launched ? startTransport(context_, edit) : success();
        if (status.ok()) {
            selected_ = advance_ ? std::min(scene + 1, edit.getSceneList().getNumScenes() - 1) : scene;
        }
        return status;
    });
}

Status TracktionSession::stopTrack(Id trackId)
{
    return withAnyTrack(context_, trackId, [](tracktion::Edit& edit, tracktion::Track& track) {
        const auto at = launchPosition(edit);
        forEachAudioTrackIn(track, [at](tracktion::AudioTrack& audio) { stopSlotClips(audio, at); });
        return success();
    });
}

Status TracktionSession::stopAll()
{
    return context_.withEdit([](tracktion::Edit& edit) -> Status {
        const auto at = launchPosition(edit);
        for (auto* track : tracktion::getAudioTracks(edit)) {
            stopSlotClips(*track, at);
        }
        return success();
    });
}

Status TracktionSession::setQuantisation(Quantisation quantisation)
{
    return context_.withEdit([this, quantisation](tracktion::Edit& edit) -> Status {
        auto& type = edit.getLaunchQuantisation().type;
        const auto wanted = toTracktion(quantisation);
        if (type.get() != wanted) {
            context_.beginChange(edit);
            type = wanted;
        }
        return success();
    });
}
Result<int> TracktionSession::sceneCount() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<int> { return edit.getSceneList().getNumScenes(); });
}

Result<Quantisation> TracktionSession::quantisation() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<Quantisation> {
        return fromTracktion(edit.getLaunchQuantisation().type.get());
    });
}

Result<std::vector<SlotLaunch>> TracktionSession::launches() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<SlotLaunch>> {
        std::vector<SlotLaunch> launches;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            const Id id = track->itemID.getRawID();
            forEachSlotClip(*track, [&launches, id](tracktion::Clip& clip, int scene) {
                const auto handle = clip.getLaunchHandle();
                if (handle == nullptr) {
                    return;
                }
                using Queue = tracktion::LaunchHandle::QueueState;
                const auto queued = handle->getQueuedStatus();
                if (queued && *queued == Queue::playQueued) {
                    launches.push_back({id, scene, LaunchState::queued});
                } else if (handle->getPlayingStatus() == tracktion::LaunchHandle::PlayState::playing) {
                    const bool stopping = queued && *queued == Queue::stopQueued;
                    launches.push_back({id, scene, stopping ? LaunchState::stopping : LaunchState::playing});
                }
            });
        }
        return launches;
    });
}

Result<std::vector<Id>> TracktionSession::tracksInSession() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<Id>> {
        std::vector<Id> ids;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            if (track->playSlotClips.get()) {
                ids.push_back(track->itemID.getRawID());
            }
        }
        return ids;
    });
}
}  // namespace daw
