#include "engine/TracktionEffects.h"

#include "engine/BandEqPlugin.h"
#include "engine/CabinetPlugin.h"
#include "engine/DawCompressorPlugin.h"
#include "engine/DrivePlugin.h"
#include "engine/EffectPlugins.h"
#include "engine/EngineContext.h"
#include "engine/NamAmpPlugin.h"
#include "engine/Tracks.h"

#include <cmath>
#include <string>
#include <vector>

namespace daw {
namespace {
// Tempo de atraso: o motor não define teto; 2000 ms é o limite escolhido aqui.
constexpr int minDelayMs = 1;
constexpr int maxDelayMs = 2000;

// Efeito da cadeia: interno ou VST3 de efeito (instrumento VST tem peça própria).
std::optional<EffectKind> chainKind(const tracktion::Plugin& plugin)
{
    if (const auto* external = dynamic_cast<const tracktion::ExternalPlugin*>(&plugin)) {
        return external->desc.isInstrument ? std::nullopt : std::optional{EffectKind::vst};
    }
    return kindOfPlugin(plugin);
}

struct EffectRef {
    tracktion::Track* track = nullptr;
    tracktion::Plugin* plugin = nullptr;
};

EffectRef findEffect(tracktion::Edit& edit, Id id)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        if (!track->isAudioTrack() && !track->isFolderTrack()) {
            continue;  // fixas (tempo, master...) não expõem efeitos
        }
        for (auto* plugin : track->pluginList) {
            if (chainKind(*plugin) && plugin->itemID.getRawID() == id) {
                return {track, plugin};
            }
        }
    }
    return {};
}

// Chave do console: paramID em minúsculas, espaço trocado por hífen ("mid freq 1" -> "mid-freq-1").
std::string keyOf(const juce::String& paramID)
{
    return toUtf8(paramID.toLowerCase().replaceCharacter(' ', '-'));
}

// Mistura do reverb: o motor não tem o parâmetro, ele grava wet-level e dry-level.
double reverbMixOfPlugin(tracktion::Plugin& plugin)
{
    double wet = 0.0, dry = 0.5;
    for (auto* param : plugin.getAutomatableParameters()) {
        const auto key = keyOf(param->paramID);
        if (key == "wet-level") {
            wet = param->getCurrentValue();
        } else if (key == "dry-level") {
            dry = param->getCurrentValue();
        }
    }
    return daw::reverbMixOf(wet, dry);
}

// Unidade de cada parâmetro. Reverb e o mix do delay não têm unidade: valor de 0 a 1.
std::string unitOf(EffectKind kind, const std::string& key)
{
    if (kind == EffectKind::cabinet) {
        if (key == "volume") {
            return "dB";
        }
        return (key == "low-cut" || key == "high-cut") ? "Hz" : "";
    }
    if (kind == EffectKind::gate) {
        return key == "threshold" ? "dB" : "ms";
    }
    if (kind == EffectKind::amp) {
        return (key == "input" || key == "gate" || key == "output") ? "dB" : "";
    }
    if (kind == EffectKind::drive) {
        if (key == "drive" || key == "level") {
            return "dB";
        }
        return key == "tone" ? "Hz" : "";
    }
    if (key.find("freq") != std::string::npos) {
        return "Hz";
    }
    if (bandLayoutOf(kind) != nullptr) {
        if (key == "out") {
            return "dB";
        }
        return key.find("gain") != std::string::npos ? "dB" : "";
    }
    switch (kind) {
        case EffectKind::eq:
            return key.find("gain") != std::string::npos ? "dB" : "";
        case EffectKind::compressor:
            if (key == "threshold") {
                return "linear";  // amplitude, não dB (ver CompressorPlugin::applyToBuffer)
            }
            if (key == "attack" || key == "release") {
                return "ms";
            }
            return (key == "output-gain" || key == "input-gain") ? "dB" : "";
        case EffectKind::delay:
            if (key == "feedback") {
                return "dB";
            }
            if (key == "filter") {
                return "Hz";
            }
            return key == "length" ? "ms" : "";
        case EffectKind::reverb:
            return key == "pre-delay" ? "ms" : "";
    }
    return "";
}

std::string nameOf(EffectKind kind, const std::string& key, const juce::String& paramName)
{
    if (kind == EffectKind::delay && key == "length") {
        return "Tempo do atraso";
    }
    if (kind == EffectKind::reverb && key == "mix") {
        return "Mistura";
    }
    return toUtf8(paramName);
}

template <class Operation>
Status withEffect(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Status {
        const auto ref = findEffect(edit, id);
        if (ref.plugin == nullptr) {
            return Error{"efeito não encontrado"};
        }
        return operation(edit, *ref.plugin);
    });
}

// Antes do fader: a cadeia lê de cima para baixo e o volume é o último passo da faixa.
int insertionIndex(tracktion::Track& track)
{
    auto* volume = volumePluginOf(track);
    return volume != nullptr ? track.pluginList.indexOf(volume) : -1;
}
}  // namespace

Result<Id> TracktionEffects::add(Id trackId, EffectKind kind)
{
    return context_.withEdit([this, trackId, kind](tracktion::Edit& edit) -> Result<Id> {
        auto* track = findAnyTrack(edit, trackId);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        if (kind == EffectKind::vst) {
            return Error{"VST3 entra pela lista de plugins"};
        }
        if (!track->pluginList.canInsertPlugin()) {
            return Error{"limite de plugins da faixa atingido"};
        }
        const auto created = edit.getPluginCache().createNewPlugin(typeOf(kind), {});
        if (created == nullptr) {
            return Error{"não foi possível criar o efeito"};
        }
        context_.beginChange(edit);
        track->pluginList.insertPlugin(created, insertionIndex(*track), nullptr);
        if (track->pluginList.indexOf(created.get()) < 0) {
            return Error{"a faixa recusou o efeito"};
        }
        // Grava os padrões no estado, sem undo. Sem a propriedade, o undo de um ajuste a apaga, o
        // refresh do parâmetro a recria dentro do histórico e o redo se perde.
        for (auto* param : created->getAutomatableParameters()) {
            param->setParameter(param->getCurrentValue(), juce::sendNotification);
        }
        return Id{created->itemID.getRawID()};
    });
}

Status TracktionEffects::remove(Id id)
{
    return withEffect(context_, id, [this](tracktion::Edit& edit, tracktion::Plugin& plugin) {
        // Antes da transação: o undo da remoção devolve o efeito com os ajustes atuais.
        plugin.flushPluginStateToValueTree();
        context_.beginChange(edit);
        plugin.deleteFromParent();
        return success();
    });
}

Status TracktionEffects::move(Id id, int index)
{
    return context_.withEdit([this, id, index](tracktion::Edit& edit) -> Status {
        const auto ref = findEffect(edit, id);
        if (ref.plugin == nullptr) {
            return Error{"efeito não encontrado"};
        }
        std::vector<tracktion::Plugin*> others;  // outros efeitos da faixa, na ordem da cadeia
        for (auto* plugin : ref.track->pluginList) {
            if (chainKind(*plugin) && plugin != ref.plugin) {
                others.push_back(plugin);
            }
        }
        if (index < 0 || static_cast<std::size_t>(index) > others.size()) {
            return Error{"posição fora da lista de efeitos (0 a " + std::to_string(others.size()) + ")"};
        }
        if (others.empty()) {
            return success();
        }
        // ValueTree: a posição final é a do índice de destino depois de tirar o efeito de onde está.
        auto& state = ref.plugin->state;
        auto parent = state.getParent();
        const int from = parent.indexOf(state);
        int target = 0;
        if (static_cast<std::size_t>(index) < others.size()) {
            const int before = parent.indexOf(others[static_cast<std::size_t>(index)]->state);
            target = from < before ? before - 1 : before;
        } else {
            const int last = parent.indexOf(others.back()->state);
            target = (from < last ? last - 1 : last) + 1;
        }
        if (target == from) {
            return success();
        }
        context_.beginChange(edit);
        parent.moveChild(from, target, &edit.getUndoManager());
        return success();
    });
}

Status TracktionEffects::setEnabled(Id id, bool enabled)
{
    return withEffect(context_, id, [this, enabled](tracktion::Edit& edit, tracktion::Plugin& plugin) {
        if (plugin.isEnabled() == enabled) {
            return success();
        }
        context_.beginChange(edit);
        plugin.setEnabled(enabled);
        return success();
    });
}

Result<std::vector<EffectInfo>> TracktionEffects::list(Id trackId) const
{
    return context_.withEdit([trackId](tracktion::Edit& edit) -> Result<std::vector<EffectInfo>> {
        auto* track = findAnyTrack(edit, trackId);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        std::vector<EffectInfo> effects;
        for (auto* plugin : track->pluginList) {
            if (const auto kind = chainKind(*plugin)) {
                const auto* external = dynamic_cast<tracktion::ExternalPlugin*>(plugin);
                const bool missing = external != nullptr && external->getAudioPluginInstance() == nullptr;
                effects.push_back({plugin->itemID.getRawID(), *kind,
                                   toUtf8(plugin->getName()) + (missing ? " (ausente)" : ""), plugin->isEnabled()});
            }
        }
        return effects;
    });
}

Result<std::vector<EffectParamInfo>> TracktionEffects::params(Id id) const
{
    return context_.withEdit([id](tracktion::Edit& edit) -> Result<std::vector<EffectParamInfo>> {
        const auto ref = findEffect(edit, id);
        if (ref.plugin == nullptr) {
            return Error{"efeito não encontrado"};
        }
        const auto kind = *chainKind(*ref.plugin);
        if (kind == EffectKind::vst) {
            return std::vector<EffectParamInfo>{};  // os botões do VST ficam na janela dele
        }
        std::vector<EffectParamInfo> params;
        double wetMin = 0.0, wetMax = 0.0;  // curva do wet-level do reverb, para a mistura
        bool wetAutomated = false;
        for (auto* param : ref.plugin->getAutomatableParameters()) {
            const auto key = keyOf(param->paramID);
            EffectParamInfo info{key, nameOf(kind, key, param->getParameterName()), unitOf(kind, key),
                                 param->valueRange.start, param->valueRange.end, param->getCurrentValue()};
            const auto& curve = param->getCurve();
            for (int i = 0; i < curve.getNumPoints(); ++i) {
                const double value = curve.getPointValue(i);
                info.autoMin = info.automated ? std::min(info.autoMin, value) : value;
                info.autoMax = info.automated ? std::max(info.autoMax, value) : value;
                info.automated = true;
            }
            if (kind == EffectKind::reverb && key == "wet-level") {
                wetAutomated = info.automated;
                wetMin = info.autoMin;
                wetMax = info.autoMax;
            }
            params.push_back(info);
        }
        if (auto* delay = dynamic_cast<tracktion::DelayPlugin*>(ref.plugin)) {
            params.push_back({"length", nameOf(kind, "length", {}), unitOf(kind, "length"), minDelayMs, maxDelayMs,
                              static_cast<double>(delay->lengthMs.get())});
        }
        if (dynamic_cast<tracktion::ReverbPlugin*>(ref.plugin) != nullptr) {
            const double mix = reverbMixOfPlugin(*ref.plugin);
            EffectParamInfo info{"mix", nameOf(kind, "mix", {}), unitOf(kind, "mix"), 0.0, 1.0, mix};
            if (wetAutomated) {  // a mistura não é parâmetro do motor: a faixa sai da curva do wet-level
                const double dry = daw::reverbLevelsOf(mix).second;
                info.automated = true;
                info.autoMin = daw::reverbMixOf(wetMin, dry);
                info.autoMax = daw::reverbMixOf(wetMax, dry);
            }
            params.push_back(info);
        }
        if (const auto* band = dynamic_cast<const BandEqPlugin*>(ref.plugin)) {
            band->listSettings(params);
        }
        if (const auto* drive = dynamic_cast<const DrivePlugin*>(ref.plugin)) {
            params.push_back({"type", "Tipo", "0 overdrive, 1 distortion", 0, 1, static_cast<double>(drive->type())});
        }
        return params;
    });
}

Status TracktionEffects::setParam(Id id, const std::string& key, double value, bool continuing)
{
    return withEffect(context_, id, [this, &key, value, continuing](tracktion::Edit& edit, tracktion::Plugin& plugin) -> Status {
        const auto change = [this, continuing](tracktion::Edit& e) {
            continuing ? context_.markChanged() : context_.beginChange(e);
        };
        if (auto* delay = dynamic_cast<tracktion::DelayPlugin*>(&plugin); delay != nullptr && key == "length") {
            if (!(value >= minDelayMs && value <= maxDelayMs)) {
                return Error{"tempo fora do intervalo (1 a 2000 ms)"};
            }
            change(edit);
            delay->lengthMs = static_cast<int>(std::lround(value));
            return success();
        }
        if (dynamic_cast<tracktion::ReverbPlugin*>(&plugin) != nullptr && key == "mix") {
            if (!(value >= 0.0 && value <= 1.0)) {
                return Error{"mistura fora do intervalo (0 a 1)"};
            }
            tracktion::AutomatableParameter* wet = nullptr;
            tracktion::AutomatableParameter* dry = nullptr;
            for (auto* param : plugin.getAutomatableParameters()) {
                const auto paramKey = keyOf(param->paramID);
                if (paramKey == "wet-level") {
                    wet = param;
                } else if (paramKey == "dry-level") {
                    dry = param;
                }
            }
            if (wet == nullptr || dry == nullptr) {
                return Error{"reverb sem níveis de mistura"};
            }
            const auto [wetLevel, dryLevel] = daw::reverbLevelsOf(value);
            change(edit);  // um passo de desfazer para as duas escritas
            wet->setParameter(static_cast<float>(wetLevel), juce::sendNotification);
            dry->setParameter(static_cast<float>(dryLevel), juce::sendNotification);
            return success();
        }
        for (auto* param : plugin.getAutomatableParameters()) {
            if (keyOf(param->paramID) != key) {
                continue;
            }
            const auto low = param->valueRange.start;
            const auto high = param->valueRange.end;
            if (!(value >= low && value <= high)) {
                return Error{"valor fora do intervalo (veja fx params)"};
            }
            change(edit);
            param->setParameter(static_cast<float>(value), juce::sendNotification);
            return success();
        }
        if (auto* drive = dynamic_cast<DrivePlugin*>(&plugin); drive != nullptr && key == "type") {
            if (!(value == 0 || value == 1)) {
                return Error{"tipo fora de 0 e 1 (0 overdrive, 1 distortion)"};
            }
            change(edit);
            drive->setType(static_cast<int>(value));
            return success();
        }
        if (auto* band = dynamic_cast<BandEqPlugin*>(&plugin); band != nullptr && band->isSetting(key)) {
            if (const auto checked = band->checkSetting(key, value); !checked.ok()) {
                return checked;
            }
            change(edit);
            band->writeSetting(key, value);
            return success();
        }
        return Error{"parâmetro não encontrado (veja fx params)"};
    });
}

Result<EffectMeter> TracktionEffects::meter(Id id) const
{
    return context_.withEdit([id](tracktion::Edit& edit) -> Result<EffectMeter> {
        const auto ref = findEffect(edit, id);
        if (const auto* amp = dynamic_cast<const NamAmpPlugin*>(ref.plugin)) {
            return amp->meter();
        }
        if (const auto* gate = dynamic_cast<const GatePlugin*>(ref.plugin)) {
            return gate->meter();
        }
        const auto* comp = dynamic_cast<const DawCompressorPlugin*>(ref.plugin);
        if (comp == nullptr) {
            return Error{"o efeito não tem medidor"};
        }
        return comp->meter();
    });
}

Result<std::vector<double>> TracktionEffects::response(Id id, double sampleRate,
                                                        const std::vector<double>& freqs) const
{
    return context_.withEdit([id, sampleRate, &freqs](tracktion::Edit& edit) -> Result<std::vector<double>> {
        const auto ref = findEffect(edit, id);
        if (ref.plugin == nullptr) {
            return Error{"efeito não encontrado"};
        }
        if (auto* amp = dynamic_cast<NamAmpPlugin*>(ref.plugin)) {
            amp->syncModel();
            auto db = amp->modelResponse(freqs);
            if (db.empty()) {
                return Error{"o amp não tem modelo carregado"};
            }
            return db;
        }
        if (auto* cabinet = dynamic_cast<CabinetPlugin*>(ref.plugin)) {
            cabinet->syncIr();  // o caminho pode ter mudado por undo
            auto db = cabinet->irResponseDb(freqs);
            if (db.empty()) {
                return Error{"o gabinete não tem IR carregado"};
            }
            return db;
        }
        const auto* band = dynamic_cast<const BandEqPlugin*>(ref.plugin);
        if (band == nullptr) {
            return Error{"a curva de resposta vale só para EQ de bandas e gabinete IR"};
        }
        const auto settings = band->currentSettings();
        if (!(sampleRate >= 8000.0)) {
            return Error{"taxa de amostragem inválida"};
        }
        std::vector<double> db;
        for (const double f : freqs) {
            db.push_back(responseDb(settings, sampleRate, f));
        }
        return db;
    });
}
Status TracktionEffects::setIr(Id id, const std::string& path)
{
    return withEffect(context_, id, [this, &path](tracktion::Edit& edit, tracktion::Plugin& plugin) -> Status {
        auto* cabinet = dynamic_cast<CabinetPlugin*>(&plugin);
        auto* amp = dynamic_cast<NamAmpPlugin*>(&plugin);
        if (cabinet == nullptr && amp == nullptr) {
            return Error{"o efeito não carrega arquivo (só gabinete IR e amp)"};
        }
        const auto text = toJuceString(path);
        const auto file = juce::File::isAbsolutePath(text) ? juce::File(text)
                                                            : juce::File::getCurrentWorkingDirectory().getChildFile(text);
        if (path.empty()) {  // remover: o som passa limpo; o undo devolve o arquivo
            if (amp != nullptr) {
                amp->cancelLoad();  // sem isto a carga em andamento voltaria a pôr um modelo
            }
            const bool has = amp != nullptr ? !amp->modelInfo().path.empty() : cabinet->irPath().isNotEmpty();
            if (has) {
                context_.beginChange(edit);
                amp != nullptr ? amp->setModelPath({}) : cabinet->setIrPath({});
            }
            return success();
        }
        // Arquivo inválido: erro antes de qualquer mudança, o caminho antigo continua.
        if (const auto checked = amp != nullptr ? checkNamFile(file) : checkIrFile(file); !checked.ok()) {
            return checked;
        }
        context_.beginChange(edit);
        if (amp != nullptr) {
            amp->setModelPath(file.getFullPathName());
        } else {
            cabinet->setIrPath(file.getFullPathName());
        }
        return success();
    });
}

Status TracktionEffects::loadModel(Id id, const std::string& path)
{
    return withEffect(context_, id, [this, &path](tracktion::Edit&, tracktion::Plugin& plugin) -> Status {
        auto* amp = dynamic_cast<NamAmpPlugin*>(&plugin);
        if (amp == nullptr) {
            return Error{"o efeito não é um amp"};
        }
        const auto text = toJuceString(path);
        const auto file = juce::File::isAbsolutePath(text) ? juce::File(text)
                                                            : juce::File::getCurrentWorkingDirectory().getChildFile(text);
        if (!file.existsAsFile()) {
            return Error{"modelo NAM não encontrado: " + path};
        }
        const auto current = amp->modelInfo();
        if (current.loaded && juce::File(toJuceString(current.path)) == file) {
            amp->cancelLoad();  // já é o modelo atual: não suja o projeto
            return success();
        }
        amp->startLoad(file.getFullPathName(), [this, amp] { context_.beginChange(amp->edit); });
        return success();
    });
}

Result<ModelLoad> TracktionEffects::modelLoad(Id id) const
{
    return context_.withEdit([id](tracktion::Edit& edit) -> Result<ModelLoad> {
        const auto* amp = dynamic_cast<const NamAmpPlugin*>(findEffect(edit, id).plugin);
        if (amp == nullptr) {
            return Error{"o efeito não é um amp"};
        }
        return amp->loadState();
    });
}

Status TracktionEffects::cancelModelLoad(Id id)
{
    return withEffect(context_, id, [](tracktion::Edit&, tracktion::Plugin& plugin) -> Status {
        auto* amp = dynamic_cast<NamAmpPlugin*>(&plugin);
        if (amp == nullptr) {
            return Error{"o efeito não é um amp"};
        }
        amp->cancelLoad();
        return success();
    });
}

Result<IrInfo> TracktionEffects::ir(Id id) const
{
    return context_.withEdit([id](tracktion::Edit& edit) -> Result<IrInfo> {
        const auto ref = findEffect(edit, id);
        if (auto* amp = dynamic_cast<NamAmpPlugin*>(ref.plugin)) {
            amp->syncModel();
            return amp->modelInfo();
        }
        auto* cabinet = dynamic_cast<CabinetPlugin*>(ref.plugin);
        if (cabinet == nullptr) {
            return Error{"o efeito não carrega arquivo (só gabinete IR e amp)"};
        }
        cabinet->syncIr();  // o caminho pode ter mudado por undo
        return cabinet->irInfo();
    });
}
}  // namespace daw
