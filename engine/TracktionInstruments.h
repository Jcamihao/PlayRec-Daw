#pragma once

#include "core/ports/IInstruments.h"

namespace daw {
class EngineContext;

class TracktionInstruments : public IInstruments {
public:
    explicit TracktionInstruments(EngineContext& context) : context_(context) {}

    Result<Id> add(Id track, InstrumentKind kind) override;
    std::optional<Id> on(Id track) const override;
    Status remove(Id instrument) override;
    TrackInstrument current(Id track) const override;
    Status choose(Id track, const InstrumentChoice& choice) override;
    Status setEnabled(Id instrument, bool enabled) override;
    Result<InstrumentInfo> info(Id instrument) const override;
    Status setPadSample(Id instrument, int pad, const std::filesystem::path& file) override;
    Status setPad(Id instrument, int pad, const std::string& key, double value, bool continuing) override;
    std::vector<float> padWave(Id instrument, int pad, int points) const override;
    Status setSfz(Id instrument, const std::filesystem::path& file) override;
    Status cancelLoad(Id instrument) override;
    Status setValue(Id instrument, const std::string& key, double value, bool continuing) override;
    Status resetDefaults(Id instrument) override;
    void preview(Id instrument, int note, bool down) override;
    std::array<bool, 128> playing(Id instrument) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
