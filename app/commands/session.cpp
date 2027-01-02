#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/ISession.h"
#include "core/ports/ITransport.h"

#include <iostream>

namespace daw {
namespace {
const std::string sceneUsage = "scene count <n>";
const std::string midiUsage = "slot midi <faixa> <cena> <duração>";
const std::string importUsage = "slot import <faixa> <cena> <arquivo>";
const std::string launchClipUsage = "launch clip <faixa> <cena>";
const std::string launchSceneUsage = "launch scene <cena>";
const std::string stopUsage = "stop | stop track <faixa> | stop all";
const std::string quantizeUsage = "quantize none|beat|bar|2bar|4bar | scene next on|off | launch next";

Status printCreated(const Result<Id>& created)
{
    if (!created.ok()) {
        return created.error();
    }
    std::cout << "clipe " << created.value() << '\n';
    return Status{std::monostate{}};
}

Status ensureScenes(ISession& session, const Arguments& args)
{
    const auto count = args.size() == 1 ? parseInteger(args[0]) : std::nullopt;
    return count ? session.ensureScenes(*count) : usageError(sceneUsage);
}

Status addMidiClip(ISession& session, const Arguments& args)
{
    const auto track = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto scene = args.size() == 3 ? parseInteger(args[1]) : std::nullopt;
    const auto length = args.size() == 3 ? parseNumber(args[2]) : std::nullopt;
    return track && scene && length ? printCreated(session.addMidiClip(*track, *scene, Beats{*length}))
                                    : usageError(midiUsage);
}

Status importClip(ISession& session, const Arguments& args)
{
    const auto track = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto scene = args.size() == 3 ? parseInteger(args[1]) : std::nullopt;
    return track && scene ? printCreated(session.importAudio(*track, *scene, toPath(args[2])))
                          : usageError(importUsage);
}

Status launchClip(ISession& session, const Arguments& args)
{
    const auto track = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto scene = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    return track && scene ? session.launchClip(*track, *scene) : usageError(launchClipUsage);
}

Status launchScene(ISession& session, const Arguments& args)
{
    const auto scene = args.size() == 1 ? parseInteger(args[0]) : std::nullopt;
    return scene ? session.launchScene(*scene) : usageError(launchSceneUsage);
}

// "stop" sozinho é o do transporte; com argumentos, para clipes da Session view.
void addStopCommand(CommandRegistry& registry, ISession& session, ITransport& transport)
{
    registry.add("stop", stopUsage, [&session, &transport](const Arguments& args) {
        if (args.empty()) {
            return transport.stop();
        }
        if (args.size() == 1 && args[0] == "all") {
            return session.stopAll();
        }
        const auto track = args.size() == 2 && args[0] == "track" ? parseId(args[1]) : std::nullopt;
        return track ? session.stopTrack(*track) : usageError(stopUsage);
    });
}

void addQuantizeCommand(CommandRegistry& registry, ISession& session)
{
    registry.add("quantize", quantizeUsage, [&session](const Arguments& args) {
        if (args.size() == 1) {
            if (args[0] == "none") {
                return session.setQuantisation(Quantisation::none);
            }
            if (args[0] == "beat") {
                return session.setQuantisation(Quantisation::beat);
            }
            if (args[0] == "bar") {
                return session.setQuantisation(Quantisation::bar);
            }
            if (args[0] == "2bar") {
                return session.setQuantisation(Quantisation::twoBars);
            }
            if (args[0] == "4bar") {
                return session.setQuantisation(Quantisation::fourBars);
            }
        }
        return usageError(quantizeUsage);
    });
}
Status advanceScene(ISession& session, const Arguments& args)
{
    const auto on = args.size() == 1 ? parseSwitch(args[0]) : std::nullopt;
    if (!on) {
        return usageError("scene next on|off");
    }
    session.setAdvanceOnLaunch(*on);
    return success();
}

Status launchNext(ISession& session, const Arguments& args)
{
    const auto status = args.empty() ? session.launchSelectedScene() : usageError("launch next");
    if (status.ok()) {
        std::cout << "cena escolhida " << session.selectedScene() << '\n';
    }
    return status;
}
}  // namespace

void registerSessionCommands(CommandRegistry& registry, ISession& session, ITransport& transport)
{
    addSubcommands<ISession>(registry, "scene", sceneUsage, session, {{"count", ensureScenes}, {"next", advanceScene}});
    addSubcommands<ISession>(registry, "slot", midiUsage + " | " + importUsage, session,
                             {{"midi", addMidiClip}, {"import", importClip}});
    addSubcommands<ISession>(registry, "launch", launchClipUsage + " | " + launchSceneUsage, session,
                             {{"clip", launchClip}, {"scene", launchScene}, {"next", launchNext}});
    addStopCommand(registry, session, transport);
    addQuantizeCommand(registry, session);
}
}  // namespace daw
