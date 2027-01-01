#pragma once

#include "core/CountIn.h"
#include "core/LoopInfo.h"
#include "core/Quantisation.h"
#include "core/TransportState.h"

#include <juce_core/juce_core.h>

namespace daw {
class Backend;
}

namespace daw::ui {
// Foto do estado que a barra de transporte mostra. Lida das portas a cada atualização.
struct TransportView {
    bool projectOpen = false;
    bool unsaved = false;
    juce::String projectName;
    TransportState state = TransportState::stopped;
    bool tempoKnown = false;
    double tempo = 120.0;
    bool loopKnown = false;
    LoopInfo loop{Beats{0.0}, Beats{0.0}, false};
    bool metronome = false;
    CountIn countIn = CountIn::off;
    Quantisation quantisation = Quantisation::bar;
    double beats = 0.0;
    double seconds = 0.0;
    bool canUndo = false;
    bool canRedo = false;
    double sampleRate = 0.0;  // 0 = sem áudio
    bool hasInput = false;
    double cpu = 0.0;  // carga do áudio, de 0 a 1
};

TransportView readTransportView(Backend& backend);

// Posição em compassos (4/4): "bar.beat.tick". Duração usa o mesmo formato, começando do zero.
juce::String formatPosition(double beats);
juce::String formatDuration(double beats);
juce::String formatClock(double seconds);
juce::String quantisationLabel(Quantisation quantisation);
}  // namespace daw::ui
