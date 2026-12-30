#pragma once

#include "core/MonitorGate.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <utility>

// Passagem da entrada da faixa até o plugin de monitor. Só header, sem Tracktion, para o teste g++.
// Sem alocação e sem lock: usado na thread de áudio.
namespace daw {
// Último bloco da entrada e quanto dele já foi somado. O consumidor da entrada escreve no mesmo
// callback de áudio em que o grafo roda, antes dele (DeviceManager::audioDeviceIOCallbackInternal:
// consumeNextAudioBlock e depois fillNextNodeBlock). O plugin soma o bloco atual: sem bloco extra
// de latência. Se o grafo não lê um bloco, o próximo o substitui: a fila não cresce.
// Consumidor e grafo rodam em sequência na mesma chamada de áudio, sem acesso concorrente.
class MonitorBlock {
public:
    static constexpr int maxFrames = 4096;
    static constexpr int maxChannels = 2;

    // Copia o bloco do dispositivo. Acima de maxFrames corta (limite registrado no HANDOFF).
    template <class View>
    void store(const View& input) noexcept
    {
        channels_ = std::clamp(static_cast<int>(input.getNumChannels()), 0, maxChannels);
        frames_ = std::clamp(static_cast<int>(input.getNumFrames()), 0, maxFrames);
        for (int c = 0; c < channels_; ++c) {
            for (int f = 0; f < frames_; ++f) {
                data_[c][f] = input.getSample(c, f);
            }
        }
        readOffset_ = 0;
    }

    // Soma (add) no destino o que resta do bloco, até numFrames. Mono vai para todos os canais de saída;
    // estéreo, L com L e R com R. Com audible = false o trecho é consumido e nada é somado.
    void mix(float* const* dest, int destChannels, int numFrames, bool audible) noexcept
    {
        const int count = std::clamp(frames_ - readOffset_, 0, numFrames);
        if (audible && channels_ > 0) {
            for (int d = 0; d < destChannels; ++d) {
                const int source = channels_ == 1 ? 0 : std::min(d, channels_ - 1);
                for (int f = 0; f < count; ++f) {
                    dest[d][f] += data_[source][readOffset_ + f];
                }
            }
        }
        readOffset_ += count;
    }

private:
    std::array<std::array<float, maxFrames>, maxChannels> data_{};
    int channels_ = 0;
    int frames_ = 0;
    int readOffset_ = 0;
};

// Trechos de áudio da faixa, lidos pela thread de áudio. A thread de mensagens publica só quando o
// projeto muda; três cópias, a publicada troca por índice atômico. Leitura sem lock.
// Limite: duas publicações dentro do mesmo bloco podem sobrescrever a cópia que a leitura usa
// (raro: só em edição rápida; o efeito é uma decisão de monitor errada num bloco).
class MonitorSpans {
public:
    static constexpr std::size_t capacity = 256;

    // Thread de mensagens.
    void publish(const AudioSpan* spans, std::size_t count) noexcept
    {
        const auto next = (published_.load(std::memory_order_relaxed) + 1) % copies_.size();
        const auto total = std::min(count, capacity);
        for (std::size_t i = 0; i < total; ++i) {
            copies_[next].items[i] = spans[i];
        }
        copies_[next].count = total;
        published_.store(next, std::memory_order_release);
    }

    // Thread de áudio.
    std::pair<const AudioSpan*, std::size_t> current() const noexcept
    {
        const auto& copy = copies_[published_.load(std::memory_order_acquire)];
        return {copy.items.data(), copy.count};
    }

private:
    struct Copy {
        std::array<AudioSpan, capacity> items{};
        std::size_t count = 0;
    };
    std::array<Copy, 3> copies_{};
    std::atomic<std::size_t> published_{0};
};
}  // namespace daw
