#pragma once

#include "core/ports/IClipboard.h"

#include <juce_data_structures/juce_data_structures.h>

#include <vector>

namespace daw {
class EngineContext;

class TracktionClipboard : public IClipboard {
public:
    // Um clipe copiado, relativo ao primeiro da seleção.
    struct ClipItem {
        juce::ValueTree state;
        int trackOffset = 0;    // faixas abaixo da primeira faixa copiada
        double beats = 0.0;     // distância no tempo até o primeiro clipe
        double seconds = 0.0;   // duração
        bool midi = false;
    };

    explicit TracktionClipboard(EngineContext& context) : context_(context) {}

    Result<ClipboardKind> kind() const override;
    Status copyClips(const std::vector<Id>& clips) override;
    Status cutClips(const std::vector<Id>& clips) override;
    Status copyTracks(const std::vector<Id>& tracks) override;
    Result<std::vector<Id>> pasteClips(Id track, Beats at) override;
    Result<std::vector<Id>> pasteTracks() override;
    Result<std::vector<Id>> duplicateClips(const std::vector<Id>& clips) override;
    Result<std::vector<Id>> duplicateTracks(const std::vector<Id>& tracks) override;

private:
    EngineContext& context_;
    ClipboardKind kind_ = ClipboardKind::empty;
    std::vector<ClipItem> clips_;         // vazio se o conteúdo são faixas
    std::vector<juce::ValueTree> tracks_;  // estados das faixas copiadas, na ordem da tela
};
}  // namespace daw
