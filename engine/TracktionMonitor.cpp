#include "engine/TracktionMonitor.h"

#include "engine/MonitorBlock.h"
#include "engine/Tracks.h"

#include <vector>

namespace daw {
namespace {
juce::Array<tracktion::InputDeviceInstance*> liveInputs(tracktion::Edit& edit)
{
    if (auto* context = edit.getCurrentPlaybackContext()) {
        return context->getAllInputs();
    }
    return {};
}

// Entrada de onda que aponta para a faixa; nullptr se não há.
tracktion::InputDeviceInstance* inputFor(const juce::Array<tracktion::InputDeviceInstance*>& live,
                                         const tracktion::Track& track)
{
    for (auto* input : live) {
        const auto& device = input->getInputDevice();
        if (device.getDeviceType() == tracktion::InputDevice::waveDevice && !device.isTrackDevice() &&
            input->getTargets().contains(track.itemID)) {
            return input;
        }
    }
    return nullptr;
}

// Trechos de clipe de áudio da faixa, em segundos da timeline.
std::vector<AudioSpan> audioSpansOf(tracktion::AudioTrack& track)
{
    std::vector<AudioSpan> spans;
    for (auto* clip : track.getClips()) {
        if (dynamic_cast<tracktion::AudioClipBase*>(clip) == nullptr) {
            continue;
        }
        if (spans.size() >= MonitorSpans::capacity) {
            break;
        }
        const auto range = clip->getPosition().time;
        spans.push_back({range.getStart().inSeconds(), range.getEnd().inSeconds()});
    }
    return spans;
}
}  // namespace

void registerMonitorType(tracktion::PluginManager& manager)
{
    manager.createBuiltInType<MonitorPlugin>();
}

MonitorPlugin* monitorPluginOf(tracktion::Track& track)
{
    for (auto* plugin : track.pluginList) {
        if (auto* monitor = dynamic_cast<MonitorPlugin*>(plugin)) {
            return monitor;
        }
    }
    return nullptr;
}

void ensureMonitorPlugin(tracktion::Edit& edit, tracktion::AudioTrack& track)
{
    if (monitorPluginOf(track) != nullptr) {
        return;
    }
    const auto created = edit.getPluginCache().createNewPlugin(
        MonitorPlugin::xmlTypeName, tracktion::PluginManager::createBuiltInPluginDescription<MonitorPlugin>());
    if (created != nullptr) {
        track.pluginList.insertPlugin(created, 0, nullptr);
    }
}

void syncMonitors(tracktion::Edit& edit)
{
    disableWaveMonitoring(edit.engine);
    const auto live = liveInputs(edit);
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (kindOf(*track) == TrackKind::midi) {
            continue;
        }
        ensureMonitorPlugin(edit, *track);
        auto* plugin = monitorPluginOf(*track);
        if (plugin == nullptr) {
            continue;
        }
        plugin->setMode(monitorOf(*track));
        plugin->bindInput(inputFor(live, *track), live);
        plugin->setSpans(audioSpansOf(*track));
    }
}

void unbindMonitors(tracktion::Edit& edit)
{
    const auto live = liveInputs(edit);
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (auto* plugin = monitorPluginOf(*track)) {
            plugin->bindInput(nullptr, live);
        }
    }
}

void disableWaveMonitoring(tracktion::Engine& engine)
{
    // A UMC2 é monitorada pelo Direct Monitor da própria placa; o software não toca na entrada.
    for (auto* device : engine.getDeviceManager().getWaveInputDevices()) {
        if (device->getMonitorMode() != tracktion::InputDevice::MonitorMode::off) {
            device->setMonitorMode(tracktion::InputDevice::MonitorMode::off);
        }
    }
}
}  // namespace daw
