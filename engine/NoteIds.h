#pragma once

#include "core/Id.h"

#include <tracktion_engine/tracktion_engine.h>

// Interno ao engine/: não incluir de app/.
namespace daw {
// O Tracktion não dá id às notas: o nosso fica no estado da nota. 0 = nota sem id.
Id noteIdOf(const tracktion::MidiNote& note);
Id assignNoteId(tracktion::Edit& edit, tracktion::MidiNote& note);

// Dá id às notas criadas pelo Tracktion (gravação); true se alguma ganhou.
bool assignMissingNoteIds(tracktion::Edit& edit);
}  // namespace daw
