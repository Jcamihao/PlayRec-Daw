#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IDevices.h"

#include <iostream>

namespace daw {
namespace {
using Selection = Status (IDevices::*)(const std::string&);

void addSelectionCommand(CommandRegistry& registry, IDevices& devices, const std::string& name, Selection selection)
{
    const auto usage = name + " <nome do dispositivo>";
    registry.add(name, usage, [&devices, selection, usage](const Arguments& args) {
        return args.size() == 1 ? (devices.*selection)(args[0]) : usageError(usage);
    });
}

Status printDevices(const IDevices& devices)
{
    const auto list = devices.list();
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& device : list.value()) {
        std::cout << (device.midi ? "midi " : "audio ") << (device.input ? "in  " : "out ")
                  << '"' << device.name << "\"\n";
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerDeviceCommands(CommandRegistry& registry, IDevices& devices)
{
    registry.add("devices", "devices", [&devices](const Arguments&) { return printDevices(devices); });
    addSelectionCommand(registry, devices, "out", &IDevices::selectOutput);
    addSelectionCommand(registry, devices, "in", &IDevices::selectInput);
    addSelectionCommand(registry, devices, "midiin", &IDevices::enableMidiInput);
}
}  // namespace daw
