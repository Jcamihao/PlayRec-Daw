#include "engine/TracktionGroups.h"

#include "engine/EngineContext.h"
#include "engine/Tracks.h"

#include <algorithm>

namespace daw {
Result<Id> TracktionGroups::add(const std::string& name, const std::vector<Id>& ids)
{
    return context_.withEdit([this, &name, &ids](tracktion::Edit& edit) -> Result<Id> {
        if (name.empty()) {
            return Error{"nome vazio"};
        }
        if (ids.empty()) {
            return Error{"informe ao menos uma faixa"};
        }
        std::vector<tracktion::Track*> members;
        for (const auto id : ids) {
            auto* track = findAnyTrack(edit, id);
            if (track == nullptr) {
                return Error{"faixa não encontrada"};
            }
            if (track->isFolderTrack()) {
                return Error{"o id é de um grupo; informe uma faixa"};
            }
            if (track->getParentTrack() != nullptr) {
                return Error{"faixa já está em um grupo"};
            }
            if (std::find(members.begin(), members.end(), track) != members.end()) {
                return Error{"id repetido"};
            }
            members.push_back(track);
        }
        // Entram na ordem em que estão no projeto, não na ordem do comando.
        const auto top = siblingsOf(edit, nullptr);
        std::sort(members.begin(), members.end(), [&top](tracktion::Track* a, tracktion::Track* b) {
            return top.indexOf(a) < top.indexOf(b);
        });

        context_.beginChange(edit);
        const auto group = edit.insertNewFolderTrack(tracktion::TrackInsertPoint(*members.front(), true), nullptr, true);
        if (group == nullptr) {
            return Error{"não foi possível criar o grupo"};
        }
        group->setName(toJuceString(name));
        for (int index = 0; index < static_cast<int>(members.size()); ++index) {
            placeTrack(edit, *members[index], group.get(), index);
        }
        return Id{group->itemID.getRawID()};
    });
}

Status TracktionGroups::remove(Id id)
{
    return context_.withEdit([this, id](tracktion::Edit& edit) -> Status {
        auto* group = findAnyTrack(edit, id);
        if (group == nullptr || !group->isFolderTrack()) {
            return Error{"grupo não encontrado"};
        }
        context_.beginChange(edit);
        // Cada membro vai para depois do anterior, a partir do próprio grupo; depois o grupo vazio sai.
        tracktion::Track* previous = group;
        for (auto* member : siblingsOf(edit, group)) {
            edit.moveTrack(member, tracktion::TrackInsertPoint(tracktion::EditItemID(), previous->itemID));
            previous = member;
        }
        edit.deleteTrack(group);
        return success();
    });
}

Status TracktionGroups::move(Id id, std::optional<Id> groupId)
{
    return context_.withEdit([this, id, groupId](tracktion::Edit& edit) -> Status {
        auto* track = findAnyTrack(edit, id);
        if (track == nullptr) {
            return Error{"faixa não encontrada"};
        }
        if (track->isFolderTrack()) {
            return Error{"grupo não entra em outro grupo"};
        }
        auto* current = track->getParentTrack();
        if (!groupId) {
            if (current == nullptr) {
                return success();  // já está fora de grupo
            }
            context_.beginChange(edit);
            edit.moveTrack(track, tracktion::TrackInsertPoint(tracktion::EditItemID(), current->itemID));
            return success();
        }
        auto* group = findAnyTrack(edit, *groupId);
        if (group == nullptr || !group->isFolderTrack()) {
            return Error{"grupo não encontrado"};
        }
        // No fim do grupo: sem contar a própria faixa, se ela já estiver lá.
        const int count = siblingsOf(edit, group).size() - (current == group ? 1 : 0);
        context_.beginChange(edit);
        placeTrack(edit, *track, group, count);
        return success();
    });
}
}  // namespace daw
