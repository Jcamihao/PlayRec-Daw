#pragma once

#include "core/ports/IDevices.h"

namespace daw {
class EngineContext;

class TracktionDevices : public IDevices {
public:
    explicit TracktionDevices(EngineContext& context) : context_(context) {}

    Result<std::vector<DeviceInfo>> list() const override;
    Status selectOutput(const std::string& name) override;
    Status selectInput(const std::string& name) override;
    Status enableMidiInput(const std::string& name) override;

private:
    Status selectAudioDevice(const std::string& name, bool input);

    EngineContext& context_;
};
}  // namespace daw
