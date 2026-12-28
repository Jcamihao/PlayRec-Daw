#pragma once

namespace daw {
class CommandRegistry;
class IDevices;
class IHistory;
class IMixer;
class IProject;
class ITracks;
class ITransport;

void registerProjectCommands(CommandRegistry& registry, IProject& project);
void registerTransportCommands(CommandRegistry& registry, ITransport& transport);
void registerHistoryCommands(CommandRegistry& registry, IHistory& history);
void registerDeviceCommands(CommandRegistry& registry, IDevices& devices);
void registerTrackCommands(CommandRegistry& registry, ITracks& tracks);
void registerMixerCommands(CommandRegistry& registry, IMixer& mixer);
}  // namespace daw
