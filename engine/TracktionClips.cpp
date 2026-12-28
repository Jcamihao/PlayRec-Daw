#include "engine/TracktionClips.h"

#include "engine/Clips.h"
#include "engine/Tracks.h"

#include <optional>

namespace daw {
namespace {
// Posições além do limite do Edit (48 h) são recusadas em vez de cortadas em silêncio.
bool fitsInEdit(tracktion::TimePosition end)
{
    return end <= tracktion::Edit::getMaximumEditEnd();
}

Result<tracktion::AudioTrack*> findTrackOfKind(tracktion::Edit& edit, Id id, TrackKind kind)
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

Result<Id> idOf(const tracktion::Clip* clip, const std::string& failure)
{
    if (clip == nullptr) {
        return Error{failure};
    }
    return Id{clip->itemID.getRawID()};
}

ClipInfo describe(tracktion::Edit& edit, const tracktion::AudioTrack& track, const tracktion::Clip& clip)
{
    const auto time = clip.getPosition().time;
    const auto start = toBeats(edit, time.getStart());
    const auto end = toBeats(edit, time.getEnd());
    return ClipInfo{clip.itemID.getRawID(),
                    track.itemID.getRawID(),
                    toUtf8(clip.getName()),
                    start,
                    Beats{end.value - start.value},
                    std::nullopt};
}
}  // namespace

Result<Id> TracktionClips::importAudio(Id trackId, const std::filesystem::path& path, Beats at)
{
    return context_.withEdit([this, trackId, &path, at](tracktion::Edit& edit) -> Result<Id> {
        const auto track = findTrackOfKind(edit, trackId, TrackKind::audio);
        if (!track.ok()) {
            return track.error();
        }
        const auto file = toJuceFile(path);
        if (!file.existsAsFile()) {
            return Error{"arquivo de áudio não encontrado"};
        }
        const tracktion::AudioFile audio(edit.engine, file);
        if (!audio.isValid() || audio.getLength() <= 0.0) {
            return Error{"arquivo de áudio inválido ou não suportado"};
        }
        if (!isValidPosition(at)) {
            return Error{"posição inválida"};
        }
        const auto start = toTime(edit, at);
        const auto end = start + tracktion::TimeDuration::fromSeconds(audio.getLength());
        if (!fitsInEdit(end)) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        const auto clip = track.value()->insertWaveClip(file.getFileNameWithoutExtension(), file,
                                                        {{start, end}, {}}, false);
        return idOf(clip.get(), "não foi possível importar o áudio");
    });
}

Result<Id> TracktionClips::addMidi(Id trackId, Beats at, Beats length)
{
    return context_.withEdit([this, trackId, at, length](tracktion::Edit& edit) -> Result<Id> {
        const auto track = findTrackOfKind(edit, trackId, TrackKind::midi);
        if (!track.ok()) {
            return track.error();
        }
        if (!isValidPosition(at) || !isValidLength(length)) {
            return Error{"posição ou duração inválida"};
        }
        const auto start = toTime(edit, at);
        const auto end = toTime(edit, Beats{at.value + length.value});
        if (!fitsInEdit(end) || end <= start) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        const auto clip = track.value()->insertMIDIClip({start, end}, nullptr);
        return idOf(clip.get(), "não foi possível criar o clipe");
    });
}

Status TracktionClips::move(Id clipId, Id trackId, Beats at)
{
    return context_.withEdit([this, clipId, trackId, at](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        const auto track = findTrackOfKind(edit, trackId, clip->isMidi() ? TrackKind::midi : TrackKind::audio);
        if (!track.ok()) {
            return track.error();
        }
        if (!isValidPosition(at)) {
            return Error{"posição inválida"};
        }
        const auto start = toTime(edit, at);
        if (!fitsInEdit(start + clip->getPosition().time.getLength())) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        auto* target = static_cast<tracktion::ClipOwner*>(track.value());
        if (clip->getParent() != target && !clip->moveTo(*target)) {
            return Error{"não foi possível mover o clipe para a faixa"};
        }
        clip->setStart(start, false, true);
        return success();
    });
}

Result<Id> TracktionClips::split(Id clipId, Beats at)
{
    return context_.withEdit([this, clipId, at](tracktion::Edit& edit) -> Result<Id> {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        auto* track = dynamic_cast<tracktion::ClipTrack*>(clip->getParent());
        if (track == nullptr) {
            return Error{"o clipe não está na timeline"};
        }
        // Mesma margem que o Tracktion usa para aceitar o corte.
        const auto margin = tracktion::TimeDuration::fromSeconds(0.001);
        if (!isValidPosition(at) || !clip->getPosition().time.reduced(margin).contains(toTime(edit, at))) {
            return Error{"o corte precisa ficar dentro do clipe"};
        }
        context_.beginChange(edit);
        return idOf(track->splitClip(*clip, toTime(edit, at)), "não foi possível cortar o clipe");
    });
}

Status TracktionClips::remove(Id clipId)
{
    return context_.withEdit([this, clipId](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        context_.beginChange(edit);
        clip->removeFromParent();
        return success();
    });
}

Result<std::vector<ClipInfo>> TracktionClips::list() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<ClipInfo>> {
        std::vector<ClipInfo> clips;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            for (auto* clip : track->getClips()) {
                clips.push_back(describe(edit, *track, *clip));
            }
        }
        return clips;
    });
}
}  // namespace daw
