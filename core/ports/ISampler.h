#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/Sampler.h"
#include "core/Status.h"

#include <filesystem>
#include <vector>

namespace daw {
class ISampler {
public:
    virtual ~ISampler() = default;
    // Sampler como instrumento da faixa MIDI (depois do monitor, antes dos efeitos).
    virtual Result<Id> add(Id track) = 0;
    // Zona nova: arquivo de áudio tocado entre low e high, com root como altura original.
    virtual Status addZone(Id sampler, const std::filesystem::path& file, int low, int root, int high) = 0;
    virtual Status removeZone(Id sampler, int zone) = 0;
    virtual Result<std::vector<SamplerZone>> zones(Id sampler) const = 0;
};
}  // namespace daw
