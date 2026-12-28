#include "app/CommandRegistry.h"
#include "app/ConsoleInput.h"
#include "app/commands/Commands.h"
#include "engine/Backend.h"

#include <iostream>

int main()
{
    daw::useUtf8Console();

    daw::Backend backend;
    daw::CommandRegistry registry;
    daw::registerProjectCommands(registry, backend.project());
    daw::registerTransportCommands(registry, backend.transport());
    daw::registerHistoryCommands(registry, backend.history());
    daw::registerDeviceCommands(registry, backend.devices());
    daw::registerTrackCommands(registry, backend.tracks());
    daw::registerMixerCommands(registry, backend.mixer());
    daw::registerClipCommands(registry, backend.clips());
    daw::registerNoteCommands(registry, backend.notes());

    std::cout << "DAW: help lista os comandos" << std::endl;
    registry.run(backend.eventLoop());
    return 0;
}
