#include "engine/NoteIds.h"

#include "engine/Slots.h"

#include <algorithm>

namespace daw {
namespace {
// O contador fica no projeto e fora do undo, para um id nunca ser reaproveitado.
const juce::Identifier noteIdProperty{"dawNoteId"};
const juce::Identifier nextNoteIdProperty{"dawNextNoteId"};
}  // namespace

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

bool assignMissingNoteIds(tracktion::Edit& edit)
{
    bool assigned = false;
    const auto assign = [&edit, &assigned](tracktion::Clip& clip) {
        auto* midi = dynamic_cast<tracktion::MidiClip*>(&clip);
        if (midi == nullptr) {
            return;
        }
        for (auto* note : midi->getSequence().getNotes()) {
            if (noteIdOf(*note) == 0) {
                assignNoteId(edit, *note);
                assigned = true;
            }
        }
    };
    for (auto* track : tracktion::getAudioTracks(edit)) {
        for (auto* clip : track->getClips()) {
            assign(*clip);
        }
        forEachSlotClip(*track, [&assign](tracktion::Clip& clip, int) { assign(clip); });  // gravação em slot
    }
    return assigned;
}
}  // namespace daw
