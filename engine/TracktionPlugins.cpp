#include "engine/TracktionPlugins.h"

#include "core/PluginFolders.h"
#include "engine/ScanDeadline.h"
#include "engine/Tracks.h"
#include "engine/TracktionMonitor.h"

#include <chrono>
#include <iostream>

namespace daw {
namespace {
const juce::String vst3{"VST3"};
constexpr std::chrono::seconds scanLimitPerFile{300};

juce::AudioPluginFormat* findVst3Format(tracktion::PluginManager& manager)
{
    for (auto* format : manager.pluginFormatManager.getFormats()) {
        if (format->getName() == vst3) {
            return format;
        }
    }
    return nullptr;
}

// Arquivo que trava é abandonado após o prazo e entra na lista negra do JUCE.
void scanFiles(tracktion::Engine& engine, juce::AudioPluginFormat& format, const std::vector<std::filesystem::path>& extra)
{
    auto& manager = engine.getPluginManager();
    const auto crashed = engine.getPropertyStorage().getAppPrefsFolder().getChildFile("plugin-scan-crashed.txt");
    juce::PluginDirectoryScanner::applyBlacklistingsFromDeadMansPedal(manager.knownPluginList, crashed);
    auto folders = format.getDefaultLocationsToSearch();
    folders.addIfNotAlreadyThere(juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory).getChildFile("VSTPlugins"));
    for (const auto& folder : extra) {
        folders.addIfNotAlreadyThere(toJuceFile(folder));
    }
    folders.removeRedundantPaths();
    juce::PluginDirectoryScanner scanner(manager.knownPluginList, format, folders, true, crashed);
    juce::String name;
    bool more = true;
    while (more) {
        ScanDeadline deadline(scanLimitPerFile, [&manager] { manager.abortCurrentPluginScan(); });
        more = scanner.scanNextFile(true, name);
        if (deadline.finish()) {
            manager.knownPluginList.scanFinished();  // descarta o filho travado e rearma o scan
        }
    }
    manager.knownPluginList.scanFinished();
}

// A porta não devolve falhas: o aviso dos arquivos recém-bloqueados sai no log.
void logNewBlacklisted(const juce::StringArray& before, const juce::StringArray& after)
{
    for (const auto& file : after) {
        if (!before.contains(file)) {
            std::cerr << "plugin na lista negra: " << toUtf8(file) << std::endl;
        }
    }
}

struct ExternalPluginRef {
    tracktion::Track* track;
    tracktion::ExternalPlugin* plugin;
};

// Só plugins externos: volume e medidor da faixa não são expostos.
ExternalPluginRef findExternalPlugin(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        if (!track->isAudioTrack() && !track->isFolderTrack()) {
            continue;  // fixas (tempo, master...) não expõem plugins
        }
        for (auto* plugin : track->pluginList) {
            auto* external = dynamic_cast<tracktion::ExternalPlugin*>(plugin);
            if (external != nullptr && external->itemID.getRawID() == id) {
                return {track, external};
            }
        }
    }
    return {nullptr, nullptr};
}

template <class Operation>
Status withPlugin(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Status {
        auto* plugin = findExternalPlugin(edit, id).plugin;
        if (plugin == nullptr) {
            return Error{"plugin não encontrado"};
        }
        return operation(edit, *plugin);
    });
}

// Instrumento abre a cadeia; efeito entra antes do volume da faixa.
int insertionIndex(tracktion::Track& track, bool instrument)
{
    auto* volume = volumePluginOf(track);
    if (instrument) {
        // O monitor fica na frente: o instrumento entra logo depois dele.
        auto* monitor = monitorPluginOf(track);
        return monitor != nullptr ? track.pluginList.indexOf(monitor) + 1 : 0;
    }
    return volume != nullptr ? track.pluginList.indexOf(volume) : -1;
}
}  // namespace

Result<std::vector<PluginDesc>> TracktionPlugins::scan(const std::vector<std::filesystem::path>& extra)
{
    auto& manager = context_.engine().getPluginManager();
    auto* format = findVst3Format(manager);
    if (format == nullptr) {
        return Error{"suporte a VST3 não compilado"};
    }
    const auto blacklistedBefore = manager.knownPluginList.getBlacklistedFiles();
    scanFiles(context_.engine(), *format, extra);
    logNewBlacklisted(blacklistedBefore, manager.knownPluginList.getBlacklistedFiles());

    return known();
}

std::vector<PluginDesc> TracktionPlugins::known() const
{
    std::vector<PluginDesc> plugins;
    for (const auto& description : context_.engine().getPluginManager().knownPluginList.getTypes()) {
        if (description.pluginFormatName == vst3) {
            plugins.push_back({toUtf8(description.createIdentifierString()), toUtf8(description.name),
                               description.isInstrument, toUtf8(description.manufacturerName),
                               toUtf8(description.category), toUtf8(description.fileOrIdentifier)});
        }
    }
    return uniquePlugins(std::move(plugins));
}

Result<Id> TracktionPlugins::load(Id trackId, const std::string& identifier)
{
    return context_.withEdit([this, trackId, &identifier](tracktion::Edit& edit) -> Result<Id> {
        auto* track = findAnyTrack(edit, trackId);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        const auto description = context_.engine().getPluginManager().knownPluginList.getTypeForIdentifierString(
            toJuceString(identifier));
        if (description == nullptr) {
            return Error{"plugin desconhecido; rode plugin scan"};
        }
        if (!track->pluginList.canInsertPlugin()) {
            return Error{"limite de plugins da faixa atingido"};
        }
        const auto created = edit.getPluginCache().createNewPlugin(tracktion::ExternalPlugin::xmlTypeName,
                                                                   *description);
        auto* external = dynamic_cast<tracktion::ExternalPlugin*>(created.get());
        if (external == nullptr) {
            return Error{"não foi possível criar o plugin"};
        }
        const auto loadError = external->getLoadError();
        if (loadError.isNotEmpty()) {
            return Error{"o plugin não carregou: " + toUtf8(loadError)};
        }
        context_.beginChange(edit);
        track->pluginList.insertPlugin(created, insertionIndex(*track, description->isInstrument), nullptr);
        if (track->pluginList.indexOf(external) < 0) {
            return Error{"a faixa recusou o plugin"};
        }
        return Id{external->itemID.getRawID()};
    });
}

Status TracktionPlugins::remove(Id id)
{
    return withPlugin(context_, id, [this](tracktion::Edit& edit, tracktion::ExternalPlugin& plugin) {
        // Antes da transação: o undo da remoção devolve o plugin com os ajustes atuais.
        plugin.flushPluginStateToValueTree();
        context_.beginChange(edit);
        plugin.deleteFromParent();
        return success();
    });
}

Status TracktionPlugins::showWindow(Id id)
{
    return withPlugin(context_, id, [](tracktion::Edit&, tracktion::ExternalPlugin& plugin) -> Status {
        if (plugin.getAudioPluginInstance() == nullptr) {
            return Error{"plugin ausente ou não carregado"};
        }
        plugin.showWindowExplicitly();
        if (!plugin.windowState->isWindowShowing()) {
            return Error{"o plugin não tem janela própria"};
        }
        return success();
    });
}

Result<std::vector<PluginInfo>> TracktionPlugins::list(Id trackId) const
{
    return context_.withEdit([trackId](tracktion::Edit& edit) -> Result<std::vector<PluginInfo>> {
        auto* track = findAnyTrack(edit, trackId);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        std::vector<PluginInfo> plugins;
        for (auto* plugin : track->pluginList) {
            if (auto* external = dynamic_cast<tracktion::ExternalPlugin*>(plugin)) {
                const auto* missing = external->getAudioPluginInstance() == nullptr ? " (ausente)" : "";
                plugins.push_back({external->itemID.getRawID(), toUtf8(external->getName()) + missing});
            }
        }
        return plugins;
    });
}
}  // namespace daw
