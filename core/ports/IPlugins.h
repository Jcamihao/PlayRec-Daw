#pragma once

#include "core/Id.h"
#include "core/PluginDesc.h"
#include "core/PluginInfo.h"
#include "core/Result.h"
#include "core/Status.h"
#include <filesystem>
#include <string>
#include <vector>

namespace daw {
class IPlugins {
public:
    virtual ~IPlugins() = default;
    // extra: pastas do usuário, além dos locais padrão de VST3
    virtual Result<std::vector<PluginDesc>> scan(const std::vector<std::filesystem::path>& extra = {}) = 0;
    virtual std::vector<PluginDesc> known() const = 0;  // o que o último scan achou, sem varrer de novo
    virtual Result<Id> load(Id track, const std::string& identifier) = 0;
    virtual Status remove(Id plugin) = 0;
    virtual Status showWindow(Id plugin) = 0;
    virtual Result<std::vector<PluginInfo>> list(Id track) const = 0;
};
}  // namespace daw
