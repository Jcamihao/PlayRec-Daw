#pragma once

#include "engine/Conversions.h"

// Interno ao engine/: não incluir de app/.
namespace daw {
// Liga as entradas ativas às faixas armadas: a entrada de áudio padrão nas faixas de
// áudio, todas as entradas MIDI nas faixas MIDI. Sem monitoração do áudio por software.
// Durante a gravação não altera nada.
Status connectArmedInputs(tracktion::Edit& edit);

// Erro se não há faixa armada ou se alguma faixa armada ficou sem entrada.
Status checkArmedTracksHaveInput(tracktion::Edit& edit);
}  // namespace daw
