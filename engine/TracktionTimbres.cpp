#include "engine/TracktionTimbres.h"

#include "engine/EffectPlugins.h"
#include "engine/EngineContext.h"
#include "engine/InstrumentPlugin.h"
#include "engine/ProjectFiles.h"
#include "engine/Tracks.h"

#include <algorithm>
#include <optional>

namespace daw {
namespace {
// Formato: <TIMBRE version="1" name="" group="" favorite="0"> com um <PLUGIN> por item da cadeia, na ordem.
// Cada PLUGIN é o estado do Tracktion (ajustes, ligado, arquivos, estado do VST3) mais dawName e dawInstrument.
const juce::Identifier timbreTag{"TIMBRE"};
const juce::Identifier versionProperty{"version"};
const juce::Identifier nameProperty{"name"};
const juce::Identifier groupProperty{"group"};
const juce::Identifier favoriteProperty{"favorite"};
const juce::Identifier savedNameProperty{"dawName"};
const juce::Identifier savedInstrumentProperty{"dawInstrument"};
const juce::Identifier trackTimbreProperty{"dawTimbre"};  // no estado da faixa, salvo no projeto
constexpr int formatVersion = 1;
constexpr juce::int64 maxFileBytes = 32 * 1024 * 1024;
constexpr int maxPlugins = 64;
const char* const extension = ".timbre";

juce::File folder()
{
    const auto custom = juce::SystemStats::getEnvironmentVariable("DAW_TIMBRES_DIR", {});
    if (custom.isNotEmpty()) {
        return juce::File(custom);
    }
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("PlayRec DAW/Timbres");
}

// Plugins que formam a cadeia: efeitos internos, instrumentos (Drum rack, Sampler SFZ e sampler) e VST3
// (monitor, volume e medidor ficam de fora).
bool isChainPlugin(const tracktion::Plugin& plugin)
{
    return isAutomatableEffect(plugin) || dynamic_cast<const tracktion::SamplerPlugin*>(&plugin) != nullptr
           || dynamic_cast<const InstrumentPlugin*>(&plugin) != nullptr;
}

bool isInstrument(tracktion::Plugin& plugin)
{
    if (dynamic_cast<tracktion::SamplerPlugin*>(&plugin) != nullptr
        || dynamic_cast<InstrumentPlugin*>(&plugin) != nullptr) {
        return true;
    }
    auto* external = dynamic_cast<tracktion::ExternalPlugin*>(&plugin);
    // VST3 ausente não diz o que é: vale a marca gravada quando ele entrou por um timbre.
    return external != nullptr
           && (external->isSynth() || static_cast<bool>(plugin.state[savedInstrumentProperty]));
}

std::vector<tracktion::Plugin*> chainOf(tracktion::Track& track)
{
    std::vector<tracktion::Plugin*> chain;
    for (auto* plugin : track.pluginList) {
        if (isChainPlugin(*plugin)) {
            chain.push_back(plugin);
        }
    }
    return chain;
}

// Estado atual do plugin, sem flush: flush escreve com undo e uma leitura apagaria o refazer.
juce::ValueTree liveState(tracktion::Plugin& plugin)
{
    auto state = plugin.state.createCopy();
    if (auto* external = dynamic_cast<tracktion::ExternalPlugin*>(&plugin)) {
        if (auto* instance = external->getAudioPluginInstance()) {
            juce::MemoryBlock chunk;
            instance->getStateInformation(chunk);
            if (chunk.getSize() > 0) {
                state.setProperty(tracktion::IDs::state, chunk.toBase64Encoding(), nullptr);
            }
        }
    }
    state.setProperty(savedNameProperty, plugin.getName(), nullptr);
    state.setProperty(savedInstrumentProperty, isInstrument(plugin), nullptr);
    return state;
}

juce::String typeName(const juce::ValueTree& plugin)
{
    return plugin[tracktion::IDs::type].toString();
}

std::string kindName(const juce::ValueTree& plugin)
{
    const auto type = typeName(plugin);
    if (type == InstrumentPlugin::xmlTypeName) {
        return static_cast<int>(plugin.getProperty("inst_kind", 0)) == 1 ? "sfz" : "drum";
    }
    if (type == tracktion::ExternalPlugin::xmlTypeName) {
        return "vst";
    }
    if (type == tracktion::SamplerPlugin::xmlTypeName) {
        return "sampler";
    }
    for (int i = 0; i <= static_cast<int>(EffectKind::gate); ++i) {
        const auto kind = static_cast<EffectKind>(i);
        if (type == typeOf(kind)) {
            return effectKindName(kind);
        }
    }
    return {};
}

std::string missingFileOf(const juce::ValueTree& plugin)
{
    juce::StringArray paths{plugin["ir_path"].toString(), plugin["nam_path"].toString(), plugin["inst_sfz"].toString()};
    if (typeName(plugin) == InstrumentPlugin::xmlTypeName) {
        for (const auto& pad : plugin) {
            paths.add(pad["file"].toString());
        }
    }
    if (typeName(plugin) == tracktion::SamplerPlugin::xmlTypeName) {
        for (const auto& sound : plugin) {
            paths.add(sound["source"].toString());
        }
    }
    for (const auto& path : paths) {
        if (juce::File::isAbsolutePath(path) && !juce::File(path).existsAsFile()) {
            return toUtf8(path);
        }
    }
    return {};
}

TimbrePlugin describe(const juce::ValueTree& state)
{
    TimbrePlugin plugin;
    plugin.name = toUtf8(state[savedNameProperty].toString());
    plugin.kind = kindName(state);
    plugin.enabled = state.getProperty(tracktion::IDs::enabled, true);
    plugin.instrument = state[savedInstrumentProperty];
    const auto file = state[tracktion::IDs::filename].toString();
    plugin.missing = plugin.kind == "vst" && juce::File::isAbsolutePath(file) && !juce::File(file).exists();
    plugin.missingFile = missingFileOf(state);
    return plugin;
}

TimbrePlugin describe(tracktion::Plugin& live)
{
    auto plugin = describe(liveState(live));
    if (auto* external = dynamic_cast<tracktion::ExternalPlugin*>(&live)) {
        plugin.missing = external->getAudioPluginInstance() == nullptr;
    }
    return plugin;
}

// Texto canônico do que o timbre guarda: dois estados com o mesmo texto soam igual.
// Fora: ids, posição de janela, automação e nomes. Número e texto do mesmo valor contam igual.
void fingerprint(const juce::ValueTree& tree, juce::String& out)
{
    static const juce::StringArray ignored{"id",           "windowX",       "windowY",      "windowLocked",
                                           "programNum",   "manufacturer",  "name",         "dawName",
                                           "dawInstrument", "quickParamName", "expanded"};
    juce::StringArray properties;
    for (int i = 0; i < tree.getNumProperties(); ++i) {
        const auto key = tree.getPropertyName(i);
        auto value = tree[key].toString();
        if (ignored.contains(key.toString()) || (key == tracktion::IDs::enabled && static_cast<bool>(tree[key]))) {
            continue;
        }
        // Arquivo conta pelo nome e tamanho: o mesmo arquivo na biblioteca e no projeto soa igual.
        if (juce::File::isAbsolutePath(value) && juce::File(value).existsAsFile()) {
            const juce::File file(value);
            value = file.getFileName() + ":" + juce::String(file.getSize());
        }
        if (value.isNotEmpty() && value.containsOnly("0123456789.-+eE") && value.containsAnyOf("0123456789")) {
            value = juce::String::formatted("%.6g", value.getDoubleValue());
        }
        properties.add(key.toString() + "=" + value);
    }
    properties.sort(false);
    out << '<' << tree.getType().toString() << ' ' << properties.joinIntoString(";");
    for (const auto& child : tree) {
        const auto type = child.getType().toString();
        if (type != "AUTOMATIONCURVE" && type != "MODIFIERASSIGNMENTS" && type != "MACROPARAMETERS") {
            fingerprint(child, out);
        }
    }
    out << '>';
}

struct Stored {
    TimbreInfo info;
    juce::ValueTree tree;
};

juce::File fileOf(const std::string& id)
{
    return folder().getChildFile(toJuceString(id) + extension);
}

// Lê e valida um arquivo; qualquer coisa fora do formato o descarta inteiro.
std::optional<Stored> readTimbre(const juce::File& file)
{
    const auto id = toUtf8(file.getFileNameWithoutExtension());
    if (!validTimbreId(id) || !file.existsAsFile() || file.getSize() > maxFileBytes) {
        return std::nullopt;
    }
    const auto text = file.loadFileAsString();
    if (text.contains("<!DOCTYPE") || text.contains("<!ENTITY")) {
        return std::nullopt;
    }
    const auto xml = juce::parseXML(text);
    if (xml == nullptr) {
        return std::nullopt;
    }
    Stored stored{{}, juce::ValueTree::fromXml(*xml)};
    const auto& tree = stored.tree;
    const auto name = cleanTimbreName(toUtf8(tree[nameProperty].toString()));
    const auto group = toUtf8(tree[groupProperty].toString());
    if (!tree.hasType(timbreTag) || static_cast<int>(tree[versionProperty]) != formatVersion || !name
        || !validTimbreGroup(group) || tree.getNumChildren() < 1 || tree.getNumChildren() > maxPlugins) {
        return std::nullopt;
    }
    stored.info.id = id;
    stored.info.name = *name;
    stored.info.group = group;
    stored.info.favorite = tree[favoriteProperty];
    for (const auto& child : tree) {
        if (!child.hasType(tracktion::IDs::PLUGIN) || !child.hasProperty(tracktion::IDs::id)
            || kindName(child).empty()) {
            return std::nullopt;
        }
        stored.info.plugins.push_back(describe(child));
        stored.info.instrument = stored.info.instrument || stored.info.plugins.back().instrument;
    }
    return stored;
}

std::optional<Stored> loadTimbre(const std::string& id)
{
    return validTimbreId(id) ? readTimbre(fileOf(id)) : std::nullopt;
}

std::vector<Stored> loadAll()
{
    std::vector<Stored> all;
    for (const auto& file : folder().findChildFiles(juce::File::findFiles, false, juce::String("*") + extension)) {
        if (auto stored = readTimbre(file)) {
            all.push_back(std::move(*stored));
        }
    }
    std::sort(all.begin(), all.end(), [](const Stored& a, const Stored& b) {
        return std::pair{foldName(a.info.name), a.info.id} < std::pair{foldName(b.info.name), b.info.id};
    });
    return all;
}

// Id do timbre com o mesmo nome (sem diferença de maiúscula e acento), fora except.
std::string idNamed(const std::string& name, const std::string& except = {})
{
    for (const auto& stored : loadAll()) {
        if (stored.info.id != except && foldName(stored.info.name) == foldName(name)) {
            return stored.info.id;
        }
    }
    return {};
}

Status writeTimbre(const std::string& id, const juce::ValueTree& tree)
{
    const auto file = fileOf(id);
    const auto xml = tree.createXml();
    // replaceWithText grava num temporário e troca: arquivo pela metade não sobra.
    if (xml == nullptr || !file.getParentDirectory().createDirectory().wasOk() || !file.replaceWithText(xml->toString())) {
        return Error{"não foi possível gravar o timbre em " + toUtf8(file.getFullPathName())};
    }
    return success();
}

juce::ValueTree treeOf(const std::string& name, const std::string& group, bool favorite,
                       const std::vector<tracktion::Plugin*>& chain)
{
    juce::ValueTree tree{timbreTag};
    tree.setProperty(versionProperty, formatVersion, nullptr);
    tree.setProperty(nameProperty, toJuceString(name), nullptr);
    tree.setProperty(groupProperty, toJuceString(group), nullptr);
    tree.setProperty(favoriteProperty, favorite, nullptr);
    for (auto* plugin : chain) {
        tree.appendChild(liveState(*plugin), nullptr);
    }
    return tree;
}

// O que está na pasta do projeto vai junto para a biblioteca (Timbres/arquivos/<id>): senão, mover ou apagar
// o projeto quebraria o timbre. Essas cópias não são apagadas: uma faixa pode estar usando.
Status keepFiles(tracktion::Edit& edit, const std::string& id, juce::ValueTree tree)
{
    if (!isStructured(edit.state) || !edit.editFileRetriever) {
        return success();
    }
    const auto project = edit.editFileRetriever().getParentDirectory();
    Collected copied;
    const auto status = collectFiles(tree, folder().getChildFile("arquivos").getChildFile(toJuceString(id)), {}, {},
                                     copied, project);
    if (!status.ok()) {
        copied.rollback();
        return status;
    }
    applyMoved(tree, copied);
    return success();
}

// Cadeia igual à salva? Num timbre sem instrumento, o instrumento da faixa não conta.
bool sameAs(const Stored& stored, const std::vector<tracktion::Plugin*>& chain)
{
    juce::String saved, live;
    for (const auto& child : stored.tree) {
        fingerprint(child, saved);
    }
    for (auto* plugin : chain) {
        if (stored.info.instrument || !isInstrument(*plugin)) {
            fingerprint(liveState(*plugin), live);
        }
    }
    return saved == live;
}

std::string linkedId(const tracktion::Track& track)
{
    return toUtf8(track.state[trackTimbreProperty].toString());
}

TrackTimbre describeTrack(tracktion::Track& track)
{
    TrackTimbre result;
    const auto chain = chainOf(track);
    for (auto* plugin : chain) {
        result.chain.push_back(describe(*plugin));
    }
    if (const auto stored = loadTimbre(linkedId(track))) {
        result.id = stored->info.id;
        result.name = stored->info.name;
        result.modified = !sameAs(*stored, chain);
    }
    return result;
}

template <class T, class Operation>
Result<T> readTrack(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Result<T> {
        auto* track = findAnyTrack(edit, id);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        return operation(edit, *track);
    });
}
}  // namespace

std::vector<TimbreInfo> TracktionTimbres::list() const
{
    std::vector<TimbreInfo> infos;
    for (auto& stored : loadAll()) {
        infos.push_back(std::move(stored.info));
    }
    return infos;
}

Result<TrackTimbre> TracktionTimbres::onTrack(Id id) const
{
    return readTrack<TrackTimbre>(context_, id, [](tracktion::Edit&, tracktion::Track& track) -> Result<TrackTimbre> {
        return describeTrack(track);
    });
}

Result<TimbrePreview> TracktionTimbres::preview(const std::string& timbre, Id id) const
{
    return readTrack<TimbrePreview>(context_, id,
                                    [&timbre](tracktion::Edit& edit, tracktion::Track& track) -> Result<TimbrePreview> {
        const auto stored = loadTimbre(timbre);
        if (!stored) {
            return Error{"timbre não encontrado"};
        }
        auto plan = planTimbre(kindOf(track) == TrackKind::midi, describeTrack(track), stored->info);
        if (const auto idle = checkNotRecording(edit); !idle.ok()) {
            plan.blocked = idle.error().message;
            plan.confirm = false;
        }
        return plan;
    });
}

Status TracktionTimbres::apply(const std::string& timbre, Id id)
{
    return withAnyTrack(context_, id, [this, &timbre](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (const auto idle = checkNotRecording(edit); !idle.ok()) {
            return idle;
        }
        const auto stored = loadTimbre(timbre);
        if (!stored) {
            return Error{"timbre não encontrado"};
        }
        const auto plan = planTimbre(kindOf(track) == TrackKind::midi, describeTrack(track), stored->info);
        if (!plan.blocked.empty()) {
            return Error{plan.blocked};
        }
        std::vector<tracktion::Plugin*> leaving;
        for (auto* plugin : chainOf(track)) {
            if (stored->info.instrument || !isInstrument(*plugin)) {
                plugin->flushPluginStateToValueTree();  // antes da transação: o undo devolve com os ajustes atuais
                leaving.push_back(plugin);
            }
        }
        context_.beginChange(edit);
        for (auto* plugin : leaving) {
            plugin->deleteFromParent();
        }
        for (const auto& child : stored->tree) {
            auto state = child.createCopy();
            state.removeProperty(savedNameProperty, nullptr);
            tracktion::EditItemID::remapIDs(state, nullptr, edit, nullptr);
            auto* volume = volumePluginOf(track);
            const auto created = track.pluginList.canInsertPlugin()
                ? track.pluginList.insertPlugin(state, volume != nullptr ? track.pluginList.indexOf(volume) : -1)
                : tracktion::Plugin::Ptr{};
            if (created == nullptr) {
                edit.getUndoManager().undoCurrentTransactionOnly();  // nada de cadeia pela metade
                return Error{"a faixa recusou um plugin do timbre"};
            }
            // Mesmo motivo do fx add: sem a propriedade no estado, o undo de um ajuste perde o redo.
            for (auto* param : created->getAutomatableParameters()) {
                param->setParameter(param->getCurrentValue(), juce::sendNotification);
            }
        }
        track.state.setProperty(trackTimbreProperty, toJuceString(timbre), &edit.getUndoManager());
        syncCabinets(edit);
        return success();
    });
}

Result<std::string> TracktionTimbres::save(Id id, const std::string& name, const std::string& group, bool favorite,
                                           bool replace)
{
    return readTrack<std::string>(context_, id,
                                  [&](tracktion::Edit& edit, tracktion::Track& track) -> Result<std::string> {
        if (const auto idle = checkNotRecording(edit); !idle.ok()) {
            return idle.error();
        }
        const auto clean = cleanTimbreName(name);
        if (!clean) {
            return Error{"nome de timbre inválido (1 a 60 caracteres)"};
        }
        if (!validTimbreGroup(group)) {
            return Error{"grupo inválido (Violão, Guitarra, Piano ou Outros)"};
        }
        const auto chain = chainOf(track);
        if (chain.empty()) {
            return Error{"a faixa não tem plugins"};
        }
        if (chain.size() > static_cast<std::size_t>(maxPlugins)) {
            return Error{"a cadeia tem plugins demais para um timbre"};
        }
        auto timbre = idNamed(*clean);
        if (!timbre.empty() && !replace) {
            return Error{"já existe um timbre com este nome"};
        }
        if (timbre.empty()) {
            timbre = toUtf8(juce::Uuid().toString());
        }
        const auto tree = treeOf(*clean, group, favorite, chain);
        if (const auto kept = keepFiles(edit, timbre, tree); !kept.ok()) {
            return kept.error();
        }
        if (const auto written = writeTimbre(timbre, tree); !written.ok()) {
            return written.error();
        }
        context_.beginChange(edit);
        track.state.setProperty(trackTimbreProperty, toJuceString(timbre), &edit.getUndoManager());
        return timbre;
    });
}

Status TracktionTimbres::update(Id id)
{
    const auto status = withAnyTrack(context_, id, [](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (const auto idle = checkNotRecording(edit); !idle.ok()) {
            return idle;
        }
        const auto stored = loadTimbre(linkedId(track));
        if (!stored) {
            return Error{"a faixa não tem timbre"};
        }
        const auto chain = chainOf(track);
        if (chain.empty() || chain.size() > static_cast<std::size_t>(maxPlugins)) {
            return Error{"a faixa não tem plugins"};
        }
        const auto tree = treeOf(stored->info.name, stored->info.group, stored->info.favorite, chain);
        if (const auto kept = keepFiles(edit, stored->info.id, tree); !kept.ok()) {
            return kept;
        }
        return writeTimbre(stored->info.id, tree);
    });
    if (status.ok()) {
        context_.notifyListeners();
    }
    return status;
}

Status TracktionTimbres::revert(Id id)
{
    const auto current = onTrack(id);
    if (!current.ok()) {
        return current.error();
    }
    if (current.value().id.empty()) {
        return Error{"a faixa não tem timbre"};
    }
    return apply(current.value().id, id);
}

Status TracktionTimbres::detach(Id id)
{
    return withAnyTrack(context_, id, [this](tracktion::Edit& edit, tracktion::Track& track) -> Status {
        if (!track.state.hasProperty(trackTimbreProperty)) {
            return Error{"a faixa não tem timbre"};
        }
        context_.beginChange(edit);
        track.state.removeProperty(trackTimbreProperty, &edit.getUndoManager());
        return success();
    });
}

Status TracktionTimbres::rename(const std::string& timbre, const std::string& name)
{
    auto stored = loadTimbre(timbre);
    if (!stored) {
        return Error{"timbre não encontrado"};
    }
    const auto clean = cleanTimbreName(name);
    if (!clean) {
        return Error{"nome de timbre inválido (1 a 60 caracteres)"};
    }
    if (!idNamed(*clean, timbre).empty()) {
        return Error{"já existe um timbre com este nome"};
    }
    stored->tree.setProperty(nameProperty, toJuceString(*clean), nullptr);
    const auto written = writeTimbre(timbre, stored->tree);
    if (written.ok()) {
        context_.notifyListeners();
    }
    return written;
}

Status TracktionTimbres::setFavorite(const std::string& timbre, bool favorite)
{
    auto stored = loadTimbre(timbre);
    if (!stored) {
        return Error{"timbre não encontrado"};
    }
    stored->tree.setProperty(favoriteProperty, favorite, nullptr);
    const auto written = writeTimbre(timbre, stored->tree);
    if (written.ok()) {
        context_.notifyListeners();
    }
    return written;
}

Status TracktionTimbres::remove(const std::string& timbre)
{
    if (!loadTimbre(timbre)) {
        return Error{"timbre não encontrado"};
    }
    if (!fileOf(timbre).deleteFile()) {
        return Error{"não foi possível apagar o arquivo do timbre"};
    }
    context_.notifyListeners();
    return success();
}
}  // namespace daw
