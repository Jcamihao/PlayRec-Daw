#pragma once

#include "core/InputChannels.h"
#include "ui/options/PreferencesStore.h"

#include <optional>

namespace daw::ui {
// Como a entrada aparece na escolha da faixa: com o nome dado nas Opções. nullopt: escondida lá.
inline std::optional<std::string> inputMenuLabel(const daw::InputChannel& channel)
{
    const auto& prefs = preferences();
    if (inputHidden(prefs, channel.key)) {
        return std::nullopt;
    }
    const auto name = inputName(prefs, channel.key);
    return name.empty() ? channel.label : channel.key + " (" + name + ")";
}
}  // namespace daw::ui
