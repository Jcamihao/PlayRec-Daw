#pragma once

#include <algorithm>
#include <cmath>

namespace daw {
// Gate de ruído mono: fecha quando o sinal fica abaixo do limiar. Limiar em -79,5 dB ou menos = desligado.
// Ataque 1 ms, segura 50 ms e soltura 150 ms (os padrões do Gate no design).
class NoiseGate {
public:
    static constexpr double kOffDb = -79.5;

    void prepare(double sampleRate)
    {
        attack_ = coefficient(0.001, sampleRate);
        release_ = coefficient(0.150, sampleRate);
        decay_ = coefficient(0.010, sampleRate);
        holdSamples_ = static_cast<int>(0.050 * sampleRate);
        reset();
    }

    void reset()
    {
        envelope_ = 0.0f;
        gain_ = 1.0f;
        hold_ = 0;
    }

    void process(float* data, int n, double thresholdDb)
    {
        if (thresholdDb <= kOffDb) {
            reset();
            return;
        }
        const float threshold = static_cast<float>(std::pow(10.0, thresholdDb / 20.0));
        for (int i = 0; i < n; ++i) {
            envelope_ = std::max(std::abs(data[i]), envelope_ * (1.0f - decay_));
            if (envelope_ >= threshold) {
                hold_ = holdSamples_;
            } else if (hold_ > 0) {
                --hold_;
            }
            const float target = hold_ > 0 ? 1.0f : 0.0f;
            gain_ += (target - gain_) * (target > gain_ ? attack_ : release_);
            data[i] *= gain_;
        }
    }

private:
    static float coefficient(double seconds, double sampleRate)
    {
        return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
    }

    float attack_ = 1.0f, release_ = 1.0f, decay_ = 1.0f, envelope_ = 0.0f, gain_ = 1.0f;
    int holdSamples_ = 0, hold_ = 0;
};
}  // namespace daw
