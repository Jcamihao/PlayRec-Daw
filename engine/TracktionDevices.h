#pragma once

#include "core/ports/IDevices.h"
#include "engine/EngineContext.h"

#include <memory>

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
    void setMidiListener(std::function<void(const MidiEvent&)> listener) override;
    Status disableMidiInput(const std::string& name) override;
    void setRecordBits(int bits) override;

private:
    Status selectAudioDevice(const std::string& name, bool input);
    Status reconnectArmedTracks();
    Status checkIdle();  // erro se há gravação em curso
    void changeListenerCallback(juce::ChangeBroadcaster*) override;

    class MidiTap;
    void attachMidiTap();
    void applyRecordBits();

    EngineContext& context_;
    std::unique_ptr<MidiTap> tap_;
    int recordBits_ = 0;  // 0: o que o motor já usa
};
}  // namespace daw
