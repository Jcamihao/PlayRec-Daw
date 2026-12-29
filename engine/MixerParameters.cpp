#include "engine/MixerParameters.h"

#include "engine/Tracks.h"

namespace daw {
namespace {
void refresh(tracktion::VolumeAndPanPlugin& plugin)
{
    plugin.volParam->updateFromAttachedValue();
    plugin.panParam->updateFromAttachedValue();
}
}  // namespace

void writeVolume(tracktion::VolumeAndPanPlugin& plugin, float sliderPosition)
{
    plugin.volume = sliderPosition;
    refresh(plugin);
}

void writePan(tracktion::VolumeAndPanPlugin& plugin, float pan)
{
    plugin.pan = pan;
    refresh(plugin);
}

void refreshMixerParameters(tracktion::Edit& edit)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        if (auto* plugin = volumePluginOf(*track)) {
            refresh(*plugin);
        }
    }
    if (const auto master = edit.getMasterVolumePlugin()) {
        refresh(*master);
    }
}
}  // namespace daw
