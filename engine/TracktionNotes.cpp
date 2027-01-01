#include "engine/TracktionNotes.h"

#include "engine/Clips.h"
#include "engine/NoteIds.h"

#include "core/MidiTools.h"
#include "core/Scale.h"

#include <algorithm>

namespace daw {
namespace {
// Folga para o arredondamento das conversões (ex.: nota no ponto exato de um corte).
constexpr double beatTolerance = 1.0e-6;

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
    return start >= -beatTolerance && start < lengthInBeats(edit, clip) - beatTolerance;
}

Status validate(tracktion::Edit& edit, const tracktion::MidiClip& clip, const Note& note)
{
    if (!isValidPosition(note.start) || !isValidLength(note.length)) {
        return Error{"início ou duração inválida"};
    }
    if (note.start.value >= lengthInBeats(edit, clip) - beatTolerance) {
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

// Nota do core a partir da nota do motor (mesma conversão usada por list()).
Note toCoreNote(const tracktion::MidiClip& clip, const tracktion::MidiNote& note)
{
    const auto pitch = Pitch::from(note.getNoteNumber());
    // Velocidade 0 só aparece em arquivo editado à mão.
    const auto velocity = Velocity::from(juce::jlimit(1, 127, note.getVelocity()));
    return Note{noteIdOf(note), *pitch, Beats{std::max(0.0, startInClip(clip, note))},
                Beats{note.getLengthBeats().inBeats()}, *velocity};
}

// Aplica transform às notas visíveis do clipe, na mesma ordem. Tudo ou nada: se alguma nota
// resultante for inválida, nada muda. Uma transação de undo para o conjunto.
template <class Transform>
Status transformNotes(EngineContext& context, Id clipId, Transform transform)
{
    return withMidiClip(context, clipId, [&context, &transform](tracktion::Edit& edit, tracktion::MidiClip& clip) -> Status {
        std::vector<tracktion::MidiNote*> targets;
        Notes before;
        for (auto* note : clip.getSequence().getNotes()) {
            if (isVisible(edit, clip, *note)) {
                targets.push_back(note);
                before.push_back(toCoreNote(clip, *note));
            }
        }
        const auto after = transform(before);
        if (!after.ok()) {
            return after.error();
        }
        const Notes& next = after.value();
        bool changed = false;
        for (std::size_t i = 0; i < targets.size(); ++i) {
            const auto valid = validate(edit, clip, next[i]);
            if (!valid.ok()) {
                return valid;
            }
            changed = changed || next[i].pitch.value() != before[i].pitch.value()
                || next[i].start.value != before[i].start.value || next[i].length.value != before[i].length.value
                || next[i].velocity.value() != before[i].velocity.value();
        }
        if (!changed) {
            return success();
        }
        context.beginChange(edit);
        auto* undoManager = &edit.getUndoManager();
        for (std::size_t i = 0; i < targets.size(); ++i) {
            auto* note = targets[i];
            const Note& from = before[i];
            const Note& to = next[i];
            if (to.pitch.value() != from.pitch.value()) {
                note->setNoteNumber(to.pitch.value(), undoManager);
            }
            if (to.start.value != from.start.value || to.length.value != from.length.value) {
                note->setStartAndLength(contentStart(clip, to.start),
                                        tracktion::BeatDuration::fromBeats(to.length.value), undoManager);
            }
            if (to.velocity.value() != from.velocity.value()) {
                note->setVelocity(to.velocity.value(), undoManager);
            }
        }
        return success();
    });
}

tracktion::MidiNote* findNote(tracktion::Edit& edit, tracktion::MidiClip& clip, Id id)
{
    if (id == 0) {  // nota ainda sem id
        return nullptr;
    }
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

Status TracktionNotes::removeMany(Id clipId, const std::vector<Id>& noteIds)
{
    return withMidiClip(context_, clipId, [this, &noteIds](tracktion::Edit& edit, tracktion::MidiClip& clip) -> Status {
        std::vector<tracktion::MidiNote*> targets;
        for (const Id id : noteIds) {
            auto* note = findNote(edit, clip, id);
            if (note == nullptr) {
                return Error{"nota não encontrada"};
            }
            targets.push_back(note);
        }
        if (targets.empty()) {
            return success();
        }
        context_.beginChange(edit);
        for (auto* note : targets) {
            clip.getSequence().removeNote(*note, &edit.getUndoManager());
        }
        return success();
    });
}

Status TracktionNotes::transform(Id clipId, const Change& change)
{
    return transformNotes(context_, clipId, [&change](const Notes& notes) { return change(notes); });
}

Result<std::vector<Note>> TracktionNotes::list(Id clipId) const
{
    return withMidiClip(context_, clipId, [](tracktion::Edit& edit, tracktion::MidiClip& clip)
                                              -> Result<std::vector<Note>> {
        std::vector<Note> notes;
        for (auto* note : clip.getSequence().getNotes()) {
            if (!isVisible(edit, clip, *note)) {
                continue;
            }
            notes.push_back(toCoreNote(clip, *note));
        }
        return notes;
    });
}
Status TracktionNotes::quantise(Id clipId, Beats grid, double strength)
{
    return transformNotes(context_, clipId, [grid, strength](const Notes& notes) {
        return daw::quantise(notes, grid, strength);
    });
}

Status TracktionNotes::transpose(Id clipId, int semitones)
{
    return transformNotes(context_, clipId, [semitones](const Notes& notes) { return daw::transpose(notes, semitones); });
}

Status TracktionNotes::humanise(Id clipId, Beats timing, int velocity, std::uint64_t seed)
{
    return transformNotes(context_, clipId, [timing, velocity, seed](const Notes& notes) {
        return daw::humanise(notes, timing, velocity, seed);
    });
}

Status TracktionNotes::snapToScale(Id clipId, int root, ScaleType type)
{
    return transformNotes(context_, clipId, [root, type](const Notes& notes) {
        return daw::snapNotes(notes, root, type);
    });
}
}  // namespace daw
