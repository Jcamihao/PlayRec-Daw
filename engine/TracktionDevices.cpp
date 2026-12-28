#include "engine/TracktionDevices.h"

#include "engine/EngineContext.h"

namespace daw {
namespace {
// Nomes das placas do tipo atual (WASAPI), não os pares de canais do Tracktion.
juce::StringArray audioDeviceNames(juce::AudioDeviceManager& audio, bool input)
{
    auto* type = audio.getCurrentDeviceTypeObject();
    if (type == nullptr) {
        return {};
    }
    type->scanForDevices();
    return type->getDeviceNames(input);
}
}  // namespace

Result<std::vector<DeviceInfo>> TracktionDevices::list() const
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();

    std::vector<DeviceInfo> devices;
    for (const bool input : {false, true}) {
        for (const auto& name : audioDeviceNames(manager.deviceManager, input)) {
            devices.push_back({toUtf8(name), input, false});
        }
    }
    for (const auto& midi : manager.getMidiInDevices()) {
        devices.push_back({toUtf8(midi->getName()), true, true});
    }
    return devices;
}

Status TracktionDevices::selectOutput(const std::string& name)
{
    return selectAudioDevice(name, false);
}

Status TracktionDevices::selectInput(const std::string& name)
{
    return selectAudioDevice(name, true);
}

Status TracktionDevices::enableMidiInput(const std::string& name)
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();

    for (const auto& midi : manager.getMidiInDevices()) {
        if (midi->getName() == toJuceString(name)) {
            midi->setEnabled(true);
            if (!midi->isEnabled()) {
                return Error{"não foi possível ativar a entrada MIDI"};
            }
            return success();
        }
    }
    return Error{"entrada MIDI não encontrada"};
}

Status TracktionDevices::selectAudioDevice(const std::string& name, bool input)
{
    auto& manager = context_.engine().getDeviceManager();
    auto& audio = manager.deviceManager;
    const auto deviceName = toJuceString(name);
    if (!audioDeviceNames(audio, input).contains(deviceName)) {
        return Error{"dispositivo não encontrado"};
    }

    auto setup = audio.getAudioDeviceSetup();
    if (input) {
        setup.inputDeviceName = deviceName;
        setup.useDefaultInputChannels = true;
    } else {
        setup.outputDeviceName = deviceName;
        setup.useDefaultOutputChannels = true;
    }
    const auto error = audio.setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty()) {
        return Error{toUtf8(error)};
    }
    manager.saveSettings();
    manager.dispatchPendingUpdates();
    return success();
}
}  // namespace daw
