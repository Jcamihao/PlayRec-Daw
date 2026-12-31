#pragma once

#include "core/Id.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace daw {
// Efeitos internos do motor (não são VST3).
enum class EffectKind { eq, compressor, reverb, delay, eq3, eq5, eq8, geq10, geq15, geq31, cabinet, drive, amp, gate, vst };

// Nome do tipo no console ("fx add <faixa> eq|comp|reverb|delay").
inline std::optional<EffectKind> parseEffectKind(const std::string& name)
{
    if (name == "eq") {
        return EffectKind::eq;
    }
    if (name == "comp") {
        return EffectKind::compressor;
    }
    if (name == "reverb") {
        return EffectKind::reverb;
    }
    if (name == "delay") {
        return EffectKind::delay;
    }
    if (name == "eq3") {
        return EffectKind::eq3;
    }
    if (name == "eq5") {
        return EffectKind::eq5;
    }
    if (name == "eq8") {
        return EffectKind::eq8;
    }
    if (name == "geq10") {
        return EffectKind::geq10;
    }
    if (name == "geq15") {
        return EffectKind::geq15;
    }
    if (name == "geq31") {
        return EffectKind::geq31;
    }
    if (name == "ir") {
        return EffectKind::cabinet;
    }
    if (name == "drive") {
        return EffectKind::drive;
    }
    if (name == "amp") {
        return EffectKind::amp;
    }
    if (name == "gate") {
        return EffectKind::gate;
    }
    return std::nullopt;
}

inline std::string effectKindName(EffectKind kind)
{
    switch (kind) {
        case EffectKind::eq: return "eq";
        case EffectKind::compressor: return "comp";
        case EffectKind::reverb: return "reverb";
        case EffectKind::delay: return "delay";
        case EffectKind::eq3: return "eq3";
        case EffectKind::eq5: return "eq5";
        case EffectKind::eq8: return "eq8";
        case EffectKind::geq10: return "geq10";
        case EffectKind::geq15: return "geq15";
        case EffectKind::geq31: return "geq31";
        case EffectKind::cabinet: return "ir";
        case EffectKind::drive: return "drive";
        case EffectKind::amp: return "amp";
        case EffectKind::gate: return "gate";
        case EffectKind::vst: return "vst";
    }
    return "?";
}

// Mistura do reverb (0 a 1) nos dois níveis que o motor grava: {wet, dry}. Em 0,5 dá 1/3 e 0,5 (padrão).
inline std::pair<double, double> reverbLevelsOf(double mix)
{
    return {std::min(1.0, 2.0 * mix) / 3.0, std::min(1.0, 2.0 * (1.0 - mix)) * 0.5};
}

// Inverso de reverbLevelsOf: a mistura de 0 a 1 a partir de wet e dry.
inline double reverbMixOf(double wet, double dry)
{
    return dry >= 0.4999 ? wet * 1.5 : 1.0 - dry;
}

// Arquivo de um efeito que carrega um (IR do gabinete ou modelo .nam do amp): caminho salvo no projeto,
// se foi carregado e, se não, o motivo. detail descreve o modelo carregado (vazio no gabinete).
struct IrInfo {
    std::string path;
    bool loaded = false;
    std::string error;
    std::string detail;  // modelo do amp, linha da janela
    std::string brief;   // o mesmo, curto, para a peça
    double sampleRate = 0.0;  // do arquivo carregado
    double seconds = 0.0;
};

// Carga de um modelo de amp em outra thread. error: motivo da última que falhou.
struct ModelLoad {
    bool active = false;
    int percent = 0;
    std::string path;  // o arquivo que está carregando
    std::string error;
};

struct EffectInfo {
    Id id = 0;
    EffectKind kind = EffectKind::eq;
    std::string name;
    bool enabled = true;
};

// Último bloco medido de um efeito (o compressor mede entrada, saída e redução; o amp, a entrada e o gate). blocks muda a cada bloco processado:
// parado = sem sinal. Picos e redução em dB.
struct EffectMeter {
    double inDb = -100.0;
    double outDb = -100.0;
    double reductionDb = 0.0;
    unsigned blocks = 0;
};

// Redução de ganho em dB: o que o compressor tirou, sem contar o ganho de saída. Nunca negativa.
inline double gainReductionDb(double inDb, double outDb, double makeupDb)
{
    const double reduction = inDb + makeupDb - outDb;
    return inDb > -100.0 && reduction > 0.0 ? reduction : 0.0;
}

// key é o nome usado no console (paramID com espaço trocado por hífen, ex.: "mid-freq-1").
// min e max são o intervalo aceito, em unit; value já está em unit.
struct EffectParamInfo {
    std::string key;
    std::string name;
    std::string unit;
    double min = 0.0;
    double max = 1.0;
    double value = 0.0;
    bool automated = false;  // tem pontos de automação: autoMin e autoMax são os extremos da curva, em unit
    double autoMin = 0.0;
    double autoMax = 0.0;
};
}  // namespace daw
