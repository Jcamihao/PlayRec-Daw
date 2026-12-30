#pragma once

#include <juce_core/juce_core.h>

namespace daw::ui {
// "PlayRecDAW --snapshot <pasta>": grava PNGs de cada tema, tamanho e diálogo, e sai.
int runSnapshot(const juce::File& outputDir, bool openAudio);
}  // namespace daw::ui
