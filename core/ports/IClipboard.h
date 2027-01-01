#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"

#include <vector>

namespace daw {
enum class ClipboardKind { empty, clip, track };

// Erro de pasteClips quando o destino não existe ou é de outro tipo (áudio em MIDI e vice-versa).
inline constexpr const char* kPasteKindMismatch = "este clipe não entra nesta faixa";

// Área de transferência da timeline (Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D). Guarda cópias, não ids: o original pode mudar.
// Cada operação é um passo do desfazer. Só copiar funciona durante a gravação.
class IClipboard {
public:
    virtual ~IClipboard() = default;
    virtual Result<ClipboardKind> kind() const = 0;
    virtual Status copyClips(const std::vector<Id>& clips) = 0;  // clipes de áudio ou MIDI da timeline
    virtual Status cutClips(const std::vector<Id>& clips) = 0;   // só áudio: copia e tira da timeline
    // Faixas de áudio ou MIDI: clipes, takes, plugins, cor, volume, pan e entrada. Não copia o armado.
    virtual Status copyTracks(const std::vector<Id>& tracks) = 0;
    // O primeiro clipe entra em `at` na faixa dada; os outros mantêm a distância no tempo e entre faixas.
    // O que estava embaixo é coberto. Devolve os clipes criados.
    virtual Result<std::vector<Id>> pasteClips(Id track, Beats at) = 0;
    virtual Result<std::vector<Id>> pasteTracks() = 0;  // no fim da lista, com nome novo
    // Ctrl+D, sem mexer na área de transferência: clipes logo depois do fim da seleção; faixas abaixo da original.
    virtual Result<std::vector<Id>> duplicateClips(const std::vector<Id>& clips) = 0;
    virtual Result<std::vector<Id>> duplicateTracks(const std::vector<Id>& tracks) = 0;
};
}  // namespace daw
