#include "engine/TracktionInstruments.h"

#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/InstrumentPlugin.h"
#include "engine/MonitorPlugin.h"
#include "engine/Tracks.h"

namespace daw {
namespace {
InstrumentPlugin* find(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        for (auto* plugin : track->pluginList) {
            if (plugin->itemID.getRawID() == id) {
                return dynamic_cast<InstrumentPlugin*>(plugin);
            }
        }
    }
    return nullptr;
}

InstrumentPlugin* instrumentOf(tracktion::Track& track)
{
    for (auto* plugin : track.pluginList) {
        if (auto* instrument = dynamic_cast<InstrumentPlugin*>(plugin)) {
            return instrument;
        }
    }
    return nullptr;
}

// Depois do monitor de entrada (índice 0), antes dos efeitos.
int insertionIndex(tracktion::Track& track)
{
    int index = 0;
    for (auto* plugin : track.pluginList) {
        if (plugin->getPluginType() != juce::String{MonitorPlugin::xmlTypeName}) {
            break;
        }
        ++index;
    }
    return index;
}

template <class Operation>
Status with(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Status {
        auto* plugin = find(edit, id);
        if (plugin == nullptr) {
            return Error{"instrumento não encontrado"};
        }
        return operation(edit, *plugin);
    });
}
}  // namespace

Result<Id> TracktionInstruments::add(Id trackId, InstrumentKind kind)
{
    return context_.withEdit([this, trackId, kind](tracktion::Edit& edit) -> Result<Id> {
        const auto track = findTrackOfKind(edit, trackId, TrackKind::midi);
        if (!track.ok()) {
            return track.error();
        }
        auto* target = track.value();
        if (instrumentOf(*target) != nullptr) {
            return Error{"a faixa já tem um instrumento"};
        }
        if (!target->pluginList.canInsertPlugin()) {
            return Error{"limite de plugins da faixa atingido"};
        }
        const auto created = edit.getPluginCache().createNewPlugin(InstrumentPlugin::xmlTypeName, {});
        auto* instrument = dynamic_cast<InstrumentPlugin*>(created.get());
        if (instrument == nullptr) {
            return Error{"não foi possível criar o instrumento"};
        }
        instrument->setKind(kind);
        context_.beginChange(edit);
        target->pluginList.insertPlugin(created, insertionIndex(*target), nullptr);
        if (target->pluginList.indexOf(created.get()) < 0) {
            return Error{"a faixa recusou o instrumento"};
        }
        return Id{created->itemID.getRawID()};
    });
}

std::optional<Id> TracktionInstruments::on(Id trackId) const
{
    const auto found = context_.withEdit([trackId](tracktion::Edit& edit) -> Result<Id> {
        auto* track = findAnyTrack(edit, trackId);
        auto* instrument = track != nullptr ? instrumentOf(*track) : nullptr;
        if (instrument == nullptr) {
            return Error{"sem instrumento"};
        }
        return Id{instrument->itemID.getRawID()};
    });
    return found.ok() ? std::optional<Id>{found.value()} : std::nullopt;
}

Status TracktionInstruments::remove(Id id)
{
    return with(context_, id, [this](tracktion::Edit& edit, InstrumentPlugin& plugin) {
        plugin.flushPluginStateToValueTree();  // o undo devolve o instrumento com os ajustes atuais
        context_.beginChange(edit);
        plugin.deleteFromParent();
        return success();
    });
}

Status TracktionInstruments::setEnabled(Id id, bool enabled)
{
    return with(context_, id, [this, enabled](tracktion::Edit& edit, InstrumentPlugin& plugin) {
        if (plugin.isEnabled() != enabled) {
            context_.beginChange(edit);
            plugin.setEnabled(enabled);
        }
        return success();
    });
}

Result<InstrumentInfo> TracktionInstruments::info(Id id) const
{
    return context_.withEdit([id](tracktion::Edit& edit) -> Result<InstrumentInfo> {
        auto* plugin = find(edit, id);
        if (plugin == nullptr) {
            return Error{"instrumento não encontrado"};
        }
        plugin->sync();  // o estado pode ter mudado por undo
        auto info = plugin->info();
        info.id = id;
        info.enabled = plugin->isEnabled();
        return info;
    });
}

Status TracktionInstruments::setPadSample(Id id, int pad, const std::filesystem::path& path)
{
    return with(context_, id, [this, pad, &path](tracktion::Edit& edit, InstrumentPlugin& plugin) -> Status {
        if (plugin.kind() != InstrumentKind::drumRack || !validPad(pad)) {
            return Error{"pad inexistente"};
        }
        if (path.empty()) {
            if (plugin.hasPad(pad)) {
                context_.beginChange(edit);
                plugin.setPadSample(pad, {});
            }
            return success();
        }
        const auto file = toJuceFile(path);
        if (const auto length = audioLength(edit.engine, file); !length.ok()) {
            return length.error();  // arquivo inválido: nada muda
        }
        context_.beginChange(edit);
        plugin.setPadSample(pad, file.getFullPathName());
        return success();
    });
}

Status TracktionInstruments::setPad(Id id, int pad, const std::string& key, double value, bool continuing)
{
    return with(context_, id, [&](tracktion::Edit& edit, InstrumentPlugin& plugin) -> Status {
        const auto* control = findControl(kPadControls, key);
        if (control == nullptr || !validPad(pad) || !plugin.hasPad(pad)) {
            return Error{"o pad não tem esse ajuste"};
        }
        if (!(value >= control->min && value <= control->max)) {
            return Error{"valor fora do intervalo"};
        }
        continuing ? context_.markChanged() : context_.beginChange(edit);
        plugin.setPadValue(pad, juce::String{control->key}, value);
        return success();
    });
}

std::vector<float> TracktionInstruments::padWave(Id id, int pad, int points) const
{
    const auto wave = context_.withEdit([id, pad, points](tracktion::Edit& edit) -> Result<std::vector<float>> {
        auto* plugin = find(edit, id);
        if (plugin == nullptr || !validPad(pad)) {
            return Error{"pad inexistente"};
        }
        return plugin->padWave(pad, points);
    });
    return wave.ok() ? wave.value() : std::vector<float>{};
}

Status TracktionInstruments::setSfz(Id id, const std::filesystem::path& path)
{
    return with(context_, id, [this, &path](tracktion::Edit& edit, InstrumentPlugin& plugin) -> Status {
        if (plugin.kind() != InstrumentKind::sfz) {
            return Error{"o instrumento não é o Sampler SFZ"};
        }
        context_.beginChange(edit);
        plugin.setSfzPath(path.empty() ? juce::String{} : toJuceFile(path).getFullPathName());
        return success();
    });
}

Status TracktionInstruments::cancelLoad(Id id)
{
    return with(context_, id, [this](tracktion::Edit&, InstrumentPlugin& plugin) {
        context_.markChanged();  // continua o passo de desfazer do carregar
        plugin.cancelLoad();
        return success();
    });
}

Status TracktionInstruments::setValue(Id id, const std::string& key, double value, bool continuing)
{
    return with(context_, id, [&](tracktion::Edit& edit, InstrumentPlugin& plugin) -> Status {
        const auto* control = findControl(kSfzControls, key);
        if (control == nullptr || plugin.kind() != InstrumentKind::sfz) {
            return Error{"o instrumento não tem esse ajuste"};
        }
        if (!(value >= control->min && value <= control->max)) {
            return Error{"valor fora do intervalo"};
        }
        continuing ? context_.markChanged() : context_.beginChange(edit);
        plugin.setValue(juce::String{control->key}, value);
        return success();
    });
}

Status TracktionInstruments::resetDefaults(Id id)
{
    return with(context_, id, [this](tracktion::Edit& edit, InstrumentPlugin& plugin) {
        context_.beginChange(edit);
        plugin.resetDefaults();
        return success();
    });
}

void TracktionInstruments::preview(Id id, int note, bool down)
{
    with(context_, id, [note, down](tracktion::Edit& edit, InstrumentPlugin& plugin) {
        if (down) {
            edit.getTransport().ensureContextAllocated();  // toca com o transporte parado
        }
        plugin.preview(note, down);
        return success();
    });
}

std::array<bool, 128> TracktionInstruments::playing(Id id) const
{
    const auto notes = context_.withEdit([id](tracktion::Edit& edit) -> Result<std::array<bool, 128>> {
        auto* plugin = find(edit, id);
        if (plugin == nullptr) {
            return Error{"instrumento não encontrado"};
        }
        return plugin->playing();
    });
    return notes.ok() ? notes.value() : std::array<bool, 128>{};
}
}  // namespace daw
