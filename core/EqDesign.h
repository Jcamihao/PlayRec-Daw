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
