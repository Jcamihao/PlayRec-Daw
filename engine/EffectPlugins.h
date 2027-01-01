#pragma once

#include "core/Effect.h"
#include "engine/BandEqPlugin.h"
#include "engine/CabinetPlugin.h"
#include "engine/DawCompressorPlugin.h"
#include "engine/DawDelayPlugin.h"
#include "engine/DawReverbPlugin.h"
#include "engine/DrivePlugin.h"
#include "engine/GatePlugin.h"
#include "engine/NamAmpPlugin.h"
#include "engine/Tracks.h"

#include <optional>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Classe Tracktion de cada efeito interno; nullopt para os demais plugins (VST3, volume, medidor).
inline std::optional<EffectKind> kindOfPlugin(const tracktion::Plugin& plugin)
{
    if (const auto* band = dynamic_cast<const BandEqPlugin*>(&plugin)) {
        return band->kind();
    }
    if (dynamic_cast<const tracktion::EqualiserPlugin*>(&plugin) != nullptr) {
        return EffectKind::eq;
    }
    if (dynamic_cast<const tracktion::CompressorPlugin*>(&plugin) != nullptr) {
        return EffectKind::compressor;
    }
    if (dynamic_cast<const tracktion::ReverbPlugin*>(&plugin) != nullptr) {
        return EffectKind::reverb;
    }
    if (dynamic_cast<const tracktion::DelayPlugin*>(&plugin) != nullptr) {
        return EffectKind::delay;
    }
    if (dynamic_cast<const CabinetPlugin*>(&plugin) != nullptr) {
        return EffectKind::cabinet;
    }
    if (dynamic_cast<const DrivePlugin*>(&plugin) != nullptr) {
        return EffectKind::drive;
    }
    if (dynamic_cast<const NamAmpPlugin*>(&plugin) != nullptr) {
        return EffectKind::amp;
    }
    if (dynamic_cast<const GatePlugin*>(&plugin) != nullptr) {
        return EffectKind::gate;
    }
    return std::nullopt;
}

inline const char* typeOf(EffectKind kind)
{
    switch (kind) {
        case EffectKind::eq: return tracktion::EqualiserPlugin::xmlTypeName;
        case EffectKind::compressor: return DawCompressorPlugin::xmlTypeName;
        case EffectKind::reverb: return DawReverbPlugin::xmlTypeName;
        case EffectKind::delay: return DawDelayPlugin::xmlTypeName;
        case EffectKind::cabinet: return CabinetPlugin::xmlTypeName;
        case EffectKind::drive: return DrivePlugin::xmlTypeName;
        case EffectKind::amp: return NamAmpPlugin::xmlTypeName;
        case EffectKind::gate: return GatePlugin::xmlTypeName;
        default: break;
    }
    const auto* layout = bandLayoutOf(kind);
    return layout != nullptr ? layout->xmlType.c_str() : tracktion::EqualiserPlugin::xmlTypeName;
}

// Carrega os IRs e modelos de amp que mudaram (undo, projeto aberto) antes de um render.
inline void syncCabinets(tracktion::Edit& edit)
{
    for (auto* track : tracktion::getAllTracks(edit)) {
        for (auto* plugin : track->pluginList) {
            if (auto* cabinet = dynamic_cast<CabinetPlugin*>(plugin)) {
                cabinet->syncIr();
            }
            if (auto* amp = dynamic_cast<NamAmpPlugin*>(plugin)) {
                amp->syncModel();
            }
        }
    }
}

// Plugin que a automação pode tocar: efeito interno ou VST3 (volume e medidor ficam de fora).
inline bool isAutomatableEffect(const tracktion::Plugin& plugin)
{
    return kindOfPlugin(plugin).has_value() || dynamic_cast<const tracktion::ExternalPlugin*>(&plugin) != nullptr;
}
}  // namespace daw
