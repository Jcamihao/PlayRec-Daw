#include "engine/MixerParameters.h"

#include "engine/EffectPlugins.h"
#include "engine/Tracks.h"

#include <vector>

namespace daw {
namespace {
void refresh(tracktion::VolumeAndPanPlugin& plugin)
{
    plugin.volParam->updateFromAttachedValue();
    plugin.panParam->updateFromAttachedValue();
}

// Se a propriedade ainda não existe no estado, o undo a remove e o redo se perde. Gravar antes o
// valor atual, sem undo, faz o undo restaurar um valor em vez de apagar a propriedade.
void storeCurrentValue(juce::CachedValue<float>& value)
{
    if (value.isUsingDefault()) {
        value.setValue(value.get(), nullptr);
    }
}
// Ajuste do usuário num controle automatizado passa a ser o valor que volta quando a curva some.
void keepAsBase(tracktion::VolumeAndPanPlugin& plugin, const tracktion::AutomatableParameter& param,
                const juce::Identifier& property, float value)
{
    auto* track = plugin.getOwnerTrack();
    if (track != nullptr && param.hasAutomationPoints() && track->state.hasProperty(property)) {
        track->state.setProperty(property, static_cast<double>(value), &plugin.edit.getUndoManager());
    }
}

// Controle de faixa que tinha curva antes do undo/redo.
struct AutomatedFader {
    tracktion::Plugin::Ptr owner;  // mantém o plugin vivo se o undo tirar a faixa
    tracktion::AutomatableParameter::Ptr param;
    juce::CachedValue<float>* value;
    float base;
};

std::vector<AutomatedFader> automatedFaders(tracktion::Edit& edit)
{
    std::vector<AutomatedFader> faders;
    for (auto* track : tracktion::getAllTracks(edit)) {
        auto* plugin = volumePluginOf(*track);
        if (plugin == nullptr) {
            continue;
        }
        const auto collect = [&](tracktion::AutomatableParameter::Ptr param, juce::CachedValue<float>& value,
                                 const juce::Identifier& property) {
            if (param->hasAutomationPoints() && track->state.hasProperty(property)) {
                const auto base = static_cast<float>(static_cast<double>(track->state[property]));
                faders.push_back({plugin, param, &value, base});
            }
        };
        collect(plugin->volParam, plugin->volume, autoBaseVolumeProperty);
        collect(plugin->panParam, plugin->pan, autoBasePanProperty);
    }
    return faders;
}
}  // namespace

void updateAutomationStreams(tracktion::Edit& edit)
{
    for (auto* param : edit.getAllAutomatableParams(true)) {
        param->updateStream();
    }
}

void writeVolume(tracktion::VolumeAndPanPlugin& plugin, float sliderPosition)
{
    storeCurrentValue(plugin.volume);
    plugin.volume = sliderPosition;
    keepAsBase(plugin, *plugin.volParam, autoBaseVolumeProperty, sliderPosition);
    refresh(plugin);
}

void writePan(tracktion::VolumeAndPanPlugin& plugin, float pan)
{
    storeCurrentValue(plugin.pan);
    plugin.pan = pan;
    keepAsBase(plugin, *plugin.panParam, autoBasePanProperty, pan);
    refresh(plugin);
}

void undoOrRedo(tracktion::Edit& edit, bool redo)
{
    const auto faders = automatedFaders(edit);
    redo ? edit.redo() : edit.undo();
    // Sem isto o cache das curvas só muda no timer do Tracktion.
    updateAutomationStreams(edit);

    // Com curva, quem manda no controle é ela: reaplicar o fader moveria um ponto único e apagaria o redo.
    const auto refreshFree = [](tracktion::AutomatableParameter& param) {
        if (!param.hasAutomationPoints()) {
            param.updateFromAttachedValue();
        }
    };
    for (auto* track : tracktion::getAllTracks(edit)) {
        if (auto* plugin = volumePluginOf(*track)) {
            refreshFree(*plugin->volParam);
            refreshFree(*plugin->panParam);
        }
    }
    if (const auto master = edit.getMasterVolumePlugin()) {
        refresh(*master);
    }
    // Efeitos internos: o undo muda o estado, não o parâmetro que o áudio lê.
    for (auto* track : tracktion::getAllTracks(edit)) {
        for (auto* plugin : track->pluginList) {
            if (!kindOfPlugin(*plugin)) {
                continue;
            }
            for (auto* param : plugin->getAutomatableParameters()) {
                refreshFree(*param);
            }
        }
    }

    // A curva sumiu neste passo: o fader guarda o último valor automatizado, volta o do usuário (sem undo).
    for (const auto& fader : faders) {
        if (!fader.param->hasAutomationPoints()) {
            fader.value->setValue(fader.base, nullptr);
            fader.param->updateFromAttachedValue();
        }
    }
}
}  // namespace daw
