#pragma once

#include "core/Id.h"
#include "core/MonitorMode.h"
#include "core/TrackKind.h"
#include "engine/EngineContext.h"

#include <optional>
#include <string>

// Interno ao engine/: não incluir de app/.
namespace daw {
// Propriedades próprias no estado da faixa; salvas junto com o projeto.
inline const juce::Identifier kindProperty{"dawKind"};
inline const juce::Identifier armedProperty{"dawArmed"};
inline const juce::Identifier inputProperty{"dawInput"};
inline const juce::Identifier monitorProperty{"dawMonitor"};
// Valor do fader e do pan antes da automação (ver TracktionAutomation).
inline const juce::Identifier autoBaseVolumeProperty{"dawAutoBaseVolume"};
inline const juce::Identifier autoBasePanProperty{"dawAutoBasePan"};
inline const juce::String midiKind{"midi"};

inline TrackKind kindOf(const tracktion::Track& track)
{
    if (track.isFolderTrack()) {
        return TrackKind::group;
    }
    return track.state[kindProperty].toString() == midiKind ? TrackKind::midi : TrackKind::audio;
}

inline bool isArmed(const tracktion::Track& track)
{
    return static_cast<bool>(track.state[armedProperty]);
}

// Monitor da faixa; ausente ou desconhecido = off (padrão, evita microfonia).
inline MonitorMode monitorOf(const tracktion::Track& track)
{
    const auto text = track.state[monitorProperty].toString();
    if (text == "on") {
        return MonitorMode::on;
    }
    if (text == "auto") {
        return MonitorMode::automatic;
    }
    return MonitorMode::off;
}

inline juce::String monitorName(MonitorMode mode)
{
    switch (mode) {
        case MonitorMode::on: return "on";
        case MonitorMode::automatic: return "auto";
        case MonitorMode::off: break;
    }
    return "off";
}

// Entrada escolhida para a faixa; vazio = padrão.
inline std::optional<std::string> inputOf(const tracktion::Track& track)
{
    const auto name = track.state[inputProperty].toString().trim();
    if (name.isEmpty()) {
        return std::nullopt;
    }
    return toUtf8(name);
}

// Faixa ou grupo do usuário (nunca as fixas: tempo, marcadores, master); nullptr se o id não existe.
inline tracktion::Track* findAnyTrack(tracktion::Edit& edit, Id id)
{
    auto* track = tracktion::findTrackForID(edit, tracktion::EditItemID::fromRawID(id));
    return track != nullptr && (track->isAudioTrack() || track->isFolderTrack()) ? track : nullptr;
}

// Só faixas de áudio/MIDI; nullptr se não existe ou é grupo.
inline tracktion::AudioTrack* findTrack(tracktion::Edit& edit, Id id)
{
    return tracktion::findAudioTrackForID(edit, tracktion::EditItemID::fromRawID(id));
}

// Erro com a causa: grupo no lugar de faixa, ou id inexistente.
inline Result<tracktion::AudioTrack*> findAudioTrack(tracktion::Edit& edit, Id id)
{
    if (auto* track = findTrack(edit, id)) {
        return track;
    }
    const auto* any = findAnyTrack(edit, id);
    if (any != nullptr && any->isFolderTrack()) {
        return Error{"o grupo não aceita essa operação"};
    }
    return Error{"faixa não encontrada"};
}

inline Result<tracktion::AudioTrack*> findTrackOfKind(tracktion::Edit& edit, Id id, TrackKind kind)
{
    auto track = findAudioTrack(edit, id);
    if (!track.ok()) {
        return track.error();
    }
    if (kindOf(*track.value()) != kind) {
        return Error{kind == TrackKind::midi ? "a faixa não é MIDI" : "a faixa não é de áudio"};
    }
    return track.value();
}

// Controle de volume e pan de faixa ou grupo (submix); nullptr se não tem.
inline tracktion::VolumeAndPanPlugin* volumePluginOf(tracktion::Track& track)
{
    if (auto* audio = dynamic_cast<tracktion::AudioTrack*>(&track)) {
        return audio->getVolumePlugin();
    }
    if (auto* group = dynamic_cast<tracktion::FolderTrack*>(&track)) {
        return group->getVolumePlugin();
    }
    return nullptr;
}

// Chama a operação em cada faixa de áudio da faixa; num grupo, nas de todos os níveis abaixo.
template <class Operation>
void forEachAudioTrackIn(tracktion::Track& track, Operation&& operation)
{
    if (auto* audio = dynamic_cast<tracktion::AudioTrack*>(&track)) {
        operation(*audio);
        return;
    }
    if (auto* members = track.getSubTrackList()) {
        members->visitAllRecursive([&operation](tracktion::Track& member) {
            if (auto* audio = dynamic_cast<tracktion::AudioTrack*>(&member)) {
                operation(*audio);
            }
            return true;
        });
    }
}

// Irmãos de um nível (parent nullptr = topo), na ordem do projeto, sem as fixas.
inline juce::Array<tracktion::Track*> siblingsOf(tracktion::Edit& edit, tracktion::Track* parent)
{
    juce::Array<tracktion::Track*> tracks;
    const auto collect = [&tracks](tracktion::Track& track) {
        if (track.isAudioTrack() || track.isFolderTrack()) {
            tracks.add(&track);
        }
        return true;
    };
    if (parent != nullptr) {
        if (auto* members = parent->getSubTrackList()) {
            members->visitAllTopLevel(collect);
        }
    } else {
        edit.getTrackList().visitAllTopLevel(collect);
    }
    return tracks;
}

// Põe a faixa no nível de parent (nullptr = topo) na posição index entre os irmãos (0 = primeiro).
// O índice já foi validado por quem chama. moveTrack só posiciona "depois de outra faixa": para o
// primeiro, a faixa vai depois da primeira e esta vai depois dela.
inline void placeTrack(tracktion::Edit& edit, tracktion::Track& track, tracktion::Track* parent, int index)
{
    auto others = siblingsOf(edit, parent);
    others.removeFirstMatchingValue(&track);
    const auto parentId = parent != nullptr ? parent->itemID : tracktion::EditItemID();
    const auto after = [&parentId](const tracktion::Track& preceding) {
        return tracktion::TrackInsertPoint(parentId, preceding.itemID);
    };
    if (others.isEmpty()) {
        edit.moveTrack(&track, tracktion::TrackInsertPoint(parentId, tracktion::EditItemID()));
        return;
    }
    if (index > 0) {
        edit.moveTrack(&track, after(*others[index - 1]));
        return;
    }
    auto* first = others.getFirst();
    edit.moveTrack(&track, after(*first));
    edit.moveTrack(first, after(track));
}

// Executa a operação na faixa ou grupo do projeto atual; sem projeto ou sem faixa devolve erro.
template <class Operation>
Status withAnyTrack(const EngineContext& context, Id id, Operation&& operation)
{
    return context.withEdit([id, &operation](tracktion::Edit& edit) -> Status {
        auto* track = findAnyTrack(edit, id);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        return operation(edit, *track);
    });
}
}  // namespace daw
