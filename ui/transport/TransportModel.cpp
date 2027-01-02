#include "ui/transport/TransportModel.h"

#include "engine/Backend.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
constexpr int kBeatsPerBar = 4;
}  // namespace

TransportView readTransportView(Backend& backend)
{
    TransportView view;
    const auto path = backend.project().path();
    view.projectOpen = path.ok();
    if (view.projectOpen) {
        view.projectName = juce::String{path.value().stem().c_str()};
        view.unsaved = backend.project().hasUnsavedChanges();
    }
    if (const auto state = backend.transport().state(); state.ok()) {
        view.state = state.value();
    }
    if (const auto tempo = backend.transport().tempo(); tempo.ok()) {
        view.tempoKnown = true;
        view.tempo = tempo.value().value();
    }
    if (const auto loop = backend.transport().loop(); loop.ok()) {
        view.loopKnown = true;
        view.loop = loop.value();
    }
    if (const auto metronome = backend.transport().metronome(); metronome.ok()) {
        view.metronome = metronome.value();
    }
    if (const auto countIn = backend.transport().countIn(); countIn.ok()) {
        view.countIn = countIn.value();
    }
    if (const auto quantisation = backend.session().quantisation(); quantisation.ok()) {
        view.quantisation = quantisation.value();
    }
    if (const auto beats = backend.transport().beats(); beats.ok()) {
        view.beats = std::max(0.0, beats.value().value);  // contagem deixa a posição negativa
    }
    if (const auto position = backend.transport().position(); position.ok()) {
        view.seconds = std::max(0.0, position.value().value);
    }
    if (const auto canUndo = backend.history().canUndo(); canUndo.ok()) {
        view.canUndo = canUndo.value();
    }
    if (const auto canRedo = backend.history().canRedo(); canRedo.ok()) {
        view.canRedo = canRedo.value();
    }
    const auto device = backend.devices().status();
    view.sampleRate = device.sampleRate;
    view.hasInput = !device.input.empty();
    view.cpu = std::clamp(device.cpu, 0.0, 1.0);
    return view;
}

juce::String quantisationLabel(Quantisation quantisation)
{
    switch (quantisation) {
        case Quantisation::none: return "Nenhuma";
        case Quantisation::beat: return "Tempo";
        case Quantisation::twoBars: return "2 compassos";
        case Quantisation::fourBars: return "4 compassos";
        case Quantisation::bar: break;
    }
    return "Compasso";
}

juce::String formatPosition(double beats)
{
    const auto whole = std::floor(beats);
    const int bar = static_cast<int>(whole / kBeatsPerBar) + 1;
    const int beat = static_cast<int>(whole) % kBeatsPerBar + 1;
    const int tick = static_cast<int>((beats - whole) * 4.0) + 1;
    return juce::String::formatted("%d.%d.%d", bar, beat, tick);
}

juce::String formatDuration(double beats)
{
    const auto whole = std::floor(beats);
    const int bars = static_cast<int>(whole / kBeatsPerBar);
    const int beat = static_cast<int>(whole) % kBeatsPerBar;
    const int tick = static_cast<int>((beats - whole) * 4.0);
    return juce::String::formatted("%d.%d.%d", bars, beat, tick);
}

juce::String formatClock(double seconds)
{
    const auto totalMs = static_cast<int>(std::lround(seconds * 1000.0));
    return juce::String::formatted("%d:%02d.%03d", totalMs / 60000, (totalMs % 60000) / 1000, totalMs % 1000);
}
}  // namespace daw::ui
