#include "engine/TracktionAudioSetup.h"

#include "engine/TracktionDevices.h"

namespace daw {
namespace {
// Nomes de tipo do JUCE no Windows. O modo exclusivo não é exposto (não foi pedido).
std::optional<DriverKind> kindOf(const juce::String& typeName)
{
    if (typeName == "Windows Audio") {
        return DriverKind::Wasapi;
    }
    if (typeName == "Windows Audio (Low Latency Mode)") {
        return DriverKind::WasapiLowLatency;
    }
    if (typeName == "ASIO") {
        return DriverKind::Asio;
    }
    return std::nullopt;
}

juce::AudioIODeviceType* typeOf(juce::AudioDeviceManager& audio, DriverKind kind)
{
    const auto& types = audio.getAvailableDeviceTypes();
    for (int i = 0; i < types.size(); ++i) {
        if (kindOf(types[i]->getTypeName()) == kind) {
            return types[i];
        }
    }
    return nullptr;
}

template <class T>
std::vector<T> toVector(const juce::Array<T>& values)
{
    std::vector<T> out;
    for (const auto& value : values) {
        out.push_back(value);
    }
    return out;
}
}  // namespace

TracktionAudioSetup::TracktionAudioSetup(EngineContext& context) : context_(context) {}

Result<std::vector<DriverKind>> TracktionAudioSetup::drivers() const
{
    auto& audio = context_.engine().getDeviceManager().deviceManager;
    const auto& types = audio.getAvailableDeviceTypes();
    std::vector<DriverKind> out;
    for (int i = 0; i < types.size(); ++i) {
        if (const auto kind = kindOf(types[i]->getTypeName())) {
            out.push_back(*kind);
        }
    }
    return out;
}

Result<AudioSetup> TracktionAudioSetup::current() const
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    auto* device = manager.deviceManager.getCurrentAudioDevice();
    if (device == nullptr) {
        return Error{"nenhuma placa de áudio aberta"};
    }
    const auto kind = kindOf(device->getTypeName());
    if (!kind) {
        return Error{"driver de áudio desconhecido"};
    }
    AudioSetup setup;
    setup.driver = *kind;
    setup.device = toUtf8(device->getName());
    setup.sampleRate = device->getCurrentSampleRate();
    setup.bufferSize = device->getCurrentBufferSizeSamples();
    setup.inputLatencySamples = device->getInputLatencyInSamples();
    setup.outputLatencySamples = device->getOutputLatencyInSamples();
    setup.bufferSizes = toVector(device->getAvailableBufferSizes());
    for (const auto rate : device->getAvailableSampleRates()) {
        setup.sampleRates.push_back(rate);
    }
    setup.hasControlPanel = setup.driver == DriverKind::Asio && device->hasControlPanel();
    return setup;
}

Status TracktionAudioSetup::showControlPanel()
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    auto& audio = manager.deviceManager;
    auto* device = audio.getCurrentAudioDevice();
    if (device == nullptr || !device->hasControlPanel()) {
        return Error{"este driver não tem painel de configuração"};
    }
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }
    auto setup = audio.getAudioDeviceSetup();
    device->showControlPanel();
    // Reabre para ler o que mudou no painel: buffer e taxa 0 deixam o driver dizer os dele.
    setup.bufferSize = 0;
    setup.sampleRate = 0.0;
    audio.closeAudioDevice();
    const auto error = audio.setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty()) {
        return Error{toUtf8(error)};
    }
    manager.saveSettings();
    manager.dispatchPendingUpdates();
    return success();
}

// Sem projeto aberto não há gravação; com projeto, só recusa se estiver gravando.
Status TracktionAudioSetup::checkIdle()
{
    if (!context_.withEdit([](tracktion::Edit&) { return success(); }).ok()) {
        return success();
    }
    return context_.withEdit([](tracktion::Edit& edit) { return checkNotRecording(edit); });
}

Status TracktionAudioSetup::selectDriver(DriverKind kind)
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    auto& audio = manager.deviceManager;
    auto* type = typeOf(audio, kind);
    if (type == nullptr) {
        return Error{"driver indisponível nesta máquina"};
    }
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }
    audio.setCurrentAudioDeviceType(type->getTypeName(), true);
    manager.saveSettings();
    manager.dispatchPendingUpdates();
    if (audio.getCurrentAudioDevice() == nullptr) {
        return Error{"driver sem placa disponível"};
    }
    return success();
}

Status TracktionAudioSetup::setBufferSize(int samples)
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    auto& audio = manager.deviceManager;
    auto* device = audio.getCurrentAudioDevice();
    if (device == nullptr) {
        return Error{"nenhuma placa de áudio aberta"};
    }
    if (!supportsBuffer(toVector(device->getAvailableBufferSizes()), samples)) {
        return Error{"buffer não suportado pela placa (veja buffer)"};
    }
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }
    auto setup = audio.getAudioDeviceSetup();
    setup.bufferSize = samples;
    const auto error = audio.setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty()) {
        return Error{toUtf8(error)};
    }
    manager.saveSettings();
    manager.dispatchPendingUpdates();
    return success();
}

Status TracktionAudioSetup::setSampleRate(double hz)
{
    auto& manager = context_.engine().getDeviceManager();
    manager.dispatchPendingUpdates();
    auto& audio = manager.deviceManager;
    auto* device = audio.getCurrentAudioDevice();
    if (device == nullptr) {
        return Error{"nenhuma placa de áudio aberta"};
    }
    std::vector<double> rates;
    for (const auto rate : device->getAvailableSampleRates()) {
        rates.push_back(rate);
    }
    if (!supportsRate(rates, hz)) {
        return Error{"taxa não suportada pela placa (veja rate)"};
    }
    const auto idle = checkIdle();
    if (!idle.ok()) {
        return idle;
    }
    auto setup = audio.getAudioDeviceSetup();
    setup.sampleRate = hz;
    const auto error = audio.setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty()) {
        return Error{toUtf8(error)};
    }
    manager.saveSettings();
    manager.dispatchPendingUpdates();
    return success();
}
}  // namespace daw
