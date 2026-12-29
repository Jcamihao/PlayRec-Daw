#pragma once

#include "engine/Conversions.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Escreve no CachedValue (com undo) e reflete no parâmetro que o áudio usa.
// VolumeAndPanPlugin::setSliderPos/setPan gravam sem UndoManager.
void writeVolume(tracktion::VolumeAndPanPlugin& plugin, float sliderPosition);
void writePan(tracktion::VolumeAndPanPlugin& plugin, float pan);

// Undo/redo muda o estado sem atualizar os parâmetros: chamar depois.
void refreshMixerParameters(tracktion::Edit& edit);
}  // namespace daw
