#pragma once

#include "engine/Conversions.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Liga as entradas às faixas armadas: cada faixa usa a entrada escolhida em setInput;
// sem escolha, áudio usa a entrada padrão e MIDI, todas as ativas. Sem monitoração por software.
// Durante a gravação não altera nada.
Status connectArmedInputs(tracktion::Edit& edit);

// Entrada de áudio que a faixa usa (a escolhida, ou a padrão sem escolha); nullptr se não há.
tracktion::InputDeviceInstance* waveInputFor(tracktion::Engine& engine,
                                             const juce::Array<tracktion::InputDeviceInstance*>& inputs,
                                             const tracktion::Track& track);

// Portas de entrada disponíveis: os nomes dos canais da entrada escolhida em `in`
// (faixas de áudio) ou as entradas MIDI (faixas MIDI).
std::vector<std::string> inputDeviceNames(tracktion::Engine& engine, bool midi);

// Erro se não há faixa armada ou se alguma faixa armada ficou sem entrada.
Status checkArmedTracksHaveInput(tracktion::Edit& edit);
}  // namespace daw
