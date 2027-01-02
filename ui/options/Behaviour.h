#pragma once

#include "engine/Backend.h"
#include "ui/options/PreferencesStore.h"
#include "ui/theme/ThemeStore.h"

#include <juce_gui_basics/juce_gui_basics.h>

// O que as preferências mudam no uso do app. Um lugar só: as telas chamam estas funções.
namespace daw::ui {
// "Armar uma faixa por vez" e "Solo em uma faixa por vez": Ctrl+clique deixa as outras como estão.
inline daw::Status armTrack(daw::Backend& backend, daw::Id track, bool armed)
{
    if (armed && preferences().armExclusive && !juce::ModifierKeys::getCurrentModifiers().isCtrlDown()) {
        if (const auto tracks = backend.tracks().list(); tracks.ok()) {
            for (const auto& other : tracks.value()) {
                if (other.armed && other.id != track) {
                    if (const auto status = backend.tracks().arm(other.id, false); !status.ok()) {
                        return status;
                    }
                }
            }
        }
    }
    return backend.tracks().arm(track, armed);
}

inline daw::Status soloTrack(daw::Backend& backend, daw::Id track, bool solo)
{
    if (solo && preferences().soloExclusive && !juce::ModifierKeys::getCurrentModifiers().isCtrlDown()) {
        if (const auto tracks = backend.tracks().list(); tracks.ok()) {
            for (const auto& other : tracks.value()) {
                if (other.solo && other.id != track) {
                    if (const auto status = backend.mixer().setSolo(other.id, false); !status.ok()) {
                        return status;
                    }
                }
            }
        }
    }
    return backend.mixer().setSolo(track, solo);
}

// A cor da faixa nova escolhida nas Opções; nullopt: uma diferente por faixa.
inline std::optional<daw::Colour> newTrackColour()
{
    if (preferences().newTrackColour != 1) {
        return std::nullopt;
    }
    return daw::Colour::from("#" + token("faixa-1").toDisplayString(false).toStdString());
}

// tracks().add com o monitor e a cor escolhidos para a faixa nova.
inline daw::Result<daw::Id> addTrackWithDefaults(daw::Backend& backend, daw::TrackKind kind, const std::string& name)
{
    const auto added = backend.tracks().add(kind, name);
    if (added.ok()) {
        const auto& prefs = preferences();
        if (prefs.newTrackMonitor != 0) {
            backend.tracks().setMonitor(added.value(), static_cast<daw::MonitorMode>(prefs.newTrackMonitor));
        }
        if (const auto colour = newTrackColour()) {
            backend.tracks().setColour(added.value(), colour);
        }
    }
    return added;
}

// Token de cor de um clipe sem cor própria: o da faixa, ou um por clipe.
inline int clipColourIndex(daw::Id clip, int trackIndex)
{
    return preferences().newClipColour == 1 ? static_cast<int>(clip % 8) + 1 : trackIndex;
}

// Abre a janela de um plugin; inserting: acabou de ser inserido.
inline daw::Status showPluginWindow(daw::Backend& backend, daw::Id plugin, bool inserting = false)
{
    if (inserting && !preferences().openPluginWindow) {
        return daw::Status{std::monostate{}};
    }
    const auto status = backend.plugins().showWindow(plugin);
    if (status.ok() && !preferences().manyPluginWindows) {
        backend.plugins().closeOtherWindows(plugin);
    }
    return status;
}
}  // namespace daw::ui
