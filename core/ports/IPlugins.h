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
struct ScanProgress {
    bool running = false;
    int done = 0, total = 0;  // arquivos
    std::string current;      // nome do arquivo em exame
};

class IPlugins {
public:
    virtual ~IPlugins() = default;
    // extra: pastas do usuário, além dos locais padrão de VST3
    virtual Result<std::vector<PluginDesc>> scan(const std::vector<std::filesystem::path>& extra = {}) = 0;
    virtual std::vector<PluginDesc> known() const = 0;  // o que o último scan achou, sem varrer de novo
    // Scan em segundo plano; cancelar guarda o que já achou. Erro se já há um em curso.
    virtual Status startScan(const std::vector<std::filesystem::path>& extra) = 0;
    virtual ScanProgress scanProgress() const = 0;
    virtual void cancelScan() = 0;
    // Arquivos que travaram ou caíram no scan (lista negra) e a volta para uma nova tentativa.
    virtual std::vector<std::filesystem::path> blocked() const = 0;
    virtual void unblock(const std::filesystem::path& file) = 0;
    // Janelas de plugin: fecha as das outras faixas (as que ele fechar voltam quando a faixa voltar),
    // ou todas menos a deste plugin.
    virtual void showOnlyTrackWindows(Id track) = 0;
    virtual void closeOtherWindows(Id plugin) = 0;
    virtual Result<Id> load(Id track, const std::string& identifier) = 0;
    virtual Status remove(Id plugin) = 0;
    virtual Status showWindow(Id plugin) = 0;
    virtual Result<std::vector<PluginInfo>> list(Id track) const = 0;
};
}  // namespace daw
