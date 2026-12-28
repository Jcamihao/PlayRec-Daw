#pragma once

namespace daw {
class CommandRegistry;
class IDevices;
class IHistory;
class IProject;
class ITransport;

void registerProjectCommands(CommandRegistry& registry, IProject& project);
void registerTransportCommands(CommandRegistry& registry, ITransport& transport);
void registerHistoryCommands(CommandRegistry& registry, IHistory& history);
void registerDeviceCommands(CommandRegistry& registry, IDevices& devices);
}  // namespace daw
