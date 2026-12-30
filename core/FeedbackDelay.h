#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace daw {
// Delay com realimentação e um passa-baixas de 12 dB/oitava dentro dela: o primeiro eco sai inteiro e cada
// repetição perde mais agudos. prepare aloca (thread de mensagens); process não aloca nem trava.
class FeedbackDelay {
public:
    static constexpr int maxChannels = 2;
    static constexpr double filterOffHz = 19999.0;  // daqui para cima o filtro fica fora do caminho

    void prepare(double sampleRate, double maxSeconds)
    {
        sampleRate_ = sampleRate;
        const auto size = static_cast<std::size_t>(std::max(0.0, sampleRate * maxSeconds)) + 1;
        for (auto& channel : channels_) {
            channel.ring.assign(size, 0.0f);
        }
        cutoff_ = 0.0;
        reset();
    }

    void reset()
    {
        for (auto& channel : channels_) {
            std::fill(channel.ring.begin(), channel.ring.end(), 0.0f);
            channel.z1 = channel.z2 = 0.0f;
        }
        write_ = 0;
    }

    // data recebe dry * entrada + wet * eco. delaySamples é limitado a [1, o reservado em prepare].
    void process(float* const* data, int channels, int n, int delaySamples, float feedback, float dry, float wet,
                 double cutoffHz)
    {
        const auto size = channels_[0].ring.size();
        if (size < 2) {
            return;
        }
        const auto delay = static_cast<std::size_t>(std::clamp(delaySamples, 1, static_cast<int>(size) - 1));
        const bool filtered = cutoffHz < filterOffHz && cutoffHz < 0.45 * sampleRate_;
        if (filtered && cutoffHz != cutoff_) {
            update(cutoffHz);
        }
        const int used = std::min(channels, maxChannels);
        for (int i = 0; i < n; ++i) {
            const std::size_t read = (write_ + size - delay) % size;
            for (int c = 0; c < used; ++c) {
                auto& channel = channels_[c];
                const float in = std::isfinite(data[c][i]) ? data[c][i] : 0.0f;  // NaN ficaria no anel para sempre
                const float echo = channel.ring[read];
                float back = echo;
                if (filtered) {
                    back = b0_ * echo + channel.z1;
                    channel.z1 = b1_ * echo - a1_ * back + channel.z2;
                    channel.z2 = b0_ * echo - a2_ * back;
                }
                channel.ring[write_] = in + back * feedback;
                data[c][i] = dry * in + wet * echo;
            }
            write_ = (write_ + 1) % size;
        }
    }

private:
    // Passa-baixas Butterworth de 2ª ordem (biquad RBJ, Q = 0,707); b2 é igual a b0.
    void update(double cutoffHz)
    {
        cutoff_ = cutoffHz;
        const double w = 2.0 * 3.14159265358979323846 * std::max(20.0, cutoffHz) / sampleRate_;
        const double alpha = std::sin(w) / std::sqrt(2.0);
        const double a0 = 1.0 + alpha;
        b0_ = static_cast<float>((1.0 - std::cos(w)) / 2.0 / a0);
        b1_ = static_cast<float>((1.0 - std::cos(w)) / a0);
        a1_ = static_cast<float>(-2.0 * std::cos(w) / a0);
        a2_ = static_cast<float>((1.0 - alpha) / a0);
    }

    struct Channel {
        std::vector<float> ring;
        float z1 = 0.0f, z2 = 0.0f;
    };
    Channel channels_[maxChannels];
    std::size_t write_ = 0;
    double sampleRate_ = 44100.0, cutoff_ = 0.0;
    float b0_ = 1.0f, b1_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f;
};
}  // namespace daw
