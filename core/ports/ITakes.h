#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include "core/TakeInfo.h"
#include <optional>
#include <string>
#include <vector>

namespace daw {
class ITakes {
public:
    virtual ~ITakes() = default;
    virtual Result<std::vector<TakeInfo>> list(Id track) const = 0;
    // nullopt = o take inteiro; o trecho substitui o que houver no mesmo intervalo do comp.
    virtual Status use(Id take, std::optional<Span> span) = 0;
    virtual Status rename(Id take, const std::string& name) = 0;
    virtual Status remove(Id take) = 0;  // recusa se algum clipe do comp usa o take
};
}  // namespace daw
