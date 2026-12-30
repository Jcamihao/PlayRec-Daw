#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IAutomation.h"

#include <iomanip>
#include <iostream>
#include <sstream>

namespace daw {
namespace {
const std::string lsUsage = "auto ls <faixa>";
const std::string selUsage = "auto sel <faixa> off|<número de auto ls>";
const std::string ptsUsage = "auto pts <faixa>";
const std::string addUsage = "auto add <faixa> <compasso> <0..1>";
const std::string mvUsage = "auto mv <faixa> <ponto> <compasso> <0..1>";
const std::string rmUsage = "auto rm <faixa> <ponto>";

std::string number(double value)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(3) << value;
    return out.str();
}

std::optional<AutomationPoint> parsePoint(const std::string& beats, const std::string& value)
{
    const auto at = parseNumber(beats);
    const auto level = parseNumber(value);
    if (!at || !level) {
        return std::nullopt;
    }
    return AutomationPoint{Beats{*at}, *level};
}

// Alvo selecionado com auto sel; erro se a faixa não tem alvo.
Result<AutomationTarget> selectedTarget(const IAutomation& automation, Id track)
{
    const auto selected = automation.selected(track);
    if (!selected.ok()) {
        return selected.error();
    }
    if (!selected.value()) {
        return Error{"nenhum alvo de automação (use auto sel)"};
    }
    return *selected.value();
}

Status ls(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(lsUsage);
    }
    const auto targets = automation.targets(*track);
    if (!targets.ok()) {
        return targets.error();
    }
    const auto selected = automation.selected(*track);
    if (!selected.ok()) {
        return selected.error();
    }
    for (std::size_t i = 0; i < targets.value().size(); ++i) {
        const auto& info = targets.value()[i];
        const bool active = selected.value() && *selected.value() == info.target;
        std::cout << (active ? "* " : "  ") << i << " \"" << info.name << "\"\n";
    }
    return Status{std::monostate{}};
}

Status sel(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(selUsage);
    }
    if (args[1] == "off") {
        return automation.select(*track, std::nullopt);
    }
    const auto index = parseInteger(args[1]);
    const auto targets = automation.targets(*track);
    if (!index || !targets.ok()) {
        return index ? targets.error() : usageError(selUsage);
    }
    if (*index < 0 || static_cast<std::size_t>(*index) >= targets.value().size()) {
        return Error{"alvo não encontrado (veja auto ls)"};
    }
    return automation.select(*track, targets.value()[static_cast<std::size_t>(*index)].target);
}

Status pts(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(ptsUsage);
    }
    const auto target = selectedTarget(automation, *track);
    if (!target.ok()) {
        return target.error();
    }
    const auto points = automation.points(*track, target.value());
    if (!points.ok()) {
        return points.error();
    }
    for (std::size_t i = 0; i < points.value().size(); ++i) {
        const auto& point = points.value()[i];
        std::cout << i << " compasso " << number(point.at.value) << " valor " << number(point.value) << '\n';
    }
    return Status{std::monostate{}};
}

Status add(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto point = args.size() == 3 ? parsePoint(args[1], args[2]) : std::nullopt;
    if (!track || !point) {
        return usageError(addUsage);
    }
    const auto target = selectedTarget(automation, *track);
    if (!target.ok()) {
        return target.error();
    }
    const auto index = automation.add(*track, target.value(), *point);
    if (!index.ok()) {
        return index.error();
    }
    std::cout << "ponto " << index.value() << '\n';
    return Status{std::monostate{}};
}

Status mv(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 4 ? parseId(args[0]) : std::nullopt;
    const auto index = args.size() == 4 ? parseInteger(args[1]) : std::nullopt;
    const auto point = args.size() == 4 ? parsePoint(args[2], args[3]) : std::nullopt;
    if (!track || !index || !point) {
        return usageError(mvUsage);
    }
    const auto target = selectedTarget(automation, *track);
    if (!target.ok()) {
        return target.error();
    }
    const auto moved = automation.move(*track, target.value(), *index, *point);
    if (!moved.ok()) {
        return moved.error();
    }
    std::cout << "ponto " << moved.value() << '\n';
    return Status{std::monostate{}};
}

Status rm(IAutomation& automation, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto index = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    if (!track || !index) {
        return usageError(rmUsage);
    }
    const auto target = selectedTarget(automation, *track);
    if (!target.ok()) {
        return target.error();
    }
    return automation.remove(*track, target.value(), *index);
}
}  // namespace

void registerAutomationCommands(CommandRegistry& registry, IAutomation& automation)
{
    const std::string help = "auto ls|sel|pts|add|mv|rm ...";
    addSubcommands<IAutomation>(registry, "auto", help, automation,
                                {{"ls", &ls}, {"sel", &sel}, {"pts", &pts}, {"add", &add}, {"mv", &mv}, {"rm", &rm}});
}
}  // namespace daw
