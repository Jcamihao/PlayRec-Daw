#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IInstruments.h"

#include <chrono>
#include <iostream>
#include <thread>

namespace daw {
namespace {
const std::string help = "inst <add|escolher|atual|pad|setpad|sfz|set|ls> (instrumentos)";

Status addInstrument(IInstruments& instruments, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    if (!track || (args[1] != "drum" && args[1] != "sfz")) {
        return usageError("inst add <faixa> <drum|sfz>");
    }
    const auto added = instruments.add(*track, args[1] == "drum" ? InstrumentKind::drumRack : InstrumentKind::sfz);
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "instrumento " << added.value() << '\n';
    return Status{std::monostate{}};
}

Status setPadSample(IInstruments& instruments, const Arguments& args)
{
    const auto id = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto pad = args.size() == 3 ? parseInteger(args[1]) : std::nullopt;
    return id && pad ? instruments.setPadSample(*id, *pad, toPath(args[2])) : usageError("inst pad <id> <0..15> <arquivo>");
}

Status setPadValue(IInstruments& instruments, const Arguments& args)
{
    const auto id = args.size() == 4 ? parseId(args[0]) : std::nullopt;
    const auto pad = args.size() == 4 ? parseInteger(args[1]) : std::nullopt;
    const auto value = args.size() == 4 ? parseNumber(args[3]) : std::nullopt;
    return id && pad && value ? instruments.setPad(*id, *pad, args[2], *value)
                              : usageError("inst setpad <id> <0..15> <volume|pan|tune|mute> <valor>");
}

Status setSfz(IInstruments& instruments, const Arguments& args)
{
    const auto id = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    return id ? instruments.setSfz(*id, toPath(args[1])) : usageError("inst sfz <id> <arquivo.sfz>");
}

Status setValue(IInstruments& instruments, const Arguments& args)
{
    const auto id = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto value = args.size() == 3 ? parseNumber(args[2]) : std::nullopt;
    return id && value ? instruments.setValue(*id, args[1], *value) : usageError("inst set <id> <chave> <valor>");
}

Status choose(IInstruments& instruments, const Arguments& args)
{
    const auto usage = "inst escolher <faixa> <drum|sfz|nenhum|vst> [identificador]";
    const auto track = args.size() == 2 || args.size() == 3 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError(usage);
    }
    InstrumentChoice choice;
    if (args[1] == "drum" || args[1] == "sfz") {
        choice = builtInInstrument(args[1] == "drum" ? InstrumentSource::drumRack : InstrumentSource::sfz);
    } else if (args[1] == "vst" && args.size() == 3) {
        choice = {InstrumentSource::vst, args[2], args[2]};
    } else if (args[1] != "nenhum") {
        return usageError(usage);
    }
    return instruments.choose(*track, choice);
}

Status current(IInstruments& instruments, const Arguments& args)
{
    const auto track = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!track) {
        return usageError("inst atual <faixa>");
    }
    const auto found = instruments.current(*track);
    std::cout << "atual " << found.id << ' ' << found.name << '\n';
    return Status{std::monostate{}};
}

// Espera a carga terminar antes de listar.
Status list(IInstruments& instruments, const Arguments& args)
{
    const auto id = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!id) {
        return usageError("inst ls <id>");
    }
    auto info = instruments.info(*id);
    for (int i = 0; i < 500 && info.ok() && info.value().busy; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds{10});
        info = instruments.info(*id);
    }
    if (!info.ok()) {
        return info.error();
    }
    const auto& value = info.value();
    if (value.kind == InstrumentKind::drumRack) {
        for (int pad = 0; pad < kDrumPads; ++pad) {
            const auto& p = value.pads[static_cast<std::size_t>(pad)];
            if (!p.file.empty()) {
                std::cout << "pad " << pad << (p.missing ? " ausente" : " ok") << " volume " << p.volume << " mudo " << p.mute << '\n';
            }
        }
    } else {
        const char* const states[] = {"vazio", "carregando", "ok", "parcial", "ausente", "invalido"};
        std::cout << "sfz " << states[static_cast<int>(value.state)] << " teclas " << value.keys << " faltam "
                  << value.missingSamples << '\n';
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerInstrumentCommands(CommandRegistry& registry, IInstruments& instruments)
{
    addSubcommands<IInstruments>(registry, "inst", help, instruments,
                                 {{"add", addInstrument},
                                  {"pad", setPadSample},
                                  {"setpad", setPadValue},
                                  {"sfz", setSfz},
                                  {"set", setValue},
                                  {"ls", list},
                                  {"escolher", choose},
                                  {"atual", current}});
}
}  // namespace daw
