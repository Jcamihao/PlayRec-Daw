#pragma once

#include "engine/Conversions.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Liga as entradas às faixas armadas: cada faixa usa a entrada escolhida em setInput;
// sem escolha, áudio usa a entrada padrão e MIDI, todas as ativas. Sem monitoração por software.
// Durante a gravação não altera nada.
Status connectArmedInputs(tracktion::Edit& edit);

// A entrada existe (do tipo da faixa)? Nome como em devices.
bool inputDeviceExists(tracktion::Engine& engine, const std::string& name, bool midi);

// Erro se não há faixa armada ou se alguma faixa armada ficou sem entrada.
Status checkArmedTracksHaveInput(tracktion::Edit& edit);
}  // namespace daw
