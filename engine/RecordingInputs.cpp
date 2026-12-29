#include "engine/RecordingInputs.h"

#include "engine/Tracks.h"

#include <algorithm>

namespace daw {
namespace {
using Instances = juce::Array<tracktion::InputDeviceInstance*>;

bool isWaveInput(tracktion::InputDeviceInstance& input)
{
    return input.getInputDevice().getDeviceType() == tracktion::InputDevice::waveDevice;
}

bool isMidiInput(tracktion::InputDeviceInstance& input)
{
    return input.getInputDevice().getDeviceType() == tracktion::InputDevice::physicalMidiDevice;
}

// A UMC2 é monitorada pelo Direct Monitor da própria placa.
void disableAudioMonitoring(tracktion::Engine& engine)
{
    for (auto* device : engine.getDeviceManager().getWaveInputDevices()) {
        device->setMonitorMode(tracktion::InputDevice::MonitorMode::off);
    }
}

// O padrão do motor junta a gravação MIDI no clipe antigo; separada, ela vira take e o antigo é preservado.
void recordMidiAsNewClips(tracktion::InputDevice& device)
{
    struct Access : tracktion::MidiInputDevice {
        using MidiInputDevice::mergeRecordings;
        using MidiInputDevice::replaceExistingClips;
    };
    auto& midi = static_cast<tracktion::MidiInputDevice&>(device);
    midi.*(&Access::mergeRecordings) = false;
    midi.*(&Access::replaceExistingClips) = false;
}

// A entrada padrão ou, sem ela, a primeira ativa: várias na mesma faixa sobreporiam clipes.
tracktion::InputDeviceInstance* chooseWaveInput(tracktion::Engine& engine, const Instances& inputs)
{
    const tracktion::InputDevice* preferred = engine.getDeviceManager().getDefaultWaveInDevice();
    tracktion::InputDeviceInstance* first = nullptr;
    for (auto* input : inputs) {
        if (!isWaveInput(*input)) {
            continue;
        }
        if (&input->getInputDevice() == preferred) {
            return input;
        }
        if (first == nullptr) {
            first = input;
        }
    }
    return first;
}

Status connect(tracktion::InputDeviceInstance& input, tracktion::Edit& edit, TrackKind kind)
{
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (!isArmed(*track) || kindOf(*track) != kind) {
            continue;
        }
        const auto target = input.setTarget(track->itemID, false, nullptr);
        if (!target) {
            return Error{toUtf8(target.error())};
        }
        input.setRecordingEnabled(track->itemID, true);
    }
    return success();
}

Status disconnectAll(const Instances& inputs)
{
    for (auto* input : inputs) {
        if (!isWaveInput(*input) && !isMidiInput(*input)) {
            continue;
        }
        const auto cleared = tracktion::clearFromTargets(*input, nullptr);
        if (cleared.failed()) {
            return Error{toUtf8(cleared.getErrorMessage())};
        }
    }
    return success();
}
}  // namespace

Status connectArmedInputs(tracktion::Edit& edit)
{
    if (edit.getTransport().isRecording()) {
        return success();
    }
    disableAudioMonitoring(edit.engine);
    // As instâncias de entrada só existem com o contexto de reprodução alocado.
    edit.getTransport().ensureContextAllocated();
    const auto inputs = edit.getAllInputDevices();

    const auto cleared = disconnectAll(inputs);
    if (!cleared.ok()) {
        return cleared;
    }
    if (auto* wave = chooseWaveInput(edit.engine, inputs)) {
        const auto connected = connect(*wave, edit, TrackKind::audio);
        if (!connected.ok()) {
            return connected;
        }
    }
    for (auto* input : inputs) {
        if (isMidiInput(*input)) {
            recordMidiAsNewClips(input->getInputDevice());
            const auto connected = connect(*input, edit, TrackKind::midi);
            if (!connected.ok()) {
                return connected;
            }
        }
    }
    return success();
}

Status checkArmedTracksHaveInput(tracktion::Edit& edit)
{
    const auto inputs = edit.getAllInputDevices();
    bool anyArmed = false;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (!isArmed(*track)) {
            continue;
        }
        anyArmed = true;
        const bool connected = std::any_of(inputs.begin(), inputs.end(), [track](auto* input) {
            return input->isRecordingActive(track->itemID);
        });
        if (!connected) {
            const std::string command = kindOf(*track) == TrackKind::midi ? "midiin" : "in";
            return Error{"faixa armada \"" + toUtf8(track->getName()) + "\" sem dispositivo de entrada; use " + command};
        }
    }
    if (!anyArmed) {
        return Error{"nenhuma faixa armada"};
    }
    return success();
}
}  // namespace daw
