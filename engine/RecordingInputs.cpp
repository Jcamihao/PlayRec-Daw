#include "engine/RecordingInputs.h"

#include "engine/Tracks.h"

#include <algorithm>
#include <iostream>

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

Status connect(tracktion::InputDeviceInstance& input, tracktion::Track& track)
{
    const auto target = input.setTarget(track.itemID, false, nullptr);
    if (!target) {
        return Error{toUtf8(target.error())};
    }
    input.setRecordingEnabled(track.itemID, true);
    return success();
}

// Instância cujo dispositivo tem esse nome (comparação sem maiúsculas/minúsculas).
tracktion::InputDeviceInstance* findInput(const Instances& inputs, const juce::String& name)
{
    for (auto* input : inputs) {
        if ((isWaveInput(*input) || isMidiInput(*input))
            && input->getInputDevice().getName().equalsIgnoreCase(name)) {
            return input;
        }
    }
    return nullptr;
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
// O que a faixa armada pede: a entrada dela, ou a padrão sem escolha. Erro se a escolhida sumiu.
Status connectArmedAudioTrack(tracktion::Edit& edit, const Instances& inputs,
                              tracktion::AudioTrack& track,
                              tracktion::InputDeviceInstance*& defaultWave)
{
    const auto desired = inputOf(track);
    tracktion::InputDeviceInstance* input = nullptr;
    if (desired) {
        input = findInput(inputs, toJuceString(*desired));
        if (input == nullptr || !isWaveInput(*input)) {
            return Error{"a faixa \"" + toUtf8(track.getName()) + "\" não encontrou a entrada \"" + *desired + "\""};
        }
    } else {
        if (defaultWave == nullptr) {
            defaultWave = chooseWaveInput(edit.engine, inputs);
        }
        input = defaultWave;
    }
    if (input == nullptr) {
        return success();  // sem entrada padrão: checkArmedTracksHaveInput avisa na hora do rec
    }
    return connect(*input, track);
}

Status connectArmedMidiTrack(tracktion::Edit& edit, const Instances& inputs, tracktion::AudioTrack& track)
{
    const auto desired = inputOf(track);
    if (desired) {
        auto* input = findInput(inputs, toJuceString(*desired));
        if (input == nullptr || !isMidiInput(*input)) {
            return Error{"a faixa \"" + toUtf8(track.getName()) + "\" não encontrou a entrada MIDI \"" + *desired + "\""};
        }
        recordMidiAsNewClips(input->getInputDevice());
        return connect(*input, track);
    }
    for (auto* input : inputs) {
        if (!isMidiInput(*input)) {
            continue;
        }
        recordMidiAsNewClips(input->getInputDevice());
        const auto connected = connect(*input, track);
        if (!connected.ok()) {
            return connected;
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
    tracktion::InputDeviceInstance* defaultWave = nullptr;
    for (auto* track : tracktion::getAudioTracks(edit)) {
        if (!isArmed(*track)) {
            continue;
        }
        const auto connected = kindOf(*track) == TrackKind::midi
                                   ? connectArmedMidiTrack(edit, inputs, *track)
                                   : connectArmedAudioTrack(edit, inputs, *track, defaultWave);
        if (!connected.ok()) {
            return connected;
        }
    }
    return success();
}

bool inputDeviceExists(tracktion::Engine& engine, const std::string& name, bool midi)
{
    auto& manager = engine.getDeviceManager();
    manager.dispatchPendingUpdates();
    const auto target = toJuceString(name);
    if (midi) {
        for (const auto& device : manager.getMidiInDevices()) {
            if (device->getName().equalsIgnoreCase(target)) {
                return true;
            }
        }
        return false;
    }
    for (const auto* device : manager.getWaveInputDevices()) {
        std::cerr << "wavein: [" << toUtf8(device->getName()) << "] enabled=" << device->isEnabled() << '\n';  // PROBE temporário
        if (device->getName().equalsIgnoreCase(target)) {
            return true;
        }
    }
    return false;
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
