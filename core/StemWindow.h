#pragma once

// Regras da janela Separar Stems (design Separar e FolhaStems): textos, tempos, espaço e falhas. Puro.
#include "core/StemJob.h"

#include <cmath>
#include <deque>
#include <optional>
#include <string>
#include <utility>

namespace daw {
enum class StemFailure { none, memory, disk, audio, other };
enum class StemStage { preparing, separating, creating };

// Motivo do modo de 12 instrumentos estar desligado.
inline constexpr const char* kTwelveOff =
    "Desligado: o separador de 12 instrumentos (DeFormer) pede mais de 22 GB na placa de vídeo.";

inline StemFailure stemFailureOf(std::string_view message)
{
    const auto has = [message](std::string_view part) { return message.find(part) != std::string_view::npos; };
    if (has("out of memory") || has("OutOfMemory") || has("not enough memory")) return StemFailure::memory;
    if (has("No space left") || has("Errno 28") || has("espaço no disco")) return StemFailure::disk;
    if (has("ler o WAV") || has("converter o áudio")) return StemFailure::audio;
    return StemFailure::other;
}

// O modo de 4 instrumentos usa o Stem Fission quando ele está instalado e a separação vai para a placa;
// no processador ele é lento demais, e uma instalação antiga não o tem: nos dois casos, htdemucs.
inline StemModel stemFourModel(bool gpu, bool fissionInstalled)
{
    return gpu && fissionInstalled ? StemModel::fission : StemModel::htdemucs4;
}

// Segundos previstos. Base do design: um áudio de 75 s na placa de vídeo ou no processador (estimativa).
inline double stemEstimate(StemModel model, bool gpu, double audioSeconds)
{
    const bool six = model == StemModel::htdemucs6;
    // Stem Fission v1-Small: medido na RTX 5060 (5 min de música em cerca de 80 s). Só roda na placa.
    double base = model == StemModel::fission ? 20.0 : gpu ? (six ? 24.0 : 14.0) : (six ? 150.0 : 85.0);
    // Detalhar, para 75 s de áudio: drumsep 12 s, voz 18 s, guitarra 10 s na placa; no processador, 8 vezes mais.
    switch (model) {
    case StemModel::drumSplit: base = gpu ? 12.0 : 96.0; break;
    case StemModel::vocalsSplit: base = gpu ? 18.0 : 144.0; break;
    case StemModel::guitarSplit: base = gpu ? 10.0 : 80.0; break;
    case StemModel::roformerHybrid:
    case StemModel::htdemucs4:
    case StemModel::htdemucs6:
    case StemModel::fission: break;
    }
    return base * audioSeconds / 75.0;
}

// "cerca de 25 s" / "cerca de 4 min"
inline std::string stemTimeText(double seconds)
{
    if (seconds < 90.0) {
        const auto rounded = std::max(5L, std::lround(seconds / 5.0) * 5L);
        return "cerca de " + std::to_string(rounded) + " s";
    }
    return "cerca de " + std::to_string(std::lround(seconds / 60.0)) + " min";
}

inline std::string stemSizeText(double megabytes)
{
    if (megabytes >= 1000.0) {
        const auto tenths = std::lround(megabytes / 100.0);
        return std::to_string(tenths / 10) + "," + std::to_string(tenths % 10) + " GB";
    }
    return std::to_string(std::lround(megabytes)) + " MB";
}

inline std::string stemClock(double seconds)
{
    const auto total = std::max(0L, std::lround(seconds));
    const auto rest = std::to_string(total % 60);
    return std::to_string(total / 60) + ":" + (rest.size() < 2 ? "0" + rest : rest);
}

// Espaço pedido antes de começar: o separador grava todos os stems do modelo em float estéreo 44,1 kHz
// (0,353 MB/s cada), mesmo os desmarcados.
inline double stemNeededMb(StemModel model, double audioSeconds)
{
    return static_cast<double>(stemsOf(model).size()) * audioSeconds * 0.36;
}

// Tempo restante pela velocidade dos últimos trechos.
class StemEta {
public:
    void add(double seconds, double fraction)
    {
        if (!samples_.empty() && fraction <= samples_.back().second) return;
        samples_.emplace_back(seconds, fraction);
        if (samples_.size() > 8) samples_.pop_front();
    }

    std::optional<double> remaining() const
    {
        if (samples_.size() < 2) return std::nullopt;
        const double time = samples_.back().first - samples_.front().first;
        const double done = samples_.back().second - samples_.front().second;
        if (time <= 0.0 || done <= 0.0) return std::nullopt;
        return (1.0 - samples_.back().second) * time / done;
    }

private:
    std::deque<std::pair<double, double>> samples_;  // (segundos, fração)
};

// Linha à esquerda dos botões nos ajustes: "4 faixas, cerca de 25 s".
inline std::string stemSummary(int marked, bool skipSilent, double seconds)
{
    if (marked <= 0) return "Marque pelo menos um instrumento.";
    return (skipSilent ? "Até " : "") + std::to_string(marked) + (marked == 1 ? " faixa, " : " faixas, ")
           + stemTimeText(seconds);
}
}  // namespace daw
