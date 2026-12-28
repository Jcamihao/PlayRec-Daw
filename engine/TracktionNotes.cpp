#include "engine/TracktionNotes.h"

#include "engine/Clips.h"

#include <algorithm>

namespace daw {
namespace {
// O Tracktion não dá id às notas: o nosso fica no estado da nota. O contador fica no
// projeto e fora do undo, para um id nunca ser reaproveitado.
const juce::Identifier noteIdProperty{"dawNoteId"};
const juce::Identifier nextNoteIdProperty{"dawNextNoteId"};

Id noteIdOf(const tracktion::MidiNote& note)
{
    return static_cast<Id>(static_cast<juce::int64>(note.state[noteIdProperty]));
}

Id assignNoteId(tracktion::Edit& edit, tracktion::MidiNote& note)
{
    const auto next = std::max<juce::int64>(1, static_cast<juce::int64>(edit.state[nextNoteIdProperty]));
    edit.state.setProperty(nextNoteIdProperty, next + 1, nullptr);
    note.state.setProperty(noteIdProperty, next, nullptr);
    return static_cast<Id>(next);
}

// Início da nota em relação ao começo visível do clipe (um corte desloca o conteúdo).
double startInClip(const tracktion::MidiClip& clip, const tracktion::MidiNote& note)
{
    return note.getStartBeat().inBeats() - clip.getOffsetInBeats().inBeats();
}

double lengthInBeats(tracktion::Edit& edit, const tracktion::MidiClip& clip)
{
    const auto time = clip.getPosition().time;
    return toBeats(edit, time.getEnd()).value - toBeats(edit, time.getStart()).value;
}

// Notas cortadas para fora do clipe ficam escondidas.
bool isVisible(tracktion::Edit& edit, const tracktion::MidiClip& clip, const tracktion::MidiNote& note)
{
    const double start = startInClip(clip, note);
    return start >= 0.0 && start < lengthInBeats(edit, clip);
}

Status validate(tracktion::Edit& edit, const tracktion::MidiClip& clip, const Note& note)
{
    if (!isValidPosition(note.start) || !isValidLength(note.length)) {
        return Error{"início ou duração inválida"};
    }
    if (note.start.value >= lengthInBeats(edit, clip)) {
        return Error{"a nota começa depois do fim do clipe"};
    }
    return success();
}

tracktion::BeatPosition contentStart(const tracktion::MidiClip& clip, Beats startInClipBeats)
{
    return tracktion::BeatPosition::fromBeats(startInClipBeats.value + clip.getOffsetInBeats().inBeats());
}

template <class Operation>
auto withMidiClip(const EngineContext& context, Id id, Operation&& operation)
    -> std::invoke_result_t<Operation, tracktion::Edit&, tracktion::MidiClip&>
{
    using Outcome = std::invoke_result_t<Operation, tracktion::Edit&, tracktion::MidiClip&>;
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Outcome {
        auto* clip = dynamic_cast<tracktion::MidiClip*>(findClip(edit, id));
        if (clip == nullptr) {
            return Error{"clipe MIDI não encontrado"};
        }
        return operation(edit, *clip);
    });
}

tracktion::MidiNote* findNote(tracktion::Edit& edit, tracktion::MidiClip& clip, Id id)
{
    for (auto* note : clip.getSequence().getNotes()) {
        if (noteIdOf(*note) == id && isVisible(edit, clip, *note)) {
            return note;
        }
    }
    return nullptr;
}
}  // namespace

Result<Id> TracktionNotes::add(Id clipId, const Note& note)
{
    return withMidiClip(context_, clipId, [this, &note](tracktion::Edit& edit, tracktion::MidiClip& clip) -> Result<Id> {
        const auto valid = validate(edit, clip, note);
        if (!valid.ok()) {
            return valid.error();
        }
        context_.beginChange(edit);
        auto* added = clip.getSequence().addNote(note.pitch.value(), contentStart(clip, note.start),
                                                 tracktion::BeatDuration::fromBeats(note.length.value),
                                                 note.velocity.value(), 0, &edit.getUndoManager());
        if (added == nullptr) {
            return Error{"não foi possível criar a nota"};
        }
        return assignNoteId(edit, *added);
    });
}

Status TracktionNotes::update(Id clipId, const Note& note)
{
    return withMidiClip(context_, clipId, [this, &note](tracktion::Edit& edit, tracktion::MidiClip& clip) -> Status {
        auto* found = findNote(edit, clip, note.id);
        if (found == nullptr) {
            return Error{"nota não encontrada"};
        }
        const auto valid = validate(edit, clip, note);
        if (!valid.ok()) {
            return valid;
        }
        context_.beginChange(edit);
        auto* undoManager = &edit.getUndoManager();
        found->setNoteNumber(note.pitch.value(), undoManager);
        found->setStartAndLength(contentStart(clip, note.start),
                                 tracktion::BeatDuration::fromBeats(note.length.value), undoManager);
        found->setVelocity(note.velocity.value(), undoManager);
        return success();
    });
}

Status TracktionNotes::remove(Id clipId, Id noteId)
{
    return withMidiClip(context_, clipId, [this, noteId](tracktion::Edit& edit, tracktion::MidiClip& clip) -> Status {
        auto* note = findNote(edit, clip, noteId);
        if (note == nullptr) {
            return Error{"nota não encontrada"};
        }
        context_.beginChange(edit);
        clip.getSequence().removeNote(*note, &edit.getUndoManager());
        return success();
    });
}

Result<std::vector<Note>> TracktionNotes::list(Id clipId) const
{
    return withMidiClip(context_, clipId, [this](tracktion::Edit& edit, tracktion::MidiClip& clip)
                                              -> Result<std::vector<Note>> {
        std::vector<Note> notes;
        for (auto* note : clip.getSequence().getNotes()) {
            if (!isVisible(edit, clip, *note)) {
                continue;
            }
            auto id = noteIdOf(*note);
            if (id == 0) {  // nota gravada: ganha id na primeira listagem
                context_.markChanged();
                id = assignNoteId(edit, *note);
            }
            const auto pitch = Pitch::from(note->getNoteNumber());
            // Velocidade 0 só aparece em arquivo editado à mão.
            const auto velocity = Velocity::from(juce::jlimit(1, 127, note->getVelocity()));
            notes.push_back(Note{id, *pitch, Beats{startInClip(clip, *note)},
                                 Beats{note->getLengthBeats().inBeats()}, *velocity});
        }
        return notes;
    });
}
}  // namespace daw
