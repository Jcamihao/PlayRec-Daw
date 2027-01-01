#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

// O disco de quatro sulcos da abertura e da janela de atualização, e a marca do app (mockups Abertura e Atualizacao).
namespace daw::ui {
enum class Groove { empty, full, part, spin, fail };

struct GrooveState {
    Groove kind = Groove::empty;
    float fraction = 0.0f;  // só em part
};

// area: o quadrado do SVG (base de 200). grooves: de fora para dentro. turn: 0..1, a volta dos sulcos que giram.
void paintDisc(juce::Graphics& g, juce::Rectangle<float> area, const std::array<GrooveState, 4>& grooves, float turn);
void paintMark(juce::Graphics& g, juce::Rectangle<float> area);  // base de 64
}  // namespace daw::ui
