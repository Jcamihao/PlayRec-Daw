#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace daw {
// Reamostrador em fluxo (cúbico de Catmull-Rom), sem alocar depois de init.
// ponytail: sem filtro anti-aliasing; acima de 24 kHz a guitarra quase não tem sinal. Trocar por sinc se precisar.
class Resampler {
public:
    // step = amostras de entrada por amostra de saída.
    void init(double step, std::size_t capacity)
    {
        step_ = step;
        buffer_.assign(capacity + 4, 0.0f);
        reset();
    }

    void reset()
    {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        size_ = 1;  // uma amostra de histórico antes da primeira
        position_ = 1.0;
    }

    void push(const float* data, int n)
    {
        const auto count = std::min(static_cast<std::size_t>(n), buffer_.size() - size_);
        std::copy(data, data + count, buffer_.begin() + static_cast<std::ptrdiff_t>(size_));
        size_ += count;
    }

    // Produz até n amostras com o que já entrou; devolve quantas.
    int pull(float* out, int n)
    {
        int made = 0;
        while (made < n) {
            const auto i = static_cast<std::size_t>(position_);
            if (i + 2 >= size_) {
                break;
            }
            const float t = static_cast<float>(position_ - static_cast<double>(i));
            const float a = buffer_[i - 1], b = buffer_[i], c = buffer_[i + 1], d = buffer_[i + 2];
            out[made++] = b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
            position_ += step_;
        }
        // Guarda só o que ainda é lido (a amostra anterior à posição).
        const auto drop = std::min(static_cast<std::size_t>(position_) - 1, size_);
        std::copy(buffer_.begin() + static_cast<std::ptrdiff_t>(drop), buffer_.begin() + static_cast<std::ptrdiff_t>(size_),
                  buffer_.begin());
        size_ -= drop;
        position_ -= static_cast<double>(drop);
        return made;
    }

private:
    std::vector<float> buffer_;
    std::size_t size_ = 0;
    double position_ = 1.0;
    double step_ = 1.0;
};

// Roda um processamento mono numa taxa (inner) dentro de um fluxo em outra (outer): ida, função, volta.
class RateBridge {
public:
    static constexpr int kPrefill = 8;  // folga da volta, em amostras da taxa interna

    // maxBlock = maior bloco externo por chamada de process. init aloca; process não.
    void init(double outerRate, double innerRate, int maxBlock)
    {
        outer_ = outerRate;
        inner_ = innerRate;
        same_ = std::abs(outerRate - innerRate) < 0.5;
        maxBlock_ = maxBlock;
        innerMax_ = same_ ? maxBlock : static_cast<int>(std::ceil(maxBlock * innerRate / outerRate)) + 8;
        down_.init(outerRate / innerRate, static_cast<std::size_t>(maxBlock) + 16);
        up_.init(innerRate / outerRate, static_cast<std::size_t>(innerMax_) + kPrefill + 16);
        work_.assign(static_cast<std::size_t>(innerMax_), 0.0f);
        reset();
    }

    void reset()
    {
        down_.reset();
        up_.reset();
        const float zeros[kPrefill] = {};
        up_.push(zeros, kPrefill);
    }

    int maxInnerBlock() const { return innerMax_; }
    // Atraso em segundos (0 sem conversão).
    double latencySeconds() const { return same_ ? 0.0 : (kPrefill + 2) / inner_ + 2 / outer_; }

    // Processa n <= maxBlock amostras no lugar; fn(float*, int) recebe o bloco na taxa interna.
    template <class Fn>
    void process(float* data, int n, Fn&& fn)
    {
        n = std::min(n, maxBlock_);
        if (same_) {
            fn(data, n);
            return;
        }
        down_.push(data, n);
        const int m = down_.pull(work_.data(), innerMax_);
        if (m > 0) {
            fn(work_.data(), m);
        }
        up_.push(work_.data(), m);
        const int made = up_.pull(data, n);
        if (made < n) {  // não deve acontecer com a folga; silêncio no começo se acontecer
            std::copy_backward(data, data + made, data + n);
            std::fill(data, data + (n - made), 0.0f);
        }
    }

private:
    Resampler down_, up_;
    std::vector<float> work_;
    double outer_ = 48000.0, inner_ = 48000.0;
    int maxBlock_ = 0, innerMax_ = 0;
    bool same_ = true;
};
}  // namespace daw
