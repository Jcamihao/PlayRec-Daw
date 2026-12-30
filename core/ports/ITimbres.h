#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include "core/Timbre.h"

#include <string>
#include <vector>

namespace daw {
// Timbres ficam em arquivos na pasta do usuário; a faixa guarda no projeto só o id do seu.
// Toda mudança na faixa é um passo de desfazer; mudança na pasta (renomear, apagar...) não tem desfazer.
class ITimbres {
public:
    virtual ~ITimbres() = default;
    // Arquivos inválidos ficam de fora. Ordem: nome, sem diferença de acento.
    virtual std::vector<TimbreInfo> list() const = 0;
    // Faixa ou grupo: cadeia atual, timbre em uso e se mudou. Timbre apagado = id vazio.
    virtual Result<TrackTimbre> onTrack(Id track) const = 0;
    virtual Result<TimbrePreview> preview(const std::string& timbre, Id track) const = 0;
    // Substitui a cadeia (sem perguntar: quem pergunta usa preview).
    virtual Status apply(const std::string& timbre, Id track) = 0;
    // Cadeia da faixa como timbre novo; a faixa passa a usá-lo. Nome repetido é erro sem replace.
    virtual Result<std::string> save(Id track, const std::string& name, const std::string& group, bool favorite,
                                     bool replace) = 0;
    virtual Status update(Id track) = 0;  // salva as alterações no timbre em uso
    virtual Status revert(Id track) = 0;  // volta ao timbre salvo
    virtual Status detach(Id track) = 0;  // tira o timbre; a cadeia fica
    virtual Status rename(const std::string& timbre, const std::string& name) = 0;
    virtual Status setFavorite(const std::string& timbre, bool favorite) = 0;
    virtual Status remove(const std::string& timbre) = 0;
};
}  // namespace daw
