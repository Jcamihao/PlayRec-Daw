#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IStepClips.h"

#include <iostream>

namespace daw {
namespace {
const std::string addUsage = "step add <faixa> <início> <passos 2..64> [tamanho do passo em batidas, padrão 0.25]";
const std::string rowUsage = "step row <clipe> <linha> <altura 0..127>";
const std::string setUsage = "step set <clipe> <linha> <passo> <on|off> [velocidade 1..127, padrão 100]";
const std::string listUsage = "step ls <clipe>";
constexpr double defaultStepLength = 0.25;  // semicolcheia
constexpr int defaultStepVelocity = 100;

Status addSteps(IStepClips& steps, const Arguments& args)
{
    const bool validCount = args.size() == 3 || args.size() == 4;
    const auto track = validCount ? parseId(args[0]) : std::nullopt;
    const auto at = validCount ? parseNumber(args[1]) : std::nullopt;
    const auto count = validCount ? parseInteger(args[2]) : std::nullopt;
    const auto length = args.size() == 4 ? parseNumber(args[3]) : std::optional<double>{defaultStepLength};
    if (!track || !at || !count || !length) {
        return usageError(addUsage);
    }
    const auto added = steps.add(*track, Beats{*at}, *count, Beats{*length});
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "clipe " << added.value() << '\n';
    return Status{std::monostate{}};
}

Status setRowPitch(IStepClips& steps, const Arguments& args)
{
    const auto clip = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto row = args.size() == 3 ? parseInteger(args[1]) : std::nullopt;
    const auto pitch = args.size() == 3 ? parseInteger(args[2]) : std::nullopt;
    if (!clip || !row || !pitch) {
        return usageError(rowUsage);
    }
    return steps.setPitch(*clip, *row, *pitch);
}

Status setStepCell(IStepClips& steps, const Arguments& args)
{
    const bool validCount = args.size() == 4 || args.size() == 5;
    const auto clip = validCount ? parseId(args[0]) : std::nullopt;
    const auto row = validCount ? parseInteger(args[1]) : std::nullopt;
    const auto step = validCount ? parseInteger(args[2]) : std::nullopt;
    const auto on = validCount ? parseSwitch(args[3]) : std::nullopt;
    const auto velocity = args.size() == 5 ? parseInteger(args[4]) : std::optional<int>{defaultStepVelocity};
    if (!clip || !row || !step || !on || !velocity) {
        return usageError(setUsage);
    }
    return steps.setStep(*clip, *row, *step, *on, *velocity);
}

Status printSteps(IStepClips& steps, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!clip) {
        return usageError(listUsage);
    }
    const auto rows = steps.list(*clip);
    if (!rows.ok()) {
        return rows.error();
    }
    int index = 0;
    for (const auto& row : rows.value()) {
        std::cout << "linha " << index++ << " altura " << row.pitch << " ";
        for (const auto& cell : row.cells) {
            std::cout << (cell.on ? '#' : '.');
        }
        std::cout << '\n';
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerStepCommands(CommandRegistry& registry, IStepClips& steps)
{
    const auto help = addUsage + " | " + rowUsage + " | " + setUsage + " | " + listUsage;
    addSubcommands<IStepClips>(registry, "step", help, steps,
                               {{"add", addSteps}, {"row", setRowPitch}, {"set", setStepCell}, {"ls", printSteps}});
}
}  // namespace daw
