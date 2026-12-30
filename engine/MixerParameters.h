#pragma once

#include "engine/Conversions.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Escreve no CachedValue (com undo) e reflete no parâmetro que o áudio usa.
// VolumeAndPanPlugin::setSliderPos/setPan gravam sem UndoManager.
void writeVolume(tracktion::VolumeAndPanPlugin& plugin, float sliderPosition);
void writePan(tracktion::VolumeAndPanPlugin& plugin, float pan);

// Desfaz ou refaz e leva o resultado aos parâmetros (o undo muda só o estado).
void undoOrRedo(tracktion::Edit& edit, bool redo);

// Recalcula já o cache de todas as curvas de automação, sem esperar o timer do Tracktion.
void updateAutomationStreams(tracktion::Edit& edit);
}  // namespace daw
