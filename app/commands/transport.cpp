#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/ITransport.h"

#include <iostream>

namespace daw {
namespace {
using Operation = Status (ITransport::*)();
using Toggle = Status (ITransport::*)(bool);

void addSimpleCommand(CommandRegistry& registry, ITransport& transport, const std::string& name, Operation operation)
{
    registry.add(name, name, [&transport, operation, name](const Arguments& args) {
        return args.empty() ? (transport.*operation)() : usageError(name);
    });
}

void addToggleCommand(CommandRegistry& registry, ITransport& transport, const std::string& name, Toggle toggle)
{
    const auto usage = name + " on|off";
    registry.add(name, usage, [&transport, toggle, usage](const Arguments& args) {
        const auto enabled = args.size() == 1 ? parseSwitch(args[0]) : std::nullopt;
        return enabled ? (transport.*toggle)(*enabled) : usageError(usage);
    });
}

void addPositionCommands(CommandRegistry& registry, ITransport& transport)
{
    registry.add("seek", "seek <segundos>", [&transport](const Arguments& args) {
        const auto seconds = args.size() == 1 ? parseNumber(args[0]) : std::nullopt;
        return seconds ? transport.seek(Seconds{*seconds}) : usageError("seek <segundos>");
    });
    registry.add("pos", "pos", [&transport](const Arguments&) -> Status {
        const auto position = transport.position();
        if (!position.ok()) {
            return position.error();
        }
        std::cout << position.value().value << " s\n";
        return Status{std::monostate{}};
    });
}

void addTempoCommand(CommandRegistry& registry, ITransport& transport)
{
    registry.add("tempo", "tempo <bpm 20..300>", [&transport](const Arguments& args) {
        const auto number = args.size() == 1 ? parseNumber(args[0]) : std::nullopt;
        const auto bpm = number ? Bpm::from(*number) : std::nullopt;
        return bpm ? transport.setTempo(*bpm) : usageError("tempo <bpm 20..300>");
    });
}

void addLoopCommand(CommandRegistry& registry, ITransport& transport)
{
    const std::string usage = "loop on|off | loop <inicio> <fim> (em tempos)";
    registry.add("loop", usage, [&transport, usage](const Arguments& args) {
        if (args.size() == 1) {
            const auto enabled = parseSwitch(args[0]);
            return enabled ? transport.setLoopEnabled(*enabled) : usageError(usage);
        }
        if (args.size() == 2) {
            const auto from = parseNumber(args[0]);
            const auto to = parseNumber(args[1]);
            return from && to ? transport.setLoop(Beats{*from}, Beats{*to}) : usageError(usage);
        }
        return usageError(usage);
    });
}

void addCountInCommand(CommandRegistry& registry, ITransport& transport)
{
    registry.add("countin", "countin off|1|2 (compassos)", [&transport](const Arguments& args) {
        if (args.size() == 1) {
            if (args[0] == "off") {
                return transport.setCountIn(CountIn::off);
            }
            if (args[0] == "1") {
                return transport.setCountIn(CountIn::oneBar);
            }
            if (args[0] == "2") {
                return transport.setCountIn(CountIn::twoBars);
            }
        }
        return usageError("countin off|1|2");
    });
}
}  // namespace

void registerTransportCommands(CommandRegistry& registry, ITransport& transport)
{
    addSimpleCommand(registry, transport, "play", &ITransport::play);
    addSimpleCommand(registry, transport, "stop", &ITransport::stop);
    addSimpleCommand(registry, transport, "rec", &ITransport::record);
    addPositionCommands(registry, transport);
    addTempoCommand(registry, transport);
    addLoopCommand(registry, transport);
    addToggleCommand(registry, transport, "click", &ITransport::setMetronome);
    addCountInCommand(registry, transport);
}
}  // namespace daw
