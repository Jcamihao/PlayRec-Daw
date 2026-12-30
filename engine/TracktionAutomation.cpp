#include "engine/TracktionAutomation.h"

#include "engine/Clips.h"
#include "engine/EngineContext.h"
#include "engine/Tracks.h"

#include <charconv>
#include <cmath>
#include <string>

namespace daw {
namespace {
using Kind = AutomationTarget::Kind;

// Alvo selecionado fica no estado da faixa (vai junto com o projeto): "volume", "pan" ou "plugin:<id>:<paramID>".
const juce::Identifier autoTargetProperty{"dawAutoTarget"};
const std::string pluginPrefix = "plugin:";

std::string encode(const AutomationTarget& target)
{
    if (target.kind == Kind::pan) {
        return "pan";
    }
    if (target.kind == Kind::plugin) {
        return pluginPrefix + std::to_string(target.plugin) + ":" + target.param;
    }
    return "volume";
}

std::optional<AutomationTarget> decode(const std::string& text)
{
    if (text == "volume") {
        return AutomationTarget{};
    }
    if (text == "pan") {
        return AutomationTarget{Kind::pan, 0, {}};
    }
    if (text.rfind(pluginPrefix, 0) != 0) {
        return std::nullopt;
    }
    const auto rest = text.substr(pluginPrefix.size());
    const auto colon = rest.find(':');
    if (colon == std::string::npos) {
        return std::nullopt;
    }
    Id plugin = 0;
    const char* last = rest.data() + colon;
    const auto [end, error] = std::from_chars(rest.data(), last, plugin);
    if (error != std::errc{} || end != last) {
        return std::nullopt;
    }
    return AutomationTarget{Kind::plugin, plugin, rest.substr(colon + 1)};
}

bool validValue(double value)
{
    return std::isfinite(value) && value >= 0.0 && value <= 1.0;
}

bool validPoint(AutomationPoint point)
{
    return isValidPosition(point.at) && validValue(point.value);
}

// Parâmetro do plugin externo da faixa; nullptr se não existe. O plugin é dono do parâmetro.
tracktion::AutomatableParameter* pluginParameter(tracktion::Track& track, const AutomationTarget& target)
{
    for (auto* plugin : track.pluginList) {
        auto* external = dynamic_cast<tracktion::ExternalPlugin*>(plugin);
        if (external != nullptr && external->itemID.getRawID() == target.plugin) {
            return external->getAutomatableParameterByID(toJuceString(target.param)).get();
        }
    }
    return nullptr;
}

// Parâmetro do alvo na faixa ou grupo; erro com a causa.
Result<tracktion::AutomatableParameter*> resolve(tracktion::Edit& edit, Id track, const AutomationTarget& target)
{
    auto* any = findAnyTrack(edit, track);
    if (any == nullptr) {
        return Error{"faixa não encontrada"};
    }
    if (target.kind == Kind::plugin) {
        auto* param = pluginParameter(*any, target);
        if (param == nullptr) {
            return Error{"parâmetro de plugin não encontrado"};
        }
        return param;
    }
    auto* volume = volumePluginOf(*any);
    if (volume == nullptr) {
        return Error{"faixa sem controle de volume"};
    }
    if (target.kind == Kind::pan) {
        return volume->panParam.get();
    }
    return volume->volParam.get();
}

// O Tracktion grava o valor automatizado no próprio fader enquanto a curva toca. Por isso o valor
// do fader é guardado na faixa quando a primeira curva é criada, e volta quando a última some
// (aqui ao apagar o último ponto; no undo/redo, em undoOrRedo).
// Parâmetro de plugin não tem fader: fica no último valor da curva.
juce::Identifier baseProperty(const AutomationTarget& target)
{
    return target.kind == Kind::pan ? autoBasePanProperty : autoBaseVolumeProperty;
}

void rememberBase(tracktion::Edit& edit, tracktion::Track& track, const AutomationTarget& target)
{
    const auto* volume = volumePluginOf(track);
    if (volume == nullptr || target.kind == Kind::plugin) {
        return;
    }
    const auto base = target.kind == Kind::pan ? volume->pan.get() : volume->volume.get();
    track.state.setProperty(baseProperty(target), static_cast<double>(base), &edit.getUndoManager());
}

void restoreBase(tracktion::Edit& edit, tracktion::Track& track, const AutomationTarget& target,
                 tracktion::AutomatableParameter& param)
{
    auto* volume = volumePluginOf(track);
    const auto stored = track.state[baseProperty(target)];
    if (volume == nullptr || target.kind == Kind::plugin || stored.isVoid()) {
        return;
    }
    const auto base = static_cast<float>(static_cast<double>(stored));
    if (target.kind == Kind::pan) {
        volume->pan.setValue(base, &edit.getUndoManager());
    } else {
        volume->volume.setValue(base, &edit.getUndoManager());
    }
    param.updateFromAttachedValue();
}

Status checkIndex(const tracktion::AutomationCurve& curve, int index)
{
    if (index < 0 || index >= curve.getNumPoints()) {
        return Error{"ponto não encontrado"};
    }
    return success();
}
}  // namespace

Result<std::vector<AutomationTargetInfo>> TracktionAutomation::targets(Id track) const
{
    return context_.withEdit([track](tracktion::Edit& edit) -> Result<std::vector<AutomationTargetInfo>> {
        auto* any = findAnyTrack(edit, track);
        if (any == nullptr) {
            return Error{"faixa não encontrada"};
        }
        if (volumePluginOf(*any) == nullptr) {
            return Error{"faixa sem controle de volume"};
        }
        std::vector<AutomationTargetInfo> list{{{Kind::volume, 0, {}}, "Volume"},
                                               {{Kind::pan, 0, {}}, "Pan"}};
        for (auto* plugin : any->pluginList) {
            auto* external = dynamic_cast<tracktion::ExternalPlugin*>(plugin);
            if (external == nullptr) {
                continue;
            }
            for (auto* param : external->getAutomatableParameters()) {
                const auto name = toUtf8(external->getName()) + ": " + toUtf8(param->getParameterName());
                list.push_back({{Kind::plugin, external->itemID.getRawID(), toUtf8(param->paramID)}, name});
            }
        }
        return list;
    });
}

Status TracktionAutomation::select(Id track, std::optional<AutomationTarget> target)
{
    return context_.withEdit([this, track, target](tracktion::Edit& edit) -> Status {
        auto* any = findAnyTrack(edit, track);
        if (any == nullptr) {
            return Error{"faixa não encontrada"};
        }
        if (target) {
            const auto checked = resolve(edit, track, *target);
            if (!checked.ok()) {
                return checked.error();
            }
        }
        context_.beginChange(edit);
        const auto text = target ? toJuceString(encode(*target)) : juce::String{};
        any->state.setProperty(autoTargetProperty, text, &edit.getUndoManager());
        return success();
    });
}

Result<std::optional<AutomationTarget>> TracktionAutomation::selected(Id track) const
{
    return context_.withEdit([track](tracktion::Edit& edit) -> Result<std::optional<AutomationTarget>> {
        auto* any = findAnyTrack(edit, track);
        if (any == nullptr) {
            return Error{"faixa não encontrada"};
        }
        const auto text = any->state[autoTargetProperty].toString();
        if (text.isEmpty()) {
            return std::optional<AutomationTarget>{};
        }
        return decode(toUtf8(text));
    });
}

Result<std::vector<AutomationPoint>> TracktionAutomation::points(Id track, const AutomationTarget& target) const
{
    return context_.withEdit([track, target](tracktion::Edit& edit) -> Result<std::vector<AutomationPoint>> {
        const auto param = resolve(edit, track, target);
        if (!param.ok()) {
            return param.error();
        }
        const auto& curve = param.value()->getCurve();
        std::vector<AutomationPoint> points;
        for (int i = 0; i < curve.getNumPoints(); ++i) {
            const auto value = param.value()->valueRange.convertTo0to1(curve.getPointValue(i));
            points.push_back({toBeats(edit, curve.getPointTime(i)), static_cast<double>(value)});
        }
        return points;
    });
}

Result<int> TracktionAutomation::add(Id track, const AutomationTarget& target, AutomationPoint point)
{
    return context_.withEdit([this, track, target, point](tracktion::Edit& edit) -> Result<int> {
        if (!validPoint(point)) {
            return Error{"ponto inválido (posição >= 0 e valor de 0 a 1)"};
        }
        const auto time = toTime(edit, point.at);
        if (!fitsInEdit(time)) {
            return Error{"o ponto passa do limite do projeto (48 h)"};
        }
        const auto param = resolve(edit, track, target);
        if (!param.ok()) {
            return param.error();
        }
        context_.beginChange(edit);
        auto* owner = param.value();
        if (owner->getCurve().getNumPoints() == 0) {
            rememberBase(edit, *findAnyTrack(edit, track), target);
        }
        // O Tracktion guarda os pontos em segundos e, sem isto, o andamento não os move com os clipes.
        owner->automatableEditElement.remapOnTempoChange = true;
        const auto raw = owner->valueRange.convertFrom0to1(static_cast<float>(point.value));
        const auto index = owner->getCurve().addPoint(time, raw, 0.0f);  // curva 0 = reta
        owner->curveHasChanged();
        owner->updateStream();  // síncrono: sem isso o export logo depois lê a curva antiga
        return index;
    });
}

Result<int> TracktionAutomation::move(Id track, const AutomationTarget& target, int index, AutomationPoint point,
                                      bool continuing)
{
    return context_.withEdit([this, track, target, index, point, continuing](tracktion::Edit& edit) -> Result<int> {
        if (!validPoint(point)) {
            return Error{"ponto inválido (posição >= 0 e valor de 0 a 1)"};
        }
        const auto time = toTime(edit, point.at);
        if (!fitsInEdit(time)) {
            return Error{"o ponto passa do limite do projeto (48 h)"};
        }
        const auto param = resolve(edit, track, target);
        if (!param.ok()) {
            return param.error();
        }
        auto* owner = param.value();
        if (const auto checked = checkIndex(owner->getCurve(), index); !checked.ok()) {
            return checked.error();
        }
        continuing ? context_.markChanged() : context_.beginChange(edit);
        const auto raw = owner->valueRange.convertFrom0to1(static_cast<float>(point.value));
        const auto moved = owner->getCurve().movePoint(index, time, raw, false);
        owner->curveHasChanged();
        owner->updateStream();
        return moved;
    });
}

Status TracktionAutomation::remove(Id track, const AutomationTarget& target, int index)
{
    return context_.withEdit([this, track, target, index](tracktion::Edit& edit) -> Status {
        const auto param = resolve(edit, track, target);
        if (!param.ok()) {
            return param.error();
        }
        auto* owner = param.value();
        if (const auto checked = checkIndex(owner->getCurve(), index); !checked.ok()) {
            return checked;
        }
        context_.beginChange(edit);
        owner->getCurve().removePoint(index);
        if (owner->getCurve().getNumPoints() == 0) {
            restoreBase(edit, *findAnyTrack(edit, track), target, *owner);
        }
        owner->curveHasChanged();
        owner->updateStream();
        return success();
    });
}
}  // namespace daw
