#pragma once

#include "core/Colour.h"
#include "core/Preferences.h"
#include "core/Result.h"
#include "core/ports/IDevices.h"
#include "core/ports/ITracks.h"

#include <optional>
#include <set>
#include <string>
#include <vector>

// "Uma faixa por canal de entrada" (mesa de som): quais faixas faltam e com que nome e entrada.
namespace daw {
// Um item por canal mono aberto que nenhuma faixa de áudio usa (sozinho ou em par). Canal desligado nas
// Opções fica de fora. Nome: o dado nas Opções; sem ele, o do driver; sem ele, a própria chave.
inline std::vector<ChannelTrack> tracksForChannels(const std::vector<InputChannel>& channels,
                                                   const std::vector<TrackInfo>& tracks,
                                                   const Preferences& preferences,
                                                   std::optional<Colour> colour = std::nullopt)
{
    std::vector<std::string> names;  // dos canais abertos, na ordem do driver
    for (const auto& channel : channels) {
        if (!channel.choice.stereo) {
            names.push_back(channel.driver);
        }
    }
    std::set<int> used;
    for (const auto& track : tracks) {
        if (track.kind != TrackKind::audio || !track.input) {
            continue;
        }
        if (const auto choice = parseInput(*track.input, names)) {
            used.insert(choice->first);
            if (choice->stereo) {
                used.insert(choice->first + 1);
            }
        }
    }
    std::vector<ChannelTrack> out;
    for (const auto& channel : channels) {
        if (channel.choice.stereo || used.count(channel.choice.first) != 0 || inputHidden(preferences, channel.key)) {
            continue;
        }
        auto name = inputName(preferences, channel.key);
        if (name.empty()) {
            name = channel.driver.empty() ? channel.key : channel.driver;
        }
        out.push_back({name, channel.key, colour});
    }
    return out;
}

// Cria as faixas que faltam num só passo do desfazer, sem armar nem ligar o monitor. Devolve quantas.
inline Result<int> createChannelTracks(const IDevices& devices, ITracks& tracks, const Preferences& preferences,
                                       std::optional<Colour> colour = std::nullopt)
{
    const auto channels = devices.inputChannels();
    if (channels.empty()) {
        return Error{"nenhum canal de entrada aberto: confira a entrada em Opções > Áudio"};
    }
    const auto list = tracks.list();
    if (!list.ok()) {
        return list.error();
    }
    const auto missing = tracksForChannels(channels, list.value(), preferences, colour);
    if (missing.empty()) {
        return Error{"todos os canais de entrada já têm faixa"};
    }
    const auto added = tracks.addForInputs(missing);
    if (!added.ok()) {
        return added.error();
    }
    return static_cast<int>(missing.size());
}
}  // namespace daw
