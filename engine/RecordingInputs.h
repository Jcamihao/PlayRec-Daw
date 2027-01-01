#pragma once

#include "core/InputChannels.h"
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

// Nomes que o driver dá aos canais de entrada abertos; vazio sem placa.
std::vector<std::string> inputChannelNames(tracktion::Engine& engine);

// Abre como par estéreo os canais que alguma faixa pede em par; os demais, um a um. Gravando, não mexe.
void applyInputPairs(tracktion::Edit& edit);

// Entradas disponíveis: os canais e pares ("Entrada 1", "Entrada 1+2") da placa aberta
// (faixas de áudio) ou as entradas MIDI (faixas MIDI).
std::vector<std::string> inputDeviceNames(tracktion::Engine& engine, bool midi);

// Erro se não há faixa armada ou se alguma faixa armada ficou sem entrada.
Status checkArmedTracksHaveInput(tracktion::Edit& edit);
}  // namespace daw
