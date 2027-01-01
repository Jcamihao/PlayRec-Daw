#pragma once

// Linha do timbre no cabeçalho da faixa (design Faixas: tbL e tbS). Sem JUCE: testada em tests/timbre_line_test.cpp.
// O desenho fica em TimelineBody::paintTrackHeader.

namespace daw::ui::timbres {
enum class LineMode { none, full, compact };

// 88 px ou mais: linha com o nome. De 56 a 87: botão pequeno com ícone e asterisco. Menos de 56 (recolhida): nada.
// Sem timbre: nada.
inline LineMode lineModeFor(float height, bool attached)
{
    if (!attached || height < 56.0f) {
        return LineMode::none;
    }
    return height >= 88.0f ? LineMode::full : LineMode::compact;
}
}  // namespace daw::ui::timbres
