#include "engine/PluginScan.h"

#include "engine/Conversions.h"

namespace daw {
bool runPluginScanWorker(const std::string& commandLine)
{
    if (commandLine.empty()) {
        return false;
    }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    if (!tracktion::PluginManager::startChildProcessPluginScan(toJuceString(commandLine))) {
        return false;
    }
    juce::MessageManager::getInstance()->runDispatchLoop();  // o filho sai quando o pai desconecta
    return true;
}
}  // namespace daw
