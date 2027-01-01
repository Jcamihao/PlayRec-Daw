#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IGroups.h"

#include <iostream>
#include <vector>

namespace daw {
namespace {
const std::string addUsage = "group add <nome> <faixa> [faixa...]";
const std::string removeUsage = "group rm <grupo>";
const std::string moveUsage = "group move <faixa> <grupo>|none";

Status addGroup(IGroups& groups, const Arguments& args)
{
    if (args.size() < 2) {
        return usageError(addUsage);
    }
    std::vector<Id> tracks;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto id = parseId(args[i]);
        if (!id) {
            return usageError(addUsage);
        }
        tracks.push_back(*id);
    }
    const auto created = groups.add(args[0], tracks);
    if (!created.ok()) {
        return created.error();
    }
    std::cout << "grupo " << created.value() << '\n';
    return Status{std::monostate{}};
}

Status removeGroup(IGroups& groups, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? groups.remove(*id) : usageError(removeUsage);
}

// "none" tira a faixa do grupo; qualquer outro valor é o id do grupo de destino.
Status moveToGroup(IGroups& groups, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(moveUsage);
    }
    if (args[1] == "none") {
        return groups.move(*track, std::nullopt);
    }
    const auto group = parseId(args[1]);
    return group ? groups.move(*track, *group) : usageError(moveUsage);
}
}  // namespace

void registerGroupCommands(CommandRegistry& registry, IGroups& groups)
{
    const auto help = addUsage + " | " + removeUsage + " | " + moveUsage;
    addSubcommands<IGroups>(registry, "group", help, groups,
                            {{"add", addGroup}, {"rm", removeGroup}, {"move", moveToGroup}});
}
}  // namespace daw
