#include "engine/MixerParameters.h"

#include "engine/Tracks.h"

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
}  // namespace

void writeVolume(tracktion::VolumeAndPanPlugin& plugin, float sliderPosition)
{
    storeCurrentValue(plugin.volume);
    plugin.volume = sliderPosition;
    refresh(plugin);
}

void writePan(tracktion::VolumeAndPanPlugin& plugin, float pan)
{
    storeCurrentValue(plugin.pan);
    plugin.pan = pan;
    refresh(plugin);
}

void refreshMixerParameters(tracktion::Edit& edit)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        if (auto* plugin = volumePluginOf(*track)) {
            refresh(*plugin);
        }
        // Undo/redo muda as curvas de automação; o cache delas é atualizado aqui, sem esperar o timer.
        for (auto* plugin : track->pluginList) {
            for (auto* param : plugin->getAutomatableParameters()) {
                param->updateStream();
            }
        }
    }
    if (const auto master = edit.getMasterVolumePlugin()) {
        refresh(*master);
    }
}
}  // namespace daw
