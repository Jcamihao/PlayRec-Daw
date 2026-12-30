#pragma once

#include "core/Id.h"

#include <optional>
#include <string>

namespace daw {
// Efeitos internos do motor (não são VST3).
enum class EffectKind { eq, compressor, reverb, delay };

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
    return std::nullopt;
}

inline std::string effectKindName(EffectKind kind)
{
    switch (kind) {
        case EffectKind::eq: return "eq";
        case EffectKind::compressor: return "comp";
        case EffectKind::reverb: return "reverb";
        case EffectKind::delay: return "delay";
    }
    return "?";
}

struct EffectInfo {
    Id id = 0;
    EffectKind kind = EffectKind::eq;
    std::string name;
    bool enabled = true;
};

// key é o nome usado no console (paramID com espaço trocado por hífen, ex.: "mid-freq-1").
// min e max são o intervalo aceito, em unit; value já está em unit.
struct EffectParamInfo {
    std::string key;
    std::string name;
    std::string unit;
    double min = 0.0;
    double max = 1.0;
    double value = 0.0;
};
}  // namespace daw
