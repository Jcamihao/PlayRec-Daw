#pragma once

#include <algorithm>
#include <cmath>

namespace daw {
// Gate de ruído: fecha quando o sinal fica abaixo do limiar. Limiar em -79,5 dB ou menos = desligado.
// Ataque, segura e soltura começam em 1, 50 e 150 ms (os padrões do Gate no design).
class NoiseGate {
public:
    static constexpr double kOffDb = -79.5;

    void prepare(double sampleRate)
    {
        rate_ = sampleRate;
        decay_ = coefficient(0.010, sampleRate);
        setTimes(1.0, 50.0, 150.0);
        reset();
    }

    // Não aloca: pode ser chamado a cada bloco, na thread de áudio.
    void setTimes(double attackMs, double holdMs, double releaseMs)
    {
        attack_ = coefficient(attackMs / 1000.0, rate_);
        release_ = coefficient(releaseMs / 1000.0, rate_);
        holdSamples_ = static_cast<int>(holdMs / 1000.0 * rate_);
    }

    float gain() const { return gain_; }  // 1 aberto, 0 fechado

    void reset()
    {
        envelope_ = 0.0f;
        gain_ = 1.0f;
        hold_ = 0;
    }

    void process(float* data, int n, double thresholdDb)
    {
        float* channels[1] = {data};
        process(channels, 1, n, thresholdDb);
    }

    // Canais ligados: o mais alto abre o gate e todos recebem o mesmo ganho.
    void process(float* const* data, int channels, int n, double thresholdDb)
    {
        if (thresholdDb <= kOffDb) {
            reset();
            return;
        }
        const float threshold = static_cast<float>(std::pow(10.0, thresholdDb / 20.0));
        for (int i = 0; i < n; ++i) {
            float level = 0.0f;
            for (int c = 0; c < channels; ++c) {
                const float x = std::abs(data[c][i]);
                if (std::isfinite(x)) {  // um infinito deixaria o gate aberto para sempre
                    level = std::max(level, x);
                }
            }
            envelope_ = std::max(level, envelope_ * (1.0f - decay_));
            if (envelope_ >= threshold) {
                hold_ = holdSamples_;
            } else if (hold_ > 0) {
                --hold_;
            }
            const float target = hold_ > 0 ? 1.0f : 0.0f;
            gain_ += (target - gain_) * (target > gain_ ? attack_ : release_);
            for (int c = 0; c < channels; ++c) {
                data[c][i] *= gain_;
            }
        }
    }

private:
    static float coefficient(double seconds, double sampleRate)
    {
        return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
    }

    float attack_ = 1.0f, release_ = 1.0f, decay_ = 1.0f, envelope_ = 0.0f, gain_ = 1.0f;
    int holdSamples_ = 0, hold_ = 0;
    double rate_ = 48000.0;
};
}  // namespace daw
