#include "engine/PluginScan.h"

#include "engine/Conversions.h"

namespace daw {
namespace {
constexpr const char* scanPrefix = "--PluginScan:";  // prefixo que o Tracktion passa ao filho
}  // namespace

ScanWorker startPluginScanWorker(const std::string& commandLine)
{
    if (!commandLine.starts_with(scanPrefix)) {
        return ScanWorker::notRequested;
    }
    return tracktion::PluginManager::startChildProcessPluginScan(toJuceString(commandLine)) ? ScanWorker::connected
                                                                                            : ScanWorker::failed;
}

bool runPluginScanWorker(const std::string& commandLine)
{
    if (!commandLine.starts_with(scanPrefix)) {
        return false;
    }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    if (tracktion::PluginManager::startChildProcessPluginScan(toJuceString(commandLine))) {
        juce::MessageManager::getInstance()->runDispatchLoop();  // o filho sai quando o pai desconecta
    }
    return true;  // mesmo sem conexão: o filho nunca sobe a DAW
}
}  // namespace daw
