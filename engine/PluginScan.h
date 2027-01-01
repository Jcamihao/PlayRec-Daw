#pragma once

#include <string>

namespace daw {
// O scan roda num processo filho (o próprio executável): um VST3 que trava ou cai não derruba o app.
// Chamar no início do main: true significa que este processo era o filho e já terminou.
bool runPluginScanWorker(const std::string& commandLine);

// Para o app com janela, que já tem loop de mensagens: só conecta. Quem recebe "connected" não abre nada.
enum class ScanWorker { notRequested, connected, failed };
ScanWorker startPluginScanWorker(const std::string& commandLine);
}  // namespace daw
