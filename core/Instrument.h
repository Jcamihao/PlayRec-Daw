#pragma once

#include "core/Id.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>

namespace daw {
// Instrumentos do PlayRec: ficam em primeiro na cadeia de uma faixa MIDI.
enum class InstrumentKind { drumRack, sfz };

constexpr int kDrumPads = 16;
constexpr int kDrumBaseNote = 36;  // pad 1 = C2 (C4 = 60); pad 16 = D#3

inline bool validPad(int pad) { return pad >= 0 && pad < kDrumPads; }

// Um controle numérico do instrumento: chave usada na porta, limites e padrão.
struct InstrumentControl {
    const char* key;
    double min, max, def;
};

// Ajustes de um pad do drum rack. "mute" vale 0 ou 1.
constexpr std::array<InstrumentControl, 4> kPadControls{{
    {"volume", -40.0, 12.0, 0.0},  // dB
    {"pan", -50.0, 50.0, 0.0},     // E50 a D50
    {"tune", -24.0, 24.0, 0.0},    // semitons
    {"mute", 0.0, 1.0, 0.0},
}};

// Ajustes do Sampler SFZ.
constexpr std::array<InstrumentControl, 7> kSfzControls{{
    {"attack", 1.0, 5000.0, 1.0},     // ms
    {"decay", 1.0, 10000.0, 1000.0},  // ms
    {"sustain", 0.0, 100.0, 100.0},   // %
    {"release", 1.0, 10000.0, 300.0},  // ms
    {"tune", -24.0, 24.0, 0.0},       // semitons
    {"fine", -100.0, 100.0, 0.0},     // centésimos de semitom
    {"volume", -40.0, 12.0, 0.0},     // dB
}};

template <std::size_t N>
const InstrumentControl* findControl(const std::array<InstrumentControl, N>& controls, const std::string& key)
{
    const auto found = std::find_if(controls.begin(), controls.end(), [&](const auto& c) { return key == c.key; });
    return found == controls.end() ? nullptr : &*found;
}

struct PadInfo {
    std::filesystem::path file;  // vazio = pad sem sample
    double volume = 0.0, pan = 0.0, tune = 0.0;
    bool mute = false;
    bool missing = false;  // o arquivo não está no caminho salvo, ou não abriu
    unsigned revision = 0;  // muda quando o sample carregado muda (para redesenhar a onda)
};

// Estado do arquivo do Sampler SFZ.
enum class SfzState { empty, loading, ok, partial, missing, invalid };

// Zona de uma tecla: toca, falta a amostra ou o instrumento não tem a tecla.
enum class KeyZone { ok, missingSample, outside };

struct InstrumentInfo {
    Id id = 0;
    InstrumentKind kind = InstrumentKind::drumRack;
    bool enabled = true;
    bool busy = false;  // há amostras sendo lidas

    std::array<PadInfo, kDrumPads> pads;  // drum rack

    std::filesystem::path sfz;  // Sampler SFZ
    SfzState state = SfzState::empty;
    int progress = 0;  // 0..100 enquanto carrega
    int keys = 0;      // teclas com amostra
    int layers = 0;    // camadas de força
    std::uint64_t bytes = 0;  // memória das amostras
    int missingSamples = 0;
    std::array<KeyZone, 128> zones{};
    std::array<double, 7> values{};  // na ordem de kSfzControls
};
}  // namespace daw
