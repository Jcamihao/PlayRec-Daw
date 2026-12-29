#pragma once

#include "core/Colour.h"
#include "engine/EngineContext.h"

#include <optional>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Cor própria de faixa, grupo ou clipe; fica no estado do item, então vai para o projeto e tem undo.
inline const juce::Identifier colourProperty{"dawColour"};

inline std::optional<Colour> colourOf(const juce::ValueTree& state)
{
    return Colour::from(toUtf8(state.getProperty(colourProperty).toString()));
}

// nullopt remove a propriedade: o item volta à cor padrão.
inline void writeColour(juce::ValueTree& state, std::optional<Colour> colour, juce::UndoManager& undo)
{
    if (colour) {
        state.setProperty(colourProperty, toJuceString(colour->hex()), &undo);
    } else {
        state.removeProperty(colourProperty, &undo);
    }
}
}  // namespace daw
