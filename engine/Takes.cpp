#include "engine/Takes.h"

#include "engine/EngineContext.h"
#include "engine/NoteIds.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace daw {
namespace {
// Folga para o arredondamento das conversões entre beats e tempos.
constexpr double beatTolerance = 1.0e-6;
constexpr double timeTolerance = 1.0e-4;

struct Note {
    double start;  // beats a partir do início do trecho
    double length;
    int pitch;
    int velocity;
};

// Notas do clipe MIDI como vistas por ele (um corte desloca o conteúdo): as que soam na janela, recortadas
// no início, como em notesIn.
std::vector<Note> notesOf(tracktion::Edit& edit, tracktion::MidiClip& clip)
{
    const auto time = clip.getPosition().time;
    const double length = toBeats(edit, time.getEnd()).value - toBeats(edit, time.getStart()).value;
    const double offset = clip.getOffsetInBeats().inBeats();
    std::vector<Note> notes;
    for (auto* note : clip.getSequence().getNotes()) {
        const double start = note->getStartBeat().inBeats() - offset;
        const double first = std::max(start, 0.0);
        const double remaining = start + note->getLengthBeats().inBeats() - first;
        if (first < length - beatTolerance && remaining > beatTolerance) {
            notes.push_back({first, remaining, note->getNoteNumber(), note->getVelocity()});
        }
    }
    return notes;
}

// Notas do take que soam no trecho [from, to) da timeline (beats), recortadas nele.
std::vector<Note> notesIn(tracktion::Edit& edit, const juce::ValueTree& node, double from, double to)
{
    const double takeStart = toBeats(edit, takeRange(edit, node).getStart()).value;
    std::vector<Note> notes;
    for (int index = 0; index < node.getNumChildren(); ++index) {
        const auto item = node.getChild(index);
        const double start = takeStart + numberOf(item, takeNoteStartProperty);
        const double first = std::max(start, from);
        const double last = std::min(start + numberOf(item, takeNoteLengthProperty), to);
        if (last - first > beatTolerance) {
            notes.push_back({first - from, last - first, static_cast<int>(item.getProperty(takeNotePitchProperty)),
                             static_cast<int>(item.getProperty(takeNoteVelocityProperty))});
        }
    }
    return notes;
}

// As duas listas têm as mesmas notas (um corte pode encurtar a que passa do fim).
bool sameNotes(std::vector<Note> clip, std::vector<Note> take, double length)
{
    if (clip.size() != take.size()) {
        return false;
    }
    const auto order = [](const Note& a, const Note& b) { return std::tie(a.pitch, a.start) < std::tie(b.pitch, b.start); };
    std::sort(clip.begin(), clip.end(), order);
    std::sort(take.begin(), take.end(), order);
    return std::equal(clip.begin(), clip.end(), take.begin(), [length](const Note& a, const Note& b) {
        return a.pitch == b.pitch && a.velocity == b.velocity && std::abs(a.start - b.start) < timeTolerance
               && std::abs(std::min(a.length, length - a.start) - std::min(b.length, length - b.start)) < timeTolerance;
    });
}

// O conteúdo do clipe ainda é o de um take desta faixa? Não é depois de mover o clipe, trocá-lo de faixa
// ou editar notas; nesses casos um corte precisa guardar um take novo.
bool isCaptured(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::Clip& clip)
{
    const auto id = takeOfClip(clip);
    const auto found = id ? findTake(edit, *id) : std::nullopt;
    if (!found || found->track != &track) {
        return false;
    }
    const auto position = clip.getPosition();
    if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
        // Vale o trecho do arquivo, não a posição: o áudio continua recuperável depois de mover o clipe.
        const double from = position.offset.inSeconds();
        const double first = numberOf(found->node, takeOffsetProperty);
        return audio->getOriginalFile() == juce::File(found->node.getProperty(takeFileProperty).toString())
               && from >= first - timeTolerance
               && from + position.time.getLength().inSeconds()
                      <= first + numberOf(found->node, takeLengthProperty) + timeTolerance;
    }
    if (auto* midi = dynamic_cast<tracktion::MidiClip*>(&clip)) {
        const auto whole = takeRange(edit, found->node);
        const double from = toBeats(edit, position.time.getStart()).value;
        const double to = toBeats(edit, position.time.getEnd()).value;
        return from >= toBeats(edit, whole.getStart()).value - timeTolerance
               && to <= toBeats(edit, whole.getEnd()).value + timeTolerance
               && sameNotes(notesOf(edit, *midi), notesIn(edit, found->node, from, to), to - from);
    }
    return true;
}

// Registro de um take novo na faixa, ainda sem a fonte (arquivo ou notas).
juce::ValueTree addTake(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::TimePosition start)
{
    auto& undo = edit.getUndoManager();
    auto takes = track.state.getOrCreateChildWithName(takesType, &undo);
    const int number = static_cast<int>(takes.getProperty(takeNextProperty, 1));
    takes.setProperty(takeNextProperty, number + 1, &undo);

    juce::ValueTree node(takeType);
    node.setProperty(takeIdProperty, static_cast<juce::int64>(edit.createNewItemID().getRawID()), nullptr);
    node.setProperty(takeNameProperty, juce::String("take ") + juce::String(number), nullptr);
    node.setProperty(takeStartProperty, toBeats(edit, start).value, nullptr);
    takes.addChild(node, -1, &undo);
    return node;
}

void setAudio(juce::ValueTree& node, const juce::File& file, double offset, double seconds)
{
    node.setProperty(takeLengthProperty, seconds, nullptr);
    node.setProperty(takeFileProperty, file.getFullPathName(), nullptr);
    node.setProperty(takeOffsetProperty, offset, nullptr);
}

void setNotes(tracktion::Edit& edit, juce::ValueTree& node, tracktion::TimeRange range, const std::vector<Note>& notes)
{
    node.setProperty(takeLengthProperty, toBeats(edit, range.getEnd()).value - toBeats(edit, range.getStart()).value,
                     nullptr);
    for (const auto& note : notes) {
        juce::ValueTree item(takeNoteType);
        item.setProperty(takeNoteStartProperty, note.start, nullptr);
        item.setProperty(takeNoteLengthProperty, note.length, nullptr);
        item.setProperty(takeNotePitchProperty, note.pitch, nullptr);
        item.setProperty(takeNoteVelocityProperty, note.velocity, nullptr);
        node.addChild(item, -1, nullptr);
    }
}

// Gravando em loop o Tracktion guarda as voltas em takes dentro do próprio clipe (um arquivo ou uma
// sequência por volta): cada volta vira um take nosso. Vazio se o clipe é de uma passada só.
std::vector<juce::ValueTree> loopPasses(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::Clip& clip)
{
    std::vector<juce::ValueTree> passes;
    const auto position = clip.getPosition();
    if (auto* wave = dynamic_cast<tracktion::WaveAudioClip*>(&clip)) {
        juce::Array<juce::File> files;
        auto takes = wave->state.getChildWithName(tracktion::IDs::TAKES);
        for (int index = 0; index < takes.getNumChildren(); ++index) {
            auto take = takes.getChild(index);
            const auto file = tracktion::SourceFileReference(edit, take, tracktion::IDs::source).getFile();
            if (file.existsAsFile()) {
                files.addIfNotAlreadyThere(file);  // o motor repete o arquivo da primeira volta
            }
        }
        if (files.size() < 2) {
            return passes;
        }
        for (int index = 0; index < files.size(); ++index) {
            const double offset = index == 0 ? position.offset.inSeconds() : 0.0;
            const double length = std::min(tracktion::AudioFile(edit.engine, files[index]).getLength() - offset,
                                           position.time.getLength().inSeconds());
            if (length <= timeTolerance) {
                continue;
            }
            auto node = addTake(edit, track, position.time.getStart());
            setAudio(node, files[index], offset, length);
            passes.push_back(node);
        }
    } else if (auto* midi = dynamic_cast<tracktion::MidiClip*>(&clip); midi != nullptr && midi->hasAnyTakes()) {
        for (int index = 0; index < midi->getNumTakes(true); ++index) {
            midi->setCurrentTake(index);
            auto node = addTake(edit, track, position.time.getStart());
            setNotes(edit, node, position.time, notesOf(edit, *midi));
            passes.push_back(node);
        }
    }
    return passes;
}
}  // namespace

std::optional<TakeRef> findTake(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAudioTracks(edit)) {
        const auto takes = track->state.getChildWithName(takesType);
        for (int index = 0; index < takes.getNumChildren(); ++index) {
            auto node = takes.getChild(index);
            if (takeIdOf(node) == id) {
                return TakeRef{track, node};
            }
        }
    }
    return std::nullopt;
}

Id createTake(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::Clip& clip)
{
    const auto time = clip.getPosition().time;
    auto node = addTake(edit, track, time.getStart());
    if (auto* audio = dynamic_cast<tracktion::AudioClipBase*>(&clip)) {
        setAudio(node, audio->getOriginalFile(), clip.getPosition().offset.inSeconds(), time.getLength().inSeconds());
    } else if (auto* midi = dynamic_cast<tracktion::MidiClip*>(&clip)) {
        setNotes(edit, node, time, notesOf(edit, *midi));
    }
    const auto id = takeIdOf(node);
    clip.state.setProperty(clipTakeProperty, static_cast<juce::int64>(id), &edit.getUndoManager());
    return id;
}

void cutRegion(tracktion::Edit& edit, tracktion::AudioTrack& track, tracktion::TimeRange range,
               const std::set<Id>& keep)
{
    juce::Array<tracktion::Clip*> targets;
    for (auto* clip : track.getClips()) {
        if (keep.count(clipIdOf(*clip)) == 0 && clip->getPosition().time.overlaps(range)) {
            targets.add(clip);
        }
    }
    // O material antigo vira take antes de sair da timeline: nada se perde.
    for (auto* clip : targets) {
        if (!isCaptured(edit, track, *clip)) {
            createTake(edit, track, *clip);
        }
    }
    for (auto* clip : targets) {
        tracktion::deleteRegion(*clip, range);
    }
}

Status placeTake(tracktion::Edit& edit, tracktion::AudioTrack& track, const juce::ValueTree& node,
                 tracktion::TimeRange range)
{
    auto& undo = edit.getUndoManager();
    const auto id = static_cast<juce::int64>(takeIdOf(node));
    const auto name = node.getProperty(takeNameProperty).toString();

    if (kindOf(track) == TrackKind::midi) {
        auto clip = track.insertMIDIClip(name, range, nullptr);
        if (clip == nullptr) {
            return Error{"não foi possível criar o clipe do take"};
        }
        const auto notes = notesIn(edit, node, toBeats(edit, range.getStart()).value, toBeats(edit, range.getEnd()).value);
        for (const auto& note : notes) {
            auto* added = clip->getSequence().addNote(note.pitch, tracktion::BeatPosition::fromBeats(note.start),
                                                      tracktion::BeatDuration::fromBeats(note.length), note.velocity,
                                                      0, &undo);
            if (added != nullptr) {
                assignNoteId(edit, *added);
            }
        }
        clip->state.setProperty(clipTakeProperty, id, &undo);
        return success();
    }

    const double offset = numberOf(node, takeOffsetProperty)
                          + (range.getStart().inSeconds() - takeRange(edit, node).getStart().inSeconds());
    auto clip = track.insertWaveClip(name, juce::File(node.getProperty(takeFileProperty).toString()),
                                     tracktion::ClipPosition{range, tracktion::TimeDuration::fromSeconds(offset)},
                                     false);
    if (clip == nullptr) {
        return Error{"não foi possível criar o clipe do take"};
    }
    clip->state.setProperty(clipTakeProperty, id, &undo);
    return success();
}

void captureRecording(tracktion::Edit& edit, const std::vector<Id>& recorded)
{
    absolutizeReferences(edit);  // antes: clipe que sai daqui para o histórico já vai com caminho absoluto
    const std::set<Id> keep(recorded.begin(), recorded.end());
    for (auto* track : tracktion::getAudioTracks(edit)) {
        juce::Array<tracktion::Clip*> fresh;
        for (auto* clip : track->getClips()) {
            if (keep.count(clipIdOf(*clip)) != 0) {
                fresh.add(clip);
            }
        }
        for (auto* clip : fresh) {
            const auto range = clip->getPosition().time;
            cutRegion(edit, *track, range, keep);
            const auto passes = loopPasses(edit, *track, *clip);
            if (passes.empty()) {
                createTake(edit, *track, *clip);
                continue;
            }
            // O comp fica como se cada volta tivesse sido gravada por cima da anterior.
            clip->removeFromParent();
            for (const auto& node : passes) {
                const auto pass = takeRange(edit, node);
                cutRegion(edit, *track, pass, keep);
                placeTake(edit, *track, node, pass);
            }
        }
    }
    absolutizeReferences(edit);
}
}  // namespace daw
