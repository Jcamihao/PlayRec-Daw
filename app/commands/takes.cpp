#include "app/Arguments.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/ITakes.h"

#include <iostream>
#include <optional>

namespace daw {
namespace {
const std::string listUsage = "take ls <faixa>";
const std::string useUsage = "take use <take> [<início> <duração>]";
const std::string renameUsage = "take rename <take> <nome>";
const std::string removeUsage = "take rm <take>";

std::optional<Beats> parseBeats(const std::string& text)
{
    const auto number = parseNumber(text);
    return number ? std::optional<Beats>{Beats{*number}} : std::nullopt;
}

Status printTakes(ITakes& takes, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(listUsage);
    }
    const auto list = takes.list(*track);
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& take : list.value()) {
        std::cout << "id " << take.id << " \"" << take.name << "\" início " << take.start.value << " duração "
                  << take.length.value;
        for (std::size_t index = 0; index < take.uses.size(); ++index) {
            const auto& use = take.uses[index];
            std::cout << (index == 0 ? " no comp " : ", ") << use.start.value << "-"
                      << use.start.value + use.length.value;
        }
        std::cout << '\n';
    }
    return Status{std::monostate{}};
}

Status useTake(ITakes& takes, const Arguments& args)
{
    if (args.size() != 1 && args.size() != 3) {
        return usageError(useUsage);
    }
    const auto id = parseId(args[0]);
    if (!id) {
        return usageError(useUsage);
    }
    if (args.size() == 1) {
        return takes.use(*id, std::nullopt);
    }
    const auto start = parseBeats(args[1]);
    const auto length = parseBeats(args[2]);
    if (!start || !length) {
        return usageError(useUsage);
    }
    return takes.use(*id, Span{*start, *length});
}

Status renameTake(ITakes& takes, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    return id ? takes.rename(*id, args[1]) : usageError(renameUsage);
}

Status removeTake(ITakes& takes, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return id ? takes.remove(*id) : usageError(removeUsage);
}
}  // namespace

void registerTakeCommands(CommandRegistry& registry, ITakes& takes)
{
    const auto help = listUsage + " | " + useUsage + " | " + renameUsage + " | " + removeUsage;
    addSubcommands<ITakes>(registry, "take", help, takes,
                           {{"ls", printTakes}, {"use", useTake}, {"rename", renameTake}, {"rm", removeTake}});
}
}  // namespace daw
