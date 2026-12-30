#pragma once

#include "core/ports/IClipboard.h"

#include <juce_data_structures/juce_data_structures.h>

namespace daw {
class EngineContext;

class TracktionClipboard : public IClipboard {
public:
    explicit TracktionClipboard(EngineContext& context) : context_(context) {}

    Result<ClipboardKind> kind() const override;
    Status copyClip(Id clip) override;
    Status cutClip(Id clip) override;
    Status copyTrack(Id track) override;
    Status pasteClip(Id track, Beats at) override;
    Status pasteTrack(std::optional<Id> track) override;

private:
    EngineContext& context_;
    ClipboardKind kind_ = ClipboardKind::empty;
    juce::ValueTree clip_;  // estado do clipe copiado (vazio se o conteúdo é uma faixa)
    juce::ValueTree track_;  // estado da faixa copiada
    Id trackOrigin_ = 0;     // faixa copiada: a cópia entra abaixo dela
};
}  // namespace daw
