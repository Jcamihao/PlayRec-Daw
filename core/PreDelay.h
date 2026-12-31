#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace daw {
// Atraso de até maxSeconds antes do reverb. prepare aloca (thread de mensagens); process não aloca nem trava.
// Mudar o atraso funde o toque antigo com o novo em fadeSamples amostras, sem estalo nem mudança de altura.
class PreDelay {
public:
    static constexpr int fadeSamples = 512;
    static constexpr int maxChannels = 2;

    void prepare(double sampleRate, double maxSeconds)
    {
        const auto size = static_cast<std::size_t>(std::max(0.0, sampleRate * maxSeconds)) + 1;
        for (auto& ring : rings_) {
            ring.assign(size, 0.0f);
        }
        reset();
    }

    void reset()
    {
        for (auto& ring : rings_) {
            std::fill(ring.begin(), ring.end(), 0.0f);
        }
        write_ = 0;
        fade_ = 0;
        primed_ = false;
    }

    // Atrasa data no lugar. delaySamples é limitado ao que prepare reservou; 0 deixa o áudio igual.
    void process(float* const* data, int channels, int n, int delaySamples)
    {
        const auto size = rings_[0].size();
        if (size == 0) {
            return;
        }
        const int wanted = std::clamp(delaySamples, 0, static_cast<int>(size) - 1);
        if (!primed_) {
            delay_ = next_ = wanted;
            primed_ = true;
        }
        const int used = std::min(channels, maxChannels);
        for (int i = 0; i < n; ++i) {
            if (fade_ == 0 && wanted != delay_) {
                next_ = wanted;
                fade_ = fadeSamples;
            }
            const float mix = fade_ > 0 ? 1.0f - static_cast<float>(fade_) / fadeSamples : 0.0f;
            for (int c = 0; c < used; ++c) {
                auto& ring = rings_[static_cast<std::size_t>(c)];
                ring[write_] = data[c][i];
                const float old = ring[(write_ + size - static_cast<std::size_t>(delay_)) % size];
                const float fresh = ring[(write_ + size - static_cast<std::size_t>(next_)) % size];
                data[c][i] = old + (fresh - old) * mix;
            }
            write_ = (write_ + 1) % size;
            if (fade_ > 0 && --fade_ == 0) {
                delay_ = next_;
            }
        }
    }

private:
    std::array<std::vector<float>, maxChannels> rings_;
    std::size_t write_ = 0;
    int delay_ = 0, next_ = 0, fade_ = 0;
    bool primed_ = false;
};
}  // namespace daw
