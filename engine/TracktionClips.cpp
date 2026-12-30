#include "engine/TracktionClips.h"

#include "engine/Clips.h"
#include "engine/Colours.h"
#include "engine/Slots.h"
#include "engine/Takes.h"
#include "engine/Tracks.h"

#include "engine/TracktionExporter.h"

#include <optional>
#include <set>

namespace daw {
namespace {
ClipInfo describe(tracktion::Edit& edit, const tracktion::AudioTrack& track, const tracktion::Clip& clip,
                  std::optional<int> scene)
{
    const auto time = clip.getPosition().time;
    const auto start = toBeats(edit, time.getStart());
    const auto end = toBeats(edit, time.getEnd());
    return ClipInfo{clip.itemID.getRawID(),
                    track.itemID.getRawID(),
                    toUtf8(clip.getName()),
                    start,
                    Beats{end.value - start.value},
                    scene,
                    colourOf(clip.state),
                    takeOfClip(clip)};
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
        const auto length = audioLength(edit.engine, file);
        if (!length.ok()) {
            return length.error();
        }
        if (!isValidPosition(at)) {
            return Error{"posição inválida"};
        }
        const auto start = toTime(edit, at);
        const auto end = start + length.value();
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
        if (clip->getClipSlot() != nullptr) {
            return Error{"clipe de slot não vai para a timeline"};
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
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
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

Status TracktionClips::setColour(Id clipId, std::optional<Colour> colour)
{
    return context_.withEdit([this, clipId, colour](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        context_.beginChange(edit);
        writeColour(clip->state, colour, edit.getUndoManager());
        return success();
    });
}

Result<std::vector<ClipInfo>> TracktionClips::list() const
{
    return context_.withEdit([](tracktion::Edit& edit) -> Result<std::vector<ClipInfo>> {
        std::vector<ClipInfo> clips;
        for (auto* track : tracktion::getAudioTracks(edit)) {
            for (auto* clip : track->getClips()) {
                clips.push_back(describe(edit, *track, *clip, std::nullopt));
            }
            forEachSlotClip(*track, [&](tracktion::Clip& clip, int scene) {
                clips.push_back(describe(edit, *track, clip, scene));
            });
        }
        return clips;
    });
}
Result<Id> TracktionClips::consolidate(const std::vector<Id>& clipIds)
{
    return context_.withEdit([this, &clipIds](tracktion::Edit& edit) -> Result<Id> {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle.error();
        }
        // O timer de transação do Tracktion (350 ms, pela fila de mensagens) corta o desfazer no meio do join;
        // com o inibidor, o join inteiro (render incluso) fica numa transação só.
        tracktion::Edit::UndoTransactionInhibitor inhibitor(edit);
        const std::set<Id> ids(clipIds.begin(), clipIds.end());
        if (ids.size() < 2) {
            return Error{"selecione dois ou mais clipes (Ctrl+clique) da mesma faixa"};
        }
        std::vector<tracktion::Clip*> clips;
        tracktion::AudioTrack* track = nullptr;
        std::optional<tracktion::TimePosition> first;
        std::optional<tracktion::TimePosition> last;
        for (const auto id : ids) {
            auto* clip = findClip(edit, id);
            if (clip == nullptr) {
                return Error{"clipe não encontrado"};
            }
            if (clip->getClipSlot() != nullptr || clip->isMidi() || dynamic_cast<tracktion::AudioClipBase*>(clip) == nullptr) {
                return Error{"a consolidação só junta clipes de áudio da timeline"};
            }
            if (takeOfClip(*clip).has_value()) {
                return Error{"clipe de take não entra na consolidação; tire-o do comp antes"};
            }
            auto* owner = dynamic_cast<tracktion::AudioTrack*>(clip->getParent());
            if (owner == nullptr) {
                return Error{"o clipe não está numa faixa de áudio"};
            }
            if (track != nullptr && owner != track) {
                return Error{"os clipes precisam estar na mesma faixa"};
            }
            track = owner;
            const auto time = clip->getPosition().time;
            if (!first || time.getStart() < *first) {
                first = time.getStart();
            }
            if (!last || time.getEnd() > *last) {
                last = time.getEnd();
            }
            clips.push_back(clip);
        }
        const auto folder = context_.file() != juce::File{} ? context_.file().getParentDirectory() : context_.draft();
        if (folder == juce::File{}) {
            return Error{"sem pasta para o arquivo consolidado"};
        }
        if (!folder.isDirectory() && !folder.createDirectory().wasOk()) {
            return Error{"não foi possível criar a pasta do projeto"};
        }
        const auto file = folder.getNonexistentChildFile("Consolidado", ".wav", false);
        // A transação começa antes do render: o Tracktion grava no undo durante o render (RenderOptions),
        // e fora da transação do join o desfazer deixava o clipe consolidado no lugar.
        context_.beginChange(edit);
        const auto rendered = renderDryRange(context_, edit, *track, {*first, *last}, file);
        if (!rendered.ok()) {
            return rendered.error();
        }
        reserveItemIds(edit);
        for (auto* clip : clips) {  // os originais saem da timeline; os arquivos ficam no disco
            clip->removeFromParent();
        }
        auto created = track->insertWaveClip(file.getFileNameWithoutExtension(), file, {{*first, *last}, {}}, false);
        return idOf(created.get(), "não foi possível criar o clipe consolidado");
    });
}
}  // namespace daw
