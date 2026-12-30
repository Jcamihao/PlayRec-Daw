#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"

#include <optional>

namespace daw {
enum class ClipboardKind { empty, clip, track };

// Área de transferência da timeline (Ctrl+C, Ctrl+X, Ctrl+V). Guarda cópias, não ids: o original pode mudar.
class IClipboard {
public:
    virtual ~IClipboard() = default;
    virtual Result<ClipboardKind> kind() const = 0;
    virtual Status copyClip(Id clip) = 0;    // só clipe de áudio da timeline
    virtual Status cutClip(Id clip) = 0;     // copia e tira da timeline, num passo de desfazer
    // Faixa de áudio ou MIDI: clipes, takes, plugins, cor, volume, pan e entrada. Não copia o armado.
    virtual Status copyTrack(Id track) = 0;
    // Clipe: entra na faixa de áudio na posição. Faixa: entra abaixo da original; se ela não existe, abaixo de track.
    virtual Status paste(std::optional<Id> track, Beats at) = 0;
};
}  // namespace daw
