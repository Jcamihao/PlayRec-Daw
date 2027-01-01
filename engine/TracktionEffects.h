#pragma once

#include "core/ports/IEffects.h"

namespace daw {
class EngineContext;

// Efeitos internos do Tracktion (EQ, compressor, reverb, delay) na cadeia de faixas e grupos.
class TracktionEffects : public IEffects {
public:
    explicit TracktionEffects(EngineContext& context) : context_(context) {}

    Result<Id> add(Id track, EffectKind kind) override;
    Status remove(Id effect) override;
    Status move(Id effect, int index) override;
    Status setEnabled(Id effect, bool enabled) override;
    Status setIr(Id effect, const std::string& path) override;
    Result<IrInfo> ir(Id effect) const override;
    Status loadModel(Id effect, const std::string& path) override;
    Result<ModelLoad> modelLoad(Id effect) const override;
    Status cancelModelLoad(Id effect) override;
    Result<std::vector<EffectInfo>> list(Id track) const override;
    Result<std::vector<EffectParamInfo>> params(Id effect) const override;
    Status setParam(Id effect, const std::string& key, double value, bool continuing = false) override;
    Result<EffectMeter> meter(Id effect) const override;
    Result<std::vector<double>> response(Id effect, double sampleRate, const std::vector<double>& freqs) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
