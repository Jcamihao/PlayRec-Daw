#pragma once

#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include <optional>
#include <string>
#include <vector>

namespace daw {
class IGroups {
public:
    virtual ~IGroups() = default;
    // Cria o grupo (submix) na posição da primeira faixa; as faixas entram na ordem atual.
    virtual Result<Id> add(const std::string& name, const std::vector<Id>& tracks) = 0;
    // Desagrupa: as faixas voltam ao nível de cima, na mesma posição e ordem; o grupo some.
    virtual Status remove(Id group) = 0;
    // Só um nível: nullopt tira a faixa e a põe logo depois do grupo; um id põe no fim do grupo.
    virtual Status move(Id track, std::optional<Id> group) = 0;
};
}  // namespace daw
