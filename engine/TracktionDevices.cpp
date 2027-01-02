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

// Recebe na thread MIDI e repassa na de mensagens.
class TracktionDevices::MidiTap : public tracktion::PhysicalMidiInputDevice::Listener {
public:
    using Callback = std::function<void(const MidiEvent&)>;
    explicit MidiTap(Callback callback) : callback_(std::make_shared<Callback>(std::move(callback))) {}

    void handleIncomingMidiMessage(const juce::MidiMessage& message) override
    {
        MidiEvent event;
        if (message.isController()) {
            event = {false, message.getChannel(), message.getControllerNumber(), message.getControllerValue()};
        } else if (message.isNoteOnOrOff()) {
            event = {true, message.getChannel(), message.getNoteNumber(),
                     message.isNoteOn() ? static_cast<int>(message.getVelocity()) : 0};
        } else {
            return;
        }
        // Fraco: um aviso pendente não chama depois de o tap sair.
        juce::MessageManager::callAsync([weak = std::weak_ptr<Callback>(callback_), event] {
            if (const auto callback = weak.lock()) {
                (*callback)(event);
            }
        });
    }

private:
    std::shared_ptr<Callback> callback_;
};

TracktionDevices::TracktionDevices(EngineContext& context) : context_(context)
{
    context_.engine().getDeviceManager().addChangeListener(this);
    // Reiniciar o dispositivo (buffer, taxa) recria as entradas sem aviso do DeviceManager do motor.
    context_.engine().getDeviceManager().deviceManager.addChangeListener(this);
}

TracktionDevices::~TracktionDevices()
{
    setMidiListener({});
    context_.engine().getDeviceManager().deviceManager.removeChangeListener(this);
    context_.engine().getDeviceManager().removeChangeListener(this);
}

void TracktionDevices::setMidiListener(std::function<void(const MidiEvent&)> listener)
{
    if (tap_ != nullptr) {
        for (const auto& midi : context_.engine().getDeviceManager().getMidiInDevices()) {
            if (auto* physical = dynamic_cast<tracktion::PhysicalMidiInputDevice*>(midi.get())) {
                physical->removeListener(tap_.get());
            }
        }
        tap_.reset();
    }
    if (listener) {
        tap_ = std::make_unique<MidiTap>(std::move(listener));
        attachMidiTap();
    }
}

// Porta nova ou recriada precisa do tap de novo; ligar duas vezes não repete.
void TracktionDevices::attachMidiTap()
{
    if (tap_ == nullptr) {
        return;
    }
    for (const auto& midi : context_.engine().getDeviceManager().getMidiInDevices()) {
        if (auto* physical = dynamic_cast<tracktion::PhysicalMidiInputDevice*>(midi.get())) {
            physical->addListener(tap_.get());
        }
    }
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
    attachMidiTap();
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
