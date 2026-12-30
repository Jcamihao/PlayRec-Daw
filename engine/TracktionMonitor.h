#pragma once

#include "engine/MonitorPlugin.h"

#include <tracktion_engine/tracktion_engine.h>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Registra o tipo do plugin de monitor no motor (antes de abrir qualquer Edit).
void registerMonitorType(tracktion::PluginManager& manager);

// Plugin de monitor da faixa, ou nullptr.
MonitorPlugin* monitorPluginOf(tracktion::Track& track);

// Põe o plugin no início da cadeia de uma faixa de áudio, se ainda não tem. undo só quando a faixa
// é criada na mesma transação; nas demais (projeto antigo aberto) nullptr, para não entrar no desfazer.
void ensureMonitorPlugin(tracktion::Edit& edit, tracktion::AudioTrack& track, juce::UndoManager* undo);

// Atualiza modo, entrada e trechos de cada faixa de áudio e mantém o monitor do dispositivo desligado.
// Thread de mensagens, a cada mudança do projeto.
void syncMonitors(tracktion::Edit& edit);

// Solta a entrada das faixas antes de o Edit ser fechado.
void unbindMonitors(tracktion::Edit& edit);

// Monitor do próprio dispositivo sempre off: quem toca é o plugin, não o Tracktion.
void disableWaveMonitoring(tracktion::Engine& engine);
}  // namespace daw
