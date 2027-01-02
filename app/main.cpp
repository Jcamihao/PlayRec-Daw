#include "app/CommandRegistry.h"
#include "app/ConsoleInput.h"
#include "app/commands/Commands.h"
#include "core/PortMapTargets.h"
#include "engine/Backend.h"
#include "engine/PluginScan.h"

#include <iostream>
#include <string>

int main(int argc, char* argv[])
{
    // Argumentos só chegam do processo pai no scan de plugins.
    std::string commandLine;
    for (int i = 1; i < argc; ++i) {
        commandLine += (i > 1 ? " " : "") + std::string{argv[i]};
    }
    if (daw::runPluginScanWorker(commandLine)) {
        return 0;
    }
    daw::useUtf8Console();

    daw::Backend backend{commandLine != "--sem-audio"};  // testes: nenhum dispositivo de áudio
    daw::CommandRegistry registry;
    daw::PortMapTargets mapTargets{backend.transport(), backend.tracks(), backend.mixer(), backend.session()};
    daw::MapRouter router{mapTargets};
    backend.devices().setMidiListener([&router](const daw::MidiEvent& event) { router.midi(event); });
    daw::registerProjectCommands(registry, backend.project());
    daw::registerTransportCommands(registry, backend.transport());
    daw::registerHistoryCommands(registry, backend.history());
    daw::registerDeviceCommands(registry, backend.devices());
    daw::registerAudioCommands(registry, backend.audioSetup());
    daw::registerTrackCommands(registry, backend.tracks(), backend.devices());
    daw::registerGroupCommands(registry, backend.groups());
    daw::registerColourCommands(registry, backend.tracks(), backend.clips());
    daw::registerMixerCommands(registry, backend.mixer());
    daw::registerLevelCommands(registry, backend.levels(), backend.tracks());
    daw::registerAutomationCommands(registry, backend.automation());
    daw::registerClipCommands(registry, backend.clips());
    daw::registerClipboardCommands(registry, backend.clipboard());
    daw::registerTakeCommands(registry, backend.takes());
    daw::registerNoteCommands(registry, backend.notes());
    daw::registerStepCommands(registry, backend.stepClips());
    daw::registerSamplerCommands(registry, backend.samplers());
    daw::registerInstrumentCommands(registry, backend.instruments());
    daw::registerStemCommands(registry, backend.stems());
    daw::registerPluginCommands(registry, backend.plugins());
    daw::registerEffectCommands(registry, backend.effects());
    daw::registerTimbreCommands(registry, backend.timbres());
    daw::registerSessionCommands(registry, backend.session(), backend.transport());
    daw::registerExportCommands(registry, backend.exporter(), backend.tracks());
    daw::registerMappingCommands(registry, router, backend.transport());

    std::cout << "DAW: help lista os comandos" << std::endl;
    registry.run(backend.eventLoop());
    backend.devices().setMidiListener({});
    // Fim da entrada (inclusive Ctrl+Z+Enter no Windows) e quit! saem sem salvar.
    if (backend.project().hasUnsavedChanges()) {
        std::cerr << "aviso: alterações não salvas foram descartadas" << std::endl;
    }
    return 0;
}
