#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

namespace daw {
// Tipo de cada banda: sino, shelf grave, shelf agudo, corta-graves (HPF), corta-agudos (LPF), notch.
enum class BandType { bell = 0, lowShelf = 1, highShelf = 2, lowCut = 3, highCut = 4, notch = 5 };

struct BandSettings {
    bool enabled = true;
    BandType type = BandType::bell;
    double freq = 1000.0;  // Hz, 20 a 20000 (limitado a 0,45 da taxa de amostragem)
    double gainDb = 0.0;   // -12 a +12; só sino e shelves
    double q = 0.707;      // 0,1 a 18; nos cortes vale no trecho de 12 dB/oitava
    int slopeDb = 12;      // 12, 24 ou 48 dB/oitava; só cortes
};

struct Biquad {
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;  // a0 normalizado em 1
};

constexpr std::size_t maxSections = 4;  // corte de 48 dB/oitava = 4 biquads

// Biquads da banda em out. Devolve quantos usar: 0 = sem efeito (desligada ou 0 dB de sino/shelf).
// Cortes de 24 e 48 dB usam as seções Butterworth; o Q só vale no corte de 12 dB.
inline std::size_t designBand(const BandSettings& band, double sampleRate, std::array<Biquad, maxSections>& out)
{
    const double pi = 3.14159265358979323846;
    if (!band.enabled) {
        return 0;
    }
    const bool cut = band.type == BandType::lowCut || band.type == BandType::highCut;
    if (!cut && band.type != BandType::notch && std::fabs(band.gainDb) < 1e-9) {
        return 0;  // sino ou shelf em 0 dB: identidade, não processa
    }
    const double f = std::clamp(band.freq, 1.0, 0.45 * sampleRate);
    const double q = std::clamp(band.q, 0.1, 18.0);
    const double w0 = 2.0 * pi * f / sampleRate;
    const double cs = std::cos(w0);
    const double sn = std::sin(w0);

    if (cut) {
        std::array<double, maxSections> qs{};
        std::size_t count = 1;
        if (band.slopeDb == 24) {
            count = 2;
            qs[0] = 0.5412;
            qs[1] = 1.3066;
        } else if (band.slopeDb == 48) {
            count = 4;
            qs = {0.5098, 0.6013, 0.9001, 2.5629};
        } else {
            qs[0] = q;
        }
        for (std::size_t i = 0; i < count; ++i) {
            const double alpha = sn / (2.0 * qs[i]);
            const double a0 = 1.0 + alpha;
            Biquad& s = out[i];
            if (band.type == BandType::lowCut) {
                s.b0 = (1.0 + cs) / 2.0 / a0;
                s.b1 = -(1.0 + cs) / a0;
            } else {
                s.b0 = (1.0 - cs) / 2.0 / a0;
                s.b1 = (1.0 - cs) / a0;
            }
            s.b2 = s.b0;
            s.a1 = -2.0 * cs / a0;
            s.a2 = (1.0 - alpha) / a0;
        }
        return count;
    }

    const double alpha = sn / (2.0 * q);
    const double A = std::pow(10.0, band.gainDb / 40.0);
    const double rA = std::sqrt(A);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (band.type) {
        case BandType::bell:
            b0 = 1.0 + alpha * A;
            b1 = -2.0 * cs;
            b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;
            a1 = -2.0 * cs;
            a2 = 1.0 - alpha / A;
            break;
        case BandType::notch:
            b0 = 1.0;
            b1 = -2.0 * cs;
            b2 = 1.0;
            a0 = 1.0 + alpha;
            a1 = -2.0 * cs;
            a2 = 1.0 - alpha;
            break;
        case BandType::lowShelf:
            b0 = A * ((A + 1) - (A - 1) * cs + 2 * rA * alpha);
            b1 = 2 * A * ((A - 1) - (A + 1) * cs);
            b2 = A * ((A + 1) - (A - 1) * cs - 2 * rA * alpha);
            a0 = (A + 1) + (A - 1) * cs + 2 * rA * alpha;
            a1 = -2 * ((A - 1) + (A + 1) * cs);
            a2 = (A + 1) + (A - 1) * cs - 2 * rA * alpha;
            break;
        case BandType::highShelf:
            b0 = A * ((A + 1) + (A - 1) * cs + 2 * rA * alpha);
            b1 = -2 * A * ((A - 1) + (A + 1) * cs);
            b2 = A * ((A + 1) + (A - 1) * cs - 2 * rA * alpha);
            a0 = (A + 1) - (A - 1) * cs + 2 * rA * alpha;
            a1 = 2 * ((A - 1) - (A + 1) * cs);
            a2 = (A + 1) - (A - 1) * cs - 2 * rA * alpha;
            break;
        default:
            break;
    }
    out[0] = {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
    return 1;
}

// Filtro de uma banda no tempo (até 4 biquads, 2 canais), sem alocação. Quando a topologia muda
// (ligada, tipo ou inclinação), faz um crossfade do filtro antigo para o novo em 10 ms, sem clique.
class BandFilter {
public:
    void reset()
    {
        state_ = {};
        oldState_ = {};
        fadeLeft_ = 0;
        designed_ = false;
    }

    // Recalcula os coeficientes se os ajustes mudaram. Uma troca de topologia pedida durante um
    // crossfade espera ele acabar.
    void update(BandSettings s, double sampleRate)
    {
        const bool topologyChanged =
            designed_ && (s.enabled != last_.enabled || s.type != last_.type || s.slopeDb != last_.slopeDb);
        if (topologyChanged && fadeLeft_ > 0) {
            s.enabled = last_.enabled;
            s.type = last_.type;
            s.slopeDb = last_.slopeDb;
        }
        if (designed_ && s.enabled == last_.enabled && s.type == last_.type && s.slopeDb == last_.slopeDb &&
            s.freq == last_.freq && s.gainDb == last_.gainDb && s.q == last_.q) {
            return;
        }
        if (topologyChanged && fadeLeft_ == 0) {
            oldCoefs_ = coefs_;
            oldCount_ = count_;
            oldState_ = state_;
            state_ = {};
            fadeLength_ = fadeLeft_ = std::max(1, static_cast<int>(0.01 * sampleRate));
        }
        const auto previous = count_;
        count_ = designBand(s, sampleRate, coefs_);
        // Seções que estavam paradas guardam amostras velhas: zera antes de voltar a usar.
        for (std::size_t i = previous; i < count_; ++i) {
            state_[0][i] = {};
            state_[1][i] = {};
        }
        last_ = s;
        designed_ = true;
    }

    // Processa n amostras no lugar; data tem channels ponteiros (1 ou 2).
    void process(float* const* data, int channels, int n)
    {
        if (count_ == 0 && fadeLeft_ == 0) {
            return;
        }
        for (int c = 0; c < channels && c < 2; ++c) {
            float* d = data[c];
            auto& now = state_[static_cast<std::size_t>(c)];
            auto& before = oldState_[static_cast<std::size_t>(c)];
            int fade = fadeLeft_;
            for (int t = 0; t < n; ++t) {
                const double x = d[t];
                double y = run(coefs_, count_, now, x);
                if (fade > 0) {
                    const double mix = static_cast<double>(fade) / fadeLength_;
                    y += (run(oldCoefs_, oldCount_, before, x) - y) * mix;
                    --fade;
                }
                d[t] = static_cast<float>(y);
            }
            // NaN ou infinito na entrada ficaria preso na realimentação para sempre.
            for (std::size_t i = 0; i < count_; ++i) {
                if (!std::isfinite(now[i].y1) || !std::isfinite(now[i].y2)) {
                    now = {};
                    break;
                }
            }
        }
        fadeLeft_ = std::max(0, fadeLeft_ - n);
    }

private:
    struct State {
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    };
    using Sections = std::array<Biquad, maxSections>;
    using Chain = std::array<State, maxSections>;

    static double run(const Sections& coefs, std::size_t count, Chain& chain, double x)
    {
        for (std::size_t i = 0; i < count; ++i) {
            const Biquad& q = coefs[i];
            State& s = chain[i];
            const double y = q.b0 * x + q.b1 * s.x1 + q.b2 * s.x2 - q.a1 * s.y1 - q.a2 * s.y2;
            s.x2 = s.x1;
            s.x1 = x;
            s.y2 = s.y1;
            s.y1 = y;
            x = y;
        }
        return x;
    }

    Sections coefs_{}, oldCoefs_{};
    std::array<Chain, 2> state_{}, oldState_{};
    std::size_t count_ = 0, oldCount_ = 0;
    int fadeLeft_ = 0, fadeLength_ = 1;
    BandSettings last_;
    bool designed_ = false;
};

// Ganho de saída do EQ: rampa de 20 ms (como as bandas), linear dentro de cada passo. Em 0 dB parado não toca
// no áudio. Sem alocação nem lock: roda na thread de áudio.
class OutputGain {
public:
    void reset() { primed_ = false; }

    void process(float* const* data, int channels, int n, double targetDb, double sampleRate)
    {
        if (!primed_) {  // primeiro bloco: sem rampa a partir de 0 dB
            db_ = targetDb;
            primed_ = true;
        }
        if (n <= 0 || (db_ == 0.0 && targetDb == 0.0)) {
            return;
        }
        const double from = std::pow(10.0, db_ / 20.0);
        db_ += (targetDb - db_) * (1.0 - std::exp(-static_cast<double>(n) / (0.02 * sampleRate)));
        if (std::fabs(targetDb - db_) < 0.001) {
            db_ = targetDb;
        }
        const double step = (std::pow(10.0, db_ / 20.0) - from) / n;
        for (int c = 0; c < channels && c < 2; ++c) {
            for (int t = 0; t < n; ++t) {
                data[c][t] = static_cast<float>(data[c][t] * (from + step * (t + 1)));
            }
        }
    }

private:
    double db_ = 0.0;
    bool primed_ = false;
};

// Curva de resposta: ganho em dB de todas as bandas ligadas, na frequência freq (Hz).
// Para a tela desenhar a curva: chamar para cada frequência do eixo.
inline double responseDb(const std::vector<BandSettings>& bands, double sampleRate, double freq)
{
    const double pi = 3.14159265358979323846;
    const double w = 2.0 * pi * freq / sampleRate;
    const std::complex<double> z1 = std::polar(1.0, -w);
    const std::complex<double> z2 = z1 * z1;
    double db = 0.0;
    std::array<Biquad, maxSections> sections{};
    for (const auto& band : bands) {
        const auto count = designBand(band, sampleRate, sections);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& s = sections[i];
            const std::complex<double> num = s.b0 + s.b1 * z1 + s.b2 * z2;
            const std::complex<double> den = 1.0 + s.a1 * z1 + s.a2 * z2;
            db += 20.0 * std::log10(std::abs(num) / std::abs(den));
        }
    }
    return db;
}
}  // namespace daw
