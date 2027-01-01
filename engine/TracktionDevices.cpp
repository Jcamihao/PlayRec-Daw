#include "engine/TracktionDevices.h"

#include "engine/RecordingInputs.h"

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

TracktionDevices::TracktionDevices(EngineContext& context) : context_(context)
{
    context_.engine().getDeviceManager().addChangeListener(this);
    // Reiniciar o dispositivo (buffer, taxa) recria as entradas sem aviso do DeviceManager do motor.
    context_.engine().getDeviceManager().deviceManager.addChangeListener(this);
}

TracktionDevices::~TracktionDevices()
{
    context_.engine().getDeviceManager().deviceManager.removeChangeListener(this);
    context_.engine().getDeviceManager().removeChangeListener(this);
}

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
        devices.push_back({toUtf8(midi->getName()), true, true, midi->isEnabled()});
    }
    return devices;
}

DeviceStatus TracktionDevices::status() const
{
    auto& audio = context_.engine().getDeviceManager().deviceManager;
    auto* device = audio.getCurrentAudioDevice();
    if (device == nullptr) {
        return {};
    }
    const auto setup = audio.getAudioDeviceSetup();
    DeviceStatus status;
    if (!device->getActiveOutputChannels().isZero()) {
        status.output = toUtf8(setup.outputDeviceName);
    }
    if (!device->getActiveInputChannels().isZero()) {
        status.input = toUtf8(setup.inputDeviceName);
    }
    status.sampleRate = device->getCurrentSampleRate();
    status.cpu = context_.engine().getDeviceManager().getCpuUsage();
    return status;
}

std::vector<InputChannel> TracktionDevices::inputChannels() const
{
    return inputChannelsOf(inputChannelNames(context_.engine()));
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
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }

    for (const auto& midi : manager.getMidiInDevices()) {
        if (midi->getName() == toJuceString(name)) {
            midi->setEnabled(true);
            if (!midi->isEnabled()) {
                return Error{"não foi possível ativar a entrada MIDI"};
            }
            // Cobre a entrada já ativa; a recém-ativada só aparece no aviso assíncrono.
            return reconnectArmedTracks();
        }
    }
    return Error{"entrada MIDI não encontrada"};
}

Status TracktionDevices::disableMidiInput(const std::string& name)
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }
    for (const auto& midi : manager.getMidiInDevices()) {
        if (midi->getName() == toJuceString(name)) {
            midi->setEnabled(false);
            return reconnectArmedTracks();
        }
    }
    return Error{"entrada MIDI não encontrada"};
}

void TracktionDevices::setRecordBits(int bits)
{
    recordBits_ = bits;
    applyRecordBits();
}

void TracktionDevices::applyRecordBits()
{
    if (recordBits_ == 0) {
        return;
    }
    for (auto* input : context_.engine().getDeviceManager().getWaveInputDevices()) {
        input->setBitDepth(recordBits_);
    }
}

// Trocar de dispositivo recria o contexto do motor e descarta o que está sendo gravado.
Status TracktionDevices::checkIdle()
{
    if (!context_.withEdit([](tracktion::Edit&) { return success(); }).ok()) {
        return success();
    }
    return context_.withEdit([](tracktion::Edit& edit) { return checkNotRecording(edit); });
}

// Sem projeto aberto não há faixa a religar.
Status TracktionDevices::reconnectArmedTracks()
{
    if (!context_.withEdit([](tracktion::Edit&) { return success(); }).ok()) {
        return success();
    }
    return context_.withEdit([](tracktion::Edit& edit) {
        const auto connected = connectArmedInputs(edit);
        edit.restartPlayback();
        syncMonitors(edit);  // o dispositivo novo tem instâncias novas, sem o consumidor do monitor
        return connected;
    });
}

void TracktionDevices::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    auto& manager = context_.engine().getDeviceManager();
    if (source == &manager.deviceManager) {
        manager.dispatchPendingUpdates();  // termina o reinício, que recria as instâncias de entrada
        applyRecordBits();
        context_.withEdit([](tracktion::Edit& edit) {
            syncMonitors(edit);
            return success();
        });
        return;
    }
    applyRecordBits();  // entradas recriadas
    // Uma falha aqui reaparece no rec, que religa e informa o erro.
    reconnectArmedTracks();
}

Status TracktionDevices::selectAudioDevice(const std::string& name, bool input)
{
    auto& manager = context_.engine().getDeviceManager();
    auto& audio = manager.deviceManager;
    const auto deviceName = toJuceString(name);
    if (!audioDeviceNames(audio, input).contains(deviceName)) {
        return Error{"dispositivo não encontrado"};
    }

    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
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
