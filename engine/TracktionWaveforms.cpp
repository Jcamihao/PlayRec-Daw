#include "engine/TracktionWaveforms.h"

#include "core/WaveMap.h"
#include "engine/Clips.h"

#include <algorithm>

namespace daw {
namespace {
constexpr int samplesPerPeak = 512;
}  // namespace

TracktionWaveforms::TracktionWaveforms(EngineContext& context) : context_(context) {}

TracktionWaveforms::~TracktionWaveforms() = default;

// Só o cabeçalho do arquivo é lido aqui; os picos vêm da thread do cache.
juce::AudioThumbnail* TracktionWaveforms::thumbnailFor(const juce::File& file)
{
    const auto modified = file.getLastModificationTime();
    auto& entry = entries_[file.getFullPathName()];
    if (entry.thumbnail == nullptr || entry.modified != modified) {
        entry.modified = modified;
        entry.thumbnail = std::make_unique<juce::AudioThumbnail>(
            samplesPerPeak, context_.engine().getAudioFileFormatManager().readFormatManager, cache_);
        entry.thumbnail->setSource(new juce::FileInputSource(file, true));
    }
    return entry.thumbnail->getTotalLength() > 0.0 ? entry.thumbnail.get() : nullptr;
}

std::optional<std::vector<WavePeak>> TracktionWaveforms::peaks(Id clipId, double from, double to, int columns)
{
    std::optional<std::vector<WavePeak>> result;
    context_.withEdit([&](tracktion::Edit& edit) {
        auto* clip = dynamic_cast<tracktion::AudioClipBase*>(findClip(edit, clipId));
        if (clip == nullptr || columns <= 0) {
            return success();
        }
        auto* thumbnail = thumbnailFor(clip->getCurrentSourceFile());
        if (thumbnail == nullptr) {
            return success();
        }
        ClipSource source;
        source.length = clip->getPosition().time.getLength().inSeconds();
        source.offset = clip->getPosition().offset.inSeconds();
        source.speed = clip->getSpeedRatio();
        if (clip->isLooping()) {
            source.loopStart = clip->getLoopStart().inSeconds();
            source.loopLength = clip->getLoopLength().inSeconds();
        }
        auto& out = result.emplace(static_cast<std::size_t>(columns));
        const double step = (to - from) * source.length / columns;
        for (int i = 0; i < columns; ++i) {
            const double t = from * source.length + i * step;
            const auto [first, last] = sourceSpan(source, t, t + step);
            float low = 0.0f, high = 0.0f;
            for (int channel = 0; channel < thumbnail->getNumChannels(); ++channel) {
                float min = 0.0f, max = 0.0f;
                thumbnail->getApproximateMinMax(first, last, channel, min, max);
                low = std::min(low, min);
                high = std::max(high, max);
            }
            out[static_cast<std::size_t>(i)] = {low, high};
        }
        return success();
    });
    return result;
}

std::int64_t TracktionWaveforms::revision() const
{
    std::int64_t total = 0;
    for (const auto& [path, entry] : entries_) {
        total += entry.thumbnail->getNumSamplesFinished() + 1;
    }
    return total;
}
}  // namespace daw
