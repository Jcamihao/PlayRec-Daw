#include "engine/MonitorPlugin.h"

#include <algorithm>

namespace daw {
namespace {
constexpr int maxOutputChannels = 16;

juce::Array<tracktion::InputDeviceInstance*> liveInputsOf(tracktion::Edit& edit)
{
    if (auto* context = edit.getCurrentPlaybackContext()) {
        return context->getAllInputs();
    }
    return {};
}
}  // namespace

const char* MonitorPlugin::xmlTypeName = "dawMonitor";

MonitorPlugin::MonitorPlugin(tracktion::PluginCreationInfo info) : Plugin(info), owner_(&info.edit) {}

MonitorPlugin::~MonitorPlugin()
{
    if (bound_ != nullptr) {
        bindInput(nullptr, liveInputsOf(*owner_));
    }
}

juce::String MonitorPlugin::getName() const { return juce::String(getPluginName()); }

juce::String MonitorPlugin::getPluginType() { return xmlTypeName; }

void MonitorPlugin::initialise(const tracktion::PluginInitialisationInfo&) {}

void MonitorPlugin::deinitialise() {}

void MonitorPlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    // Export nunca contém a entrada ao vivo.
    if (fc.isRendering || fc.destBuffer == nullptr || fc.bufferNumSamples <= 0) {
        return;
    }
    const auto [spanData, spanCount] = spans_.current();
    const auto mode = static_cast<MonitorMode>(mode_.load(std::memory_order_relaxed));
    const auto position = fc.editTime.getStart().inSeconds();
    const bool audible = monitorAudible(mode, fc.isPlaying, isOverAudio(position, spanData, spanCount));

    const int channels = std::min(fc.destBuffer->getNumChannels(), maxOutputChannels);
    float* out[maxOutputChannels];
    for (int c = 0; c < channels; ++c) {
        out[c] = fc.destBuffer->getWritePointer(c) + fc.bufferStartSample;
    }
    tap_.block.mix(out, channels, fc.bufferNumSamples, audible);
}

void MonitorPlugin::setMode(MonitorMode mode) noexcept
{
    mode_.store(static_cast<int>(mode), std::memory_order_relaxed);
}

void MonitorPlugin::setSpans(const std::vector<AudioSpan>& spans)
{
    const bool same = spans.size() == lastSpans_.size() &&
                      std::equal(spans.begin(), spans.end(), lastSpans_.begin(),
                                 [](const AudioSpan& a, const AudioSpan& b) {
                                     return a.start == b.start && a.end == b.end;
                                 });
    if (same) {
        return;
    }
    lastSpans_ = spans;
    spans_.publish(spans.data(), spans.size());
}

void MonitorPlugin::bindInput(tracktion::InputDeviceInstance* input,
                              const juce::Array<tracktion::InputDeviceInstance*>& live)
{
    // Instância que sumiu do contexto pode ter sido liberada: não toca nela.
    if (bound_ != nullptr && bound_ != input && live.contains(bound_)) {
        bound_->removeConsumer(&tap_);
    }
    bound_ = input;
    if (bound_ != nullptr) {
        bound_->addConsumer(&tap_);  // idempotente: addIfNotAlreadyThere
    }
}
}  // namespace daw
