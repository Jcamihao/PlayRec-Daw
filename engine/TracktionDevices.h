#pragma once

#include "core/ports/IDevices.h"
#include "engine/EngineContext.h"

namespace daw {
// Quando a lista de dispositivos muda, religa as entradas às faixas armadas.
class TracktionDevices : public IDevices, private juce::ChangeListener {
public:
    explicit TracktionDevices(EngineContext& context);
    ~TracktionDevices() override;

    Result<std::vector<DeviceInfo>> list() const override;
    DeviceStatus status() const override;
    std::vector<InputChannel> inputChannels() const override;
    Status selectOutput(const std::string& name) override;
    Status selectInput(const std::string& name) override;
    Status enableMidiInput(const std::string& name) override;

private:
    Status selectAudioDevice(const std::string& name, bool input);
    Status reconnectArmedTracks();
    Status checkIdle();  // erro se há gravação em curso
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    EngineContext& context_;
};
}  // namespace daw
