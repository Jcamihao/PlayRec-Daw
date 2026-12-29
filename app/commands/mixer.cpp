#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IMixer.h"

namespace daw {
namespace {
using Toggle = Status (IMixer::*)(Id, bool);

std::optional<GainDb> parseGain(const std::string& text)
{
    const auto number = parseNumber(text);
    return number ? GainDb::from(*number) : std::nullopt;
}

void addGainCommands(CommandRegistry& registry, IMixer& mixer)
{
    const std::string gainUsage = "gain <id> <dB -100..+6>";
    registry.add("gain", gainUsage, [&mixer, gainUsage](const Arguments& args) {
        const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
        const auto gain = args.size() == 2 ? parseGain(args[1]) : std::nullopt;
        return id && gain ? mixer.setGain(*id, *gain) : usageError(gainUsage);
    });
    const std::string masterUsage = "master <dB -100..+6>";
    registry.add("master", masterUsage, [&mixer, masterUsage](const Arguments& args) {
        const auto gain = args.size() == 1 ? parseGain(args[0]) : std::nullopt;
        return gain ? mixer.setMasterGain(*gain) : usageError(masterUsage);
    });
}

void addPanCommand(CommandRegistry& registry, IMixer& mixer)
{
    const std::string usage = "pan <id> <-1..1>";
    registry.add("pan", usage, [&mixer, usage](const Arguments& args) {
        const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
        const auto number = args.size() == 2 ? parseNumber(args[1]) : std::nullopt;
        const auto pan = number ? Pan::from(*number) : std::nullopt;
        return id && pan ? mixer.setPan(*id, *pan) : usageError(usage);
    });
}

void addToggleCommand(CommandRegistry& registry, IMixer& mixer, const std::string& name, Toggle toggle)
{
    const auto usage = name + " <id> on|off";
    registry.add(name, usage, [&mixer, toggle, usage](const Arguments& args) {
        const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
        const auto enabled = args.size() == 2 ? parseSwitch(args[1]) : std::nullopt;
        return id && enabled ? (mixer.*toggle)(*id, *enabled) : usageError(usage);
    });
}
}  // namespace

void registerMixerCommands(CommandRegistry& registry, IMixer& mixer)
{
    addGainCommands(registry, mixer);
    addPanCommand(registry, mixer);
    addToggleCommand(registry, mixer, "mute", &IMixer::setMute);
    addToggleCommand(registry, mixer, "solo", &IMixer::setSolo);
}
}  // namespace daw
