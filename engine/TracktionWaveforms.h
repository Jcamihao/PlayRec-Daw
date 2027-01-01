#pragma once

#include "core/ports/IWaveforms.h"
#include "engine/EngineContext.h"

#include <map>
#include <memory>

namespace daw {
class TracktionWaveforms : public IWaveforms {
public:
    explicit TracktionWaveforms(EngineContext& context);
    ~TracktionWaveforms() override;

    std::optional<std::vector<WavePeak>> peaks(Id clip, double from, double to, int columns) override;
    std::int64_t revision() const override;

private:
    struct Entry {
        std::unique_ptr<juce::AudioThumbnail> thumbnail;
        juce::Time modified;
    };
    juce::AudioThumbnail* thumbnailFor(const juce::File& file);

    EngineContext& context_;
    juce::AudioThumbnailCache cache_{64};  // antes das entradas: elas dependem dele
    std::map<juce::String, Entry> entries_;
};
}  // namespace daw
