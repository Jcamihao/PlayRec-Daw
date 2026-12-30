#pragma once

#include "ui/timeline/TimelineDraw.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <string>

namespace daw::ui {
// Cor de faixa ou clipe: token do tema (paleta padrão) ou cor escolhida pelo usuário.
struct Tint {
    juce::Colour bg;
    juce::Colour ink;
    juce::Colour fio;  // contorno e arco de pan; contorno do tema quando a cor é quase preta
};

inline Tint tintOfToken(const juce::String& prefix, int number)
{
    const auto name = prefix + "-" + juce::String(number);
    return Tint{token(name), token(name + "-texto"), token(name)};
}

// Cor escolhida pelo usuário: texto escuro ou claro pela luminância; contorno quando a cor é quase preta.
inline Tint tintOfHex(const std::string& hex)
{
    const auto colour = draw::hexColour(hex);
    const auto luminance = draw::relativeLuminance(colour);
    return Tint{colour, luminance > 0.179 ? token("cor-texto-escuro") : token("cor-texto-claro"),
                luminance < 0.12 ? token("cor-contorno") : colour};
}
}  // namespace daw::ui
