#include "engine/TracktionMonitor.h"

#include "engine/MonitorBlock.h"
#include "engine/RecordingInputs.h"
#include "engine/Tracks.h"

#include <algorithm>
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

void ensureMonitorPlugin(tracktion::Edit& edit, tracktion::AudioTrack& track, juce::UndoManager* undo)
{
    if (monitorPluginOf(track) != nullptr) {
        return;
    }
    const auto created = edit.getPluginCache().createNewPlugin(
        MonitorPlugin::xmlTypeName, tracktion::PluginManager::createBuiltInPluginDescription<MonitorPlugin>());
    if (created != nullptr) {
        // pluginList.insertPlugin sempre usa o UndoManager do Edit: a inserção é feita direto na árvore.
        const int first = track.state.indexOf(track.state.getChildWithName(tracktion::IDs::PLUGIN));
        track.state.addChild(created->state, first, undo);
    }
}

void syncMonitors(tracktion::Edit& edit)
{
    applyInputPairs(edit);
    disableWaveMonitoring(edit.engine);
    // As entradas só existem com o contexto alocado; sem faixa monitorando, nada é alocado.
    const auto tracks = tracktion::getAudioTracks(edit);
    const bool monitoring = std::any_of(tracks.begin(), tracks.end(), [](auto* track) {
        return kindOf(*track) != TrackKind::midi && monitorOf(*track) != MonitorMode::off;
    });
    if (monitoring) {
        edit.getTransport().ensureContextAllocated();
    }
    const auto live = liveInputs(edit);
    for (auto* track : tracks) {
        if (kindOf(*track) == TrackKind::midi) {
            continue;
        }
        ensureMonitorPlugin(edit, *track, nullptr);
        auto* plugin = monitorPluginOf(*track);
        if (plugin == nullptr) {
            continue;
        }
        const auto mode = monitorOf(*track);
        plugin->setSpans(audioSpansOf(*track));
        plugin->setMode(mode);
        // off não registra consumidor. Não depende de a faixa estar armada: o target é só da gravação.
        auto* input = mode == MonitorMode::off ? nullptr : waveInputFor(edit.engine, live, *track);
        plugin->bindInput(input, live);
    }
}

void unbindMonitors(tracktion::Edit& edit)
{
    const auto live = liveInputs(edit);
    // Pelo cache, não pelas faixas: o plugin de uma faixa recém-removida ainda está ligado.
    for (auto* plugin : edit.getPluginCache().getPlugins()) {
        if (auto* monitor = dynamic_cast<MonitorPlugin*>(plugin)) {
            monitor->bindInput(nullptr, live);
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
