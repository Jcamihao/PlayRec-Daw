#include "engine/RecordingInputs.h"

#include "engine/Tracks.h"
#include "engine/TracktionMonitor.h"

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

// Canais do dispositivo de entrada do motor, na ordem em que o áudio chega (0, 1...).
bool covers(const tracktion::WaveInputDevice& device, InputChoice choice)
{
    const auto& channels = device.getChannels();
    return static_cast<int>(channels.size()) == (choice.stereo ? 2 : 1) && channels.front().indexInDevice == choice.first;
}

tracktion::InputDeviceInstance* findWaveInput(tracktion::Engine& engine, const Instances& inputs,
                                              const std::string& desired)
{
    const auto choice = parseInput(desired, inputChannelNames(engine));
    if (!choice) {
        return nullptr;
    }
    for (auto* input : inputs) {
        auto* wave = dynamic_cast<tracktion::WaveInputDevice*>(&input->getInputDevice());
        if (wave != nullptr && isWaveInput(*input) && covers(*wave, *choice)) {
            return input;
        }
    }
    return nullptr;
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
        input = findWaveInput(edit.engine, inputs, *desired);
        if (input == nullptr) {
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

tracktion::InputDeviceInstance* waveInputFor(tracktion::Engine& engine, const Instances& inputs,
                                             const tracktion::Track& track)
{
    const auto desired = inputOf(track);
    if (!desired) {
        return chooseWaveInput(engine, inputs);
    }
    return findWaveInput(engine, inputs, *desired);
}

std::vector<std::string> inputChannelNames(tracktion::Engine& engine)
{
    std::vector<std::string> names;
    auto* device = engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
    if (device == nullptr) {
        // Testes sem placa (--sem-audio): DAW_SIM_INPUTS=32 finge uma mesa de 32 canais.
        const int simulated = juce::SystemStats::getEnvironmentVariable("DAW_SIM_INPUTS", {}).getIntValue();
        for (int i = 1; i <= std::min(simulated, 256); ++i) {
            names.push_back("Simulado " + std::to_string(i));
        }
    } else {
        const auto all = device->getInputChannelNames();
        const auto active = device->getActiveInputChannels();  // o áudio só traz os canais abertos
        for (int i = 0; i < all.size(); ++i) {
            if (active[i]) {
                names.push_back(toUtf8(all[i]));
            }
        }
    }
    return names;
}

void applyInputPairs(tracktion::Edit& edit)
{
    if (edit.getTransport().isRecording()) {
        return;
    }
    const auto names = inputChannelNames(edit.engine);
    std::vector<bool> stereo(names.size() / 2, false);
    for (auto* track : tracktion::getAudioTracks(edit)) {
        const auto desired = inputOf(*track);
        if (!desired || kindOf(*track) == TrackKind::midi) {
            continue;
        }
        if (const auto choice = parseInput(*desired, names); choice && choice->stereo) {
            stereo[static_cast<std::size_t>(choice->first / 2)] = true;
        }
    }
    auto& manager = edit.engine.getDeviceManager();
    manager.dispatchPendingUpdates();
    for (std::size_t pair = 0; pair < stereo.size(); ++pair) {
        manager.setDeviceInChannelStereo(static_cast<int>(pair) * 2, stereo[pair]);
    }
    manager.dispatchPendingUpdates();  // recria os dispositivos de entrada já
}

Status connectArmedInputs(tracktion::Edit& edit)
{
    if (edit.getTransport().isRecording()) {
        return success();
    }
    applyInputPairs(edit);
    disableWaveMonitoring(edit.engine);  // depois: dispositivo recriado nasce com o monitor automático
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

std::vector<std::string> inputDeviceNames(tracktion::Engine& engine, bool midi)
{
    auto& manager = engine.getDeviceManager();
    manager.dispatchPendingUpdates();
    std::vector<std::string> names;
    if (midi) {
        for (const auto& device : manager.getMidiInDevices()) {
            names.push_back(toUtf8(device->getName()));
        }
        return names;
    }
    for (const auto& channel : inputChannelsOf(inputChannelNames(engine))) {
        names.push_back(channel.key);
    }
    return names;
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
