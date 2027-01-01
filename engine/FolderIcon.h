#pragma once

#include <juce_core/juce_core.h>

namespace daw {
// Dá à pasta do projeto o ícone do app no Explorer (desktop.ini). Fora do Windows não faz nada.
// Falhar aqui não atrapalha o salvamento.
void markProjectFolder(const juce::File& folder);
}  // namespace daw
