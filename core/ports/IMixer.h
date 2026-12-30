#pragma once

#include "core/GainDb.h"
#include "core/Id.h"
#include "core/Pan.h"
#include "core/Result.h"
#include "core/Status.h"

namespace daw {
class IMixer {
public:
    virtual ~IMixer() = default;
    // continuing = mesmo gesto da chamada anterior (arrasto): não abre outro passo de desfazer.
    virtual Status setGain(Id track, GainDb gain, bool continuing = false) = 0;
    virtual Status setPan(Id track, Pan pan, bool continuing = false) = 0;
    virtual Status setMute(Id track, bool muted) = 0;
    virtual Status setSolo(Id track, bool soloed) = 0;
    virtual Status setMasterGain(GainDb gain, bool continuing = false) = 0;
    virtual Result<GainDb> masterGain() const = 0;  // erro sem projeto
};
}  // namespace daw
