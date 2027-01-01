#pragma once

#include "core/ports/ISampler.h"

namespace daw {
class EngineContext;

class TracktionSamplers : public ISampler {
public:
    explicit TracktionSamplers(EngineContext& context) : context_(context) {}

    Result<Id> add(Id track) override;
    Status addZone(Id sampler, const std::filesystem::path& file, int low, int root, int high) override;
    Status removeZone(Id sampler, int zone) override;
    Result<std::vector<SamplerZone>> zones(Id sampler) const override;

private:
    EngineContext& context_;
};
}  // namespace daw
