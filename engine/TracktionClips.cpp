#include "engine/TracktionClips.h"

#include "core/ProjectLayout.h"
#include "engine/ProjectFiles.h"
#include "engine/Clips.h"
#include "engine/Colours.h"
#include "engine/EdgeFade.h"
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
// Um clipe MIDI novo no lugar dos antigos, com as notas e os controles que soavam em cada um.
Result<Id> joinMidi(EngineContext& context, tracktion::Edit& edit, tracktion::AudioTrack& track,
                    const std::vector<tracktion::Clip*>& clips, tracktion::TimeRange range)
{
    struct Note {
        int pitch;
        double start;
        double length;
        int velocity;
        int colour;
    };
    struct Control {
        double at;
        int type;
        int value;
        int metadata;
    };
    const double from = toBeats(edit, range.getStart()).value;
    const auto name = clips.front()->getName();
    std::vector<Note> notes;
    std::vector<Control> controls;
    for (auto* clip : clips) {
        auto* midi = dynamic_cast<tracktion::MidiClip*>(clip);
        if (midi == nullptr) {
            return Error{"os clipes precisam ser do mesmo tipo"};
        }
        const auto time = clip->getPosition().time;
        const double clipStart = toBeats(edit, time.getStart()).value;
        const double clipEnd = toBeats(edit, time.getEnd()).value;
        const bool looped = midi->isLooping();
        const auto& list = looped ? midi->getSequenceLooped() : midi->getSequence();
        const double zero = clipStart - (looped ? 0.0 : midi->getOffsetInBeats().inBeats());
        for (const auto* note : list.getNotes()) {
            const double start = zero + note->getStartBeat().inBeats();
            const double begin = std::max(start, clipStart);
            const double stop = std::min(start + note->getLengthBeats().inBeats(), clipEnd);
            // nota que começa antes do corte do clipe não soa: fica de fora, como na reprodução
            if (start >= clipStart - 1e-9 && stop > begin) {
                notes.push_back({note->getNoteNumber(), begin - from, stop - begin, note->getVelocity(), note->getColour()});
            }
        }
        for (const auto* event : list.getControllerEvents()) {
            const double at = zero + event->getBeatPosition().inBeats();
            if (at >= clipStart - 1e-9 && at < clipEnd) {
                controls.push_back({at - from, event->getType(), event->getControllerValue(), event->getMetadata()});
            }
        }
    }
    context.beginChange(edit);
    reserveItemIds(edit);
    for (auto* clip : clips) {
        clip->removeFromParent();
    }
    const auto created = track.insertMIDIClip(name, range, nullptr);
    if (created == nullptr) {
        return Error{"não foi possível criar o clipe consolidado"};
    }
    auto& sequence = created->getSequence();
    auto* undo = &edit.getUndoManager();
    for (const auto& note : notes) {
        sequence.addNote(note.pitch, tracktion::BeatPosition::fromBeats(note.start),
                         tracktion::BeatDuration::fromBeats(note.length), note.velocity, note.colour, undo);
    }
    for (const auto& control : controls) {
        sequence.addControllerEvent(tracktion::BeatPosition::fromBeats(control.at), control.type, control.value,
                                    control.metadata, undo);
    }
    return idOf(created.get(), "não foi possível criar o clipe consolidado");
}

// Estica com o SoundTouch que o Tracktion já compila: o arquivo passa a valer N tempos no andamento atual.
void followTempo(tracktion::Edit& edit, tracktion::AudioClipBase& clip, bool follows)
{
    if (follows) {
        const auto info = tracktion::AudioFile(edit.engine, clip.getCurrentSourceFile()).getInfo();
        auto loop = clip.getLoopInfo();
        loop.setNumBeats(info.getLengthInSeconds() * edit.tempoSequence.getTempo(0)->getBpm() / 60.0);
        clip.setLoopInfo(loop);
        clip.setTimeStretchMode(tracktion::TimeStretcher::soundtouchBetter);
    }
    clip.setAutoTempo(follows);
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
        if (clip != nullptr && importFollows_) {
            followTempo(edit, *clip, true);
        }
        if (clip != nullptr && context_.edgeFade()) {
            fadeEdges(*clip);
        }
        return idOf(clip.get(), "não foi possível importar o áudio");
    });
}

void TracktionClips::setEdgeFade(bool enabled)
{
    context_.setEdgeFade(enabled);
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
        // o clipe nasce com o nome da faixa (o padrão do motor é em inglês)
        const auto clip = track.value()->insertMIDIClip(track.value()->getName(), {start, end}, nullptr);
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

Status TracktionClips::removeAll(const std::vector<Id>& clipIds)
{
    return context_.withEdit([this, &clipIds](tracktion::Edit& edit) -> Status {
        const auto idle = checkNotRecording(edit);
        if (!idle.ok()) {
            return idle;
        }
        std::vector<tracktion::Clip*> clips;
        for (const auto id : clipIds) {
            if (auto* clip = findClip(edit, id)) {
                clips.push_back(clip);
            }
        }
        if (clips.empty()) {
            return Error{"clipe não encontrado"};
        }
        reserveItemIds(edit);
        context_.beginChange(edit);
        for (auto* clip : clips) {
            clip->removeFromParent();
        }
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
        std::vector<tracktion::Clip*> marked;
        tracktion::AudioTrack* track = nullptr;
        std::optional<tracktion::TimePosition> first;
        std::optional<tracktion::TimePosition> last;
        for (const auto id : ids) {
            auto* clip = findClip(edit, id);
            if (clip == nullptr) {
                return Error{"clipe não encontrado"};
            }
            auto* owner = dynamic_cast<tracktion::AudioTrack*>(clip->getParent());
            if (clip->getClipSlot() != nullptr || owner == nullptr) {
                return Error{"a consolidação só junta clipes da timeline"};
            }
            if (track != nullptr && owner != track) {
                return Error{"os clipes precisam estar na mesma faixa"};
            }
            track = owner;
            const auto time = clip->getPosition().time;
            if (!first || time.getStart() < *first) {
                first = time.getStart();
            }
            if (!last || time.getStart() > *last) {
                last = time.getStart();
            }
            marked.push_back(clip);
        }
        // do primeiro ao último marcado: o que começa no meio entra junto
        std::vector<tracktion::Clip*> clips;
        std::optional<tracktion::TimePosition> end;
        for (auto* clip : track->getClips()) {
            const auto time = clip->getPosition().time;
            if (time.getStart() < *first || time.getStart() > *last) {
                continue;
            }
            if (takeOfClip(*clip).has_value()) {
                return Error{"clipe de take não entra na consolidação; tire-o do comp antes"};
            }
            if (!end || time.getEnd() > *end) {
                end = time.getEnd();
            }
            clips.push_back(clip);
        }
        last = end;
        if (marked.front()->isMidi()) {
            return joinMidi(context_, edit, *track, clips, {*first, *last});
        }
        auto folder = context_.file() != juce::File{} ? context_.file().getParentDirectory() : context_.draft();
        if (folder != juce::File{} && isStructured(edit.state)) {
            folder = projectSubfolder(folder, layout::kAudio);
        }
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

Result<ClipDetail> TracktionClips::detail(Id clipId) const
{
    return context_.withEdit([clipId](tracktion::Edit& edit) -> Result<ClipDetail> {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        ClipDetail out;
        out.midi = clip->isMidi();
        out.looped = clip->isLooping();
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(clip)) {
            out.gainDb = audio->getGainDB();
            out.fadeIn = audio->getFadeIn().inSeconds();
            out.fadeOut = audio->getFadeOut().inSeconds();
            out.followsTempo = audio->getAutoTempo();
            const auto source = audio->getCurrentSourceFile();
            out.file = toUtf8(source.getFullPathName());
            const auto info = tracktion::AudioFile(edit.engine, source).getInfo();
            out.sampleRate = static_cast<int>(info.sampleRate);
            out.bits = info.bitsPerSample;
            out.channels = info.numChannels;
        }
        return out;
    });
}

Status TracktionClips::setFollowsTempo(Id clipId, bool follows)
{
    return context_.withEdit([this, clipId, follows](tracktion::Edit& edit) -> Status {
        auto* audio = dynamic_cast<tracktion::AudioClipBase*>(findClip(edit, clipId));
        if (audio == nullptr) {
            return Error{"clipe de áudio não encontrado"};
        }
        if (audio->getClipSlot() != nullptr) {
            return Error{"clipe da Session sempre segue o andamento"};
        }
        if (audio->getAutoTempo() != follows) {
            context_.beginChange(edit);
            followTempo(edit, *audio, follows);
        }
        return success();
    });
}

Status TracktionClips::rename(Id clipId, const std::string& name)
{
    return context_.withEdit([this, clipId, &name](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        const auto text = toJuceString(name).trim().substring(0, 64);
        if (text.isEmpty()) {
            return Error{"o nome do clipe não pode ficar vazio"};
        }
        context_.beginChange(edit);
        clip->setName(text);
        return success();
    });
}

Status TracktionClips::setAudio(Id clipId, double gainDb, double fadeInSeconds, double fadeOutSeconds)
{
    return context_.withEdit([this, clipId, gainDb, fadeInSeconds, fadeOutSeconds](tracktion::Edit& edit) -> Status {
        auto* audio = dynamic_cast<tracktion::AudioClipBase*>(findClip(edit, clipId));
        if (audio == nullptr) {
            return Error{"clipe de áudio não encontrado"};
        }
        if (!std::isfinite(gainDb) || !std::isfinite(fadeInSeconds) || !std::isfinite(fadeOutSeconds)) {
            return Error{"valor inválido"};
        }
        context_.beginChange(edit);
        audio->setGainDB(static_cast<float>(gainDb));
        audio->setFadeIn(tracktion::TimeDuration::fromSeconds(std::max(0.0, fadeInSeconds)));
        audio->setFadeOut(tracktion::TimeDuration::fromSeconds(std::max(0.0, fadeOutSeconds)));
        return success();
    });
}

Status TracktionClips::setLooped(Id clipId, bool looped)
{
    return context_.withEdit([this, clipId, looped](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        if (clip->isLooping() == looped) {
            return success();
        }
        context_.beginChange(edit);
        if (!looped) {
            clip->disableLooping();
            return success();
        }
        // o trecho que o clipe toca hoje passa a ser a volta
        const auto position = clip->getPosition();
        if (clip->isMidi()) {
            const auto length = toBeats(edit, position.time.getEnd()).value - toBeats(edit, position.time.getStart()).value;
            const auto from = tracktion::BeatPosition::fromBeats(std::max(0.0, clip->getOffsetInBeats().inBeats()));
            clip->setLoopRangeBeats({from, from + tracktion::BeatDuration::fromBeats(length)});
        } else {
            const auto from = tracktion::toPosition(position.offset);
            clip->setLoopRange({from, from + position.time.getLength()});
        }
        return success();
    });
}

Status TracktionClips::trim(Id clipId, Beats start, Beats length)
{
    return context_.withEdit([this, clipId, start, length](tracktion::Edit& edit) -> Status {
        auto* clip = findClip(edit, clipId);
        if (clip == nullptr) {
            return Error{"clipe não encontrado"};
        }
        if (clip->getClipSlot() != nullptr) {
            return Error{"clipe de slot não tem início e fim na timeline"};
        }
        if (!isValidPosition(start) || !isValidLength(length)) {
            return Error{"início ou duração inválida"};
        }
        const auto from = toTime(edit, start);
        auto to = toTime(edit, Beats{start.value + length.value});
        if (!fitsInEdit(to)) {
            return Error{"o clipe passa do limite do projeto (48 h)"};
        }
        context_.beginChange(edit);
        if (from != clip->getPosition().time.getStart()) {
            clip->setStart(from, true, false);  // o conteúdo fica onde está na timeline
        }
        // áudio sem loop não passa do fim do arquivo
        if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(clip); audio != nullptr && !clip->isLooping()) {
            const auto position = clip->getPosition();
            const auto source = audio->getSourceLength();
            if (source.inSeconds() > 0.0) {
                to = std::min(to, position.time.getStart() + (source - position.offset));
            }
        }
        clip->setEnd(to, true);
        return success();
    });
}
}  // namespace daw
