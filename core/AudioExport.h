#pragma once

#include "core/Id.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

// Regras puras da exportação de áudio (janela Exportar áudio, design FolhaExportar).
namespace daw::exporting {
enum class Format { wav, flac, mp3 };
enum class Origin { master, allTracks, marked, track };
enum class Range { project, loop, custom };

inline constexpr double kTailLimitSeconds = 30.0;       // "até o som sumir", com limite
inline constexpr float kSilence = 0.0001f;              // -80 dB
inline constexpr float kNormaliseTarget = 0.8912509f;   // -1,0 dB

// Como um arquivo é gravado.
struct Encoding {
    Format format = Format::wav;
    int bits = 24;  // 16, 24 ou 32 (flutuante, só WAV)
    int kbps = 320;
    int sampleRate = 48000;
    bool mono = false;
    bool dither = true;  // só vale em 16 bits
};

// O que a janela lembra no projeto.
struct Settings {
    Origin origin = Origin::master;
    Id track = 0;  // origin == track
    Range range = Range::project;
    std::string from = "1.1.1";  // range == custom
    std::string to;
    bool tail = true;
    Format format = Format::wav;
    int bits = 24;
    int kbps = 320;
    int sampleRate = 0;  // 0: a do projeto
    bool dither = true;
    bool mono = false;
    bool normalise = false;
    std::string name;    // vazio: o nome do projeto
    std::string folder;  // vazio: Exportações do projeto
};

inline const char* extension(Format format)
{
    return format == Format::flac ? ".flac" : format == Format::mp3 ? ".mp3" : ".wav";
}

inline std::optional<Format> formatFromName(std::string_view name)
{
    std::string lower(name);
    for (auto& c : lower) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    if (lower == "wav") return Format::wav;
    if (lower == "flac") return Format::flac;
    if (lower == "mp3") return Format::mp3;
    return std::nullopt;
}

// Combinações que o formato não aceita: MP3 vai até 48 kHz e, em mono, até 128 kbps (limite do codificador do
// Windows); FLAC até 24 bits.
inline constexpr int kMp3MonoKbps = 128;

inline Encoding sanitised(Encoding e)
{
    if (e.bits != 16 && e.bits != 24 && e.bits != 32) {
        e.bits = 24;
    }
    if (e.kbps != 192 && e.kbps != 256 && e.kbps != 320) {
        e.kbps = 320;
    }
    if (e.sampleRate != 44100 && e.sampleRate != 48000 && e.sampleRate != 88200 && e.sampleRate != 96000) {
        e.sampleRate = 48000;
    }
    if (e.format == Format::mp3) {
        e.bits = 16;
        if (e.sampleRate > 48000) {
            e.sampleRate = 48000;
        }
        if (e.mono) {
            e.kbps = kMp3MonoKbps;
        }
    } else if (e.format == Format::flac && e.bits == 32) {
        e.bits = 24;
    }
    return e;
}

// ---------- nomes ----------

// Nome de arquivo válido no Windows (sem extensão). Vazio quando não sobra nada.
inline std::string safeName(std::string_view name)
{
    std::string out;
    for (const char c : name) {
        const auto u = static_cast<unsigned char>(c);
        out += u < 32 || std::string_view{"<>:\"/\\|?*"}.find(c) != std::string_view::npos ? '-' : c;
    }
    const auto first = out.find_first_not_of(' ');
    if (first == std::string::npos) {
        return {};
    }
    out.erase(0, first);
    while (!out.empty() && (out.back() == ' ' || out.back() == '.')) {
        out.pop_back();
    }
    std::string stem = out.substr(0, out.find('.'));
    for (auto& c : stem) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    const bool device = stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL"
        || (stem.size() == 4 && (stem.starts_with("COM") || stem.starts_with("LPT")) && stem[3] >= '1' && stem[3] <= '9');
    return device ? "_" + out : out;
}

// Uma por faixa: "Estrada à noite, 3 Teclado.wav".
inline std::string trackFileName(std::string_view name, int number, std::string_view trackName, Format format)
{
    return safeName(std::string{name} + ", " + std::to_string(number) + " " + std::string{trackName}) + extension(format);
}

inline std::string fileName(std::string_view name, Format format)
{
    return safeName(name) + extension(format);
}

// ---------- posições (compasso.tempo.semicolcheia, 4/4) ----------

inline std::optional<double> parsePosition(std::string_view text)
{
    std::array<int, 3> part{1, 1, 1};
    const char* at = text.data();
    const char* end = at + text.size();
    for (std::size_t i = 0; i < part.size(); ++i) {
        const auto [next, error] = std::from_chars(at, end, part[i]);
        if (error != std::errc{} || part[i] < 1 || part[i] > 100000) {
            return std::nullopt;
        }
        at = next;
        if (at == end) {
            return (part[0] - 1) * 4.0 + (part[1] - 1) + (part[2] - 1) * 0.25;
        }
        if (*at++ != '.') {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

inline std::string formatPosition(double beats)
{
    const auto sixteenths = static_cast<long long>(std::llround(std::max(0.0, beats) * 4.0));
    return std::to_string(sixteenths / 16 + 1) + "." + std::to_string(sixteenths / 4 % 4 + 1) + "."
        + std::to_string(sixteenths % 4 + 1);
}

// ---------- textos ----------

inline std::string formatDuration(double seconds)
{
    const auto total = static_cast<long long>(std::llround(std::max(0.0, seconds)));
    const auto rest = total % 60;
    return std::to_string(total / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

// "9,4 MB" abaixo de 10, "54 MB" acima (MB de 10^6).
inline std::string formatMegabytes(double megabytes)
{
    char text[32];
    std::snprintf(text, sizeof text, megabytes < 10.0 ? "%.1f" : "%.0f", megabytes);
    std::string out = text;
    std::replace(out.begin(), out.end(), '.', ',');
    return out + " MB";
}

inline double estimatedMegabytes(const Encoding& e, double seconds, int files)
{
    const double one = e.format == Format::mp3
        ? seconds * e.kbps / 8000.0
        : seconds * e.sampleRate * e.bits / 8.0 * (e.mono ? 1 : 2) / 1e6 * (e.format == Format::flac ? 0.6 : 1.0);
    return one * files;
}

// ---------- amostras ----------

// Passada de análise sobre o áudio renderizado (já em mono, se for o caso).
class Scan {
public:
    explicit Scan(double sampleRate = 48000.0) : gap_(static_cast<std::int64_t>(sampleRate * 0.05)) {}

    void add(const float* left, const float* right, int frames)
    {
        for (int i = 0; i < frames; ++i, ++frame_) {
            const float level = std::max(std::fabs(left[i]), right != nullptr ? std::fabs(right[i]) : 0.0f);
            if (!(level <= peak_)) {
                peak_ = std::isfinite(level) ? level : peak_;
            }
            if (level > kSilence) {
                lastLoud_ = frame_;
            }
            if (level > 1.0f) {
                // trechos separados por mais de 50 ms contam como outro ponto
                if (lastOver_ < 0 || frame_ - lastOver_ > gap_) {
                    ++overPoints_;
                }
                lastOver_ = frame_;
            }
        }
    }

    float peak() const { return peak_; }
    int overPoints() const { return overPoints_; }

    // Quantas amostras gravar: o trecho pedido e, com cauda, até o som sumir (no máximo o que foi renderizado).
    std::int64_t length(std::int64_t nominal, std::int64_t rendered, bool tail) const
    {
        const auto wanted = tail ? std::max(nominal, lastLoud_ + 1) : nominal;
        return std::min(wanted, rendered);
    }

private:
    std::int64_t gap_;
    std::int64_t frame_ = 0;
    std::int64_t lastLoud_ = -1;
    std::int64_t lastOver_ = -1;
    float peak_ = 0.0f;
    int overPoints_ = 0;
};

inline float normaliseGain(float peak)
{
    return peak > kSilence ? kNormaliseTarget / peak : 1.0f;  // silêncio não é amplificado
}

// float -> inteiro alinhado à esquerda em 32 bits (o que os gravadores do JUCE recebem), com dither TPDF opcional.
class Quantiser {
public:
    Quantiser(int bits, bool dither) : bits_(bits), dither_(dither && bits == 16) {}

    std::int32_t operator()(float sample)
    {
        const double full = static_cast<double>(std::int64_t{1} << (bits_ - 1));
        double value = std::isfinite(sample) ? static_cast<double>(sample) * full : 0.0;
        if (dither_) {
            value += random() - random();  // triangular, +-1 LSB
        }
        value = std::clamp(std::floor(value + 0.5), -full, full - 1.0);
        return static_cast<std::int32_t>(static_cast<std::int64_t>(value) * (std::int64_t{1} << (32 - bits_)));
    }

private:
    double random()  // 0..1
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_ / 4294967296.0;
    }

    int bits_;
    bool dither_;
    std::uint32_t state_ = 0x9e3779b9u;
};

// ---------- ajustes lembrados no projeto ----------

inline std::string toText(const Settings& s)
{
    const auto line = [](const char* key, std::string value) {
        std::replace(value.begin(), value.end(), '\n', ' ');
        return std::string{key} + "=" + value + "\n";
    };
    const auto number = [&line](const char* key, auto value) { return line(key, std::to_string(value)); };
    return number("origem", static_cast<int>(s.origin)) + number("faixa", s.track)
        + number("trecho", static_cast<int>(s.range)) + line("de", s.from) + line("ate", s.to)
        + number("cauda", s.tail ? 1 : 0) + number("tipo", static_cast<int>(s.format)) + number("bits", s.bits)
        + number("kbps", s.kbps) + number("taxa", s.sampleRate) + number("dither", s.dither ? 1 : 0)
        + number("mono", s.mono ? 1 : 0) + number("normalizar", s.normalise ? 1 : 0) + line("nome", s.name)
        + line("pasta", s.folder);
}

// Chave ausente ou valor estranho fica no padrão (projeto antigo ou editado à mão).
inline Settings fromText(std::string_view text)
{
    Settings s;
    while (!text.empty()) {
        const auto end = std::min(text.find('\n'), text.size());
        const auto line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const auto equals = line.find('=');
        if (equals == std::string_view::npos) {
            continue;
        }
        const auto key = line.substr(0, equals);
        const std::string value{line.substr(equals + 1)};
        std::uint64_t n = 0;
        const bool numeric = std::from_chars(value.data(), value.data() + value.size(), n).ec == std::errc{};
        const auto upTo = [&](std::uint64_t max) { return numeric && n <= max; };
        if (key == "origem" && upTo(3)) s.origin = static_cast<Origin>(n);
        else if (key == "faixa" && numeric) s.track = n;
        else if (key == "trecho" && upTo(2)) s.range = static_cast<Range>(n);
        else if (key == "de") s.from = value;
        else if (key == "ate") s.to = value;
        else if (key == "cauda" && upTo(1)) s.tail = n == 1;
        else if (key == "tipo" && upTo(2)) s.format = static_cast<Format>(n);
        else if (key == "bits" && upTo(32)) s.bits = static_cast<int>(n);
        else if (key == "kbps" && upTo(320)) s.kbps = static_cast<int>(n);
        else if (key == "taxa" && upTo(96000)) s.sampleRate = static_cast<int>(n);
        else if (key == "dither" && upTo(1)) s.dither = n == 1;
        else if (key == "mono" && upTo(1)) s.mono = n == 1;
        else if (key == "normalizar" && upTo(1)) s.normalise = n == 1;
        else if (key == "nome") s.name = value;
        else if (key == "pasta") s.folder = value;
    }
    return s;
}
}  // namespace daw::exporting
