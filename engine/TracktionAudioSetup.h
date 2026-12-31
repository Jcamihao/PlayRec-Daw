#pragma once

#include "core/ports/IAudioSetup.h"
#include "engine/EngineContext.h"

namespace daw {
// Driver, buffer e taxa do dispositivo de áudio. Cada troca salva a preferência (saveSettings).
class TracktionAudioSetup : public IAudioSetup {
public:
    explicit TracktionAudioSetup(EngineContext& context);

    Result<std::vector<DriverKind>> drivers() const override;
    Result<AudioSetup> current() const override;
    Status selectDriver(DriverKind kind) override;
    Status setBufferSize(int samples) override;
    Status setSampleRate(double hz) override;
    Status showControlPanel() override;

private:
    Status checkIdle();  // erro se há gravação em curso

    EngineContext& context_;
};
}  // namespace daw
