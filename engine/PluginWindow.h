#pragma once

#include "engine/Conversions.h"

#include <memory>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Janela do editor do plugin; nullptr se o plugin não carregou ou não tem editor.
std::unique_ptr<juce::Component> makePluginWindow(tracktion::PluginWindowState& state);
}  // namespace daw
