#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IClips.h"

#include <iostream>

namespace daw {
namespace {
const std::string importUsage = "clip import <faixa> <arquivo> <início>";
const std::string midiUsage = "clip midi <faixa> <início> <duração>";
const std::string moveUsage = "clip mv <clipe> <faixa> <início>";
const std::string splitUsage = "clip split <clipe> <posição>";
const std::string removeUsage = "clip rm <clipe>";
const std::string joinUsage = "clip join <clipe> <clipe> [...]";
const std::string listUsage = "clip ls";
const std::string infoUsage = "clip info <clipe>";
const std::string renameUsage = "clip nome <clipe> <nome>";
const std::string audioUsage = "clip audio <clipe> <ganho dB> <fade entrada s> <fade saída s>";
const std::string loopUsage = "clip loop <clipe> on|off";
const std::string trimUsage = "clip borda <clipe> <início> <duração>";
const std::string followUsage = "clip follow <clipe> on|off | clip follow import on|off";

std::optional<Beats> parseBeats(const std::string& text)
{
    const auto number = parseNumber(text);
    return number ? std::optional<Beats>{Beats{*number}} : std::nullopt;
}

Status printCreated(const Result<Id>& created)
{
    if (!created.ok()) {
        return created.error();
    }
    std::cout << "clipe " << created.value() << '\n';
    return Status{std::monostate{}};
}

Status importClip(IClips& clips, const Arguments& args)
{
    const auto track = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 3 ? parseBeats(args[2]) : std::nullopt;
    return track && at ? printCreated(clips.importAudio(*track, toPath(args[1]), *at)) : usageError(importUsage);
}

Status addMidiClip(IClips& clips, const Arguments& args)
{
    const auto track = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 3 ? parseBeats(args[1]) : std::nullopt;
    const auto length = args.size() == 3 ? parseBeats(args[2]) : std::nullopt;
    return track && at && length ? printCreated(clips.addMidi(*track, *at, *length)) : usageError(midiUsage);
}

Status moveClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto track = args.size() == 3 ? parseId(args[1]) : std::nullopt;
    const auto at = args.size() == 3 ? parseBeats(args[2]) : std::nullopt;
    return clip && track && at ? clips.move(*clip, *track, *at) : usageError(moveUsage);
}

Status splitClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 2 ? parseBeats(args[1]) : std::nullopt;
    return clip && at ? printCreated(clips.split(*clip, *at)) : usageError(splitUsage);
}

Status joinClips(IClips& clips, const Arguments& args)
{
    std::vector<Id> ids;
    for (const auto& arg : args) {
        const auto id = parseId(arg);
        if (!id) {
            return usageError(joinUsage);
        }
        ids.push_back(*id);
    }
    return ids.size() >= 2 ? printCreated(clips.consolidate(ids)) : usageError(joinUsage);
}

Status removeClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    return clip ? clips.remove(*clip) : usageError(removeUsage);
}

Status clipInfo(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!clip) {
        return usageError(infoUsage);
    }
    const auto detail = clips.detail(*clip);
    if (!detail.ok()) {
        return detail.error();
    }
    const auto& d = detail.value();
    std::cout << (d.midi ? "midi" : "audio") << " loop " << d.looped << " ganho " << d.gainDb << " fade " << d.fadeIn << ' '
              << d.fadeOut << ' ' << d.sampleRate << " Hz " << d.bits << " bits " << d.channels << " canais segue " << d.followsTempo << '\n';
    return Status{std::monostate{}};
}

Status renameClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    return clip ? clips.rename(*clip, args[1]) : usageError(renameUsage);
}

Status audioClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 4 ? parseId(args[0]) : std::nullopt;
    const auto gain = args.size() == 4 ? parseNumber(args[1]) : std::nullopt;
    const auto in = args.size() == 4 ? parseNumber(args[2]) : std::nullopt;
    const auto out = args.size() == 4 ? parseNumber(args[3]) : std::nullopt;
    return clip && gain && in && out ? clips.setAudio(*clip, *gain, *in, *out) : usageError(audioUsage);
}

Status loopClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    return clip && (args[1] == "on" || args[1] == "off") ? clips.setLooped(*clip, args[1] == "on") : usageError(loopUsage);
}

Status followClip(IClips& clips, const Arguments& args)
{
    const auto on = args.size() == 2 ? parseSwitch(args[1]) : std::nullopt;
    if (!on) {
        return usageError(followUsage);
    }
    if (args[0] == "import") {
        clips.setImportFollowsTempo(*on);
        return success();
    }
    const auto clip = parseId(args[0]);
    return clip ? clips.setFollowsTempo(*clip, *on) : usageError(followUsage);
}

Status trimClip(IClips& clips, const Arguments& args)
{
    const auto clip = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto at = args.size() == 3 ? parseBeats(args[1]) : std::nullopt;
    const auto length = args.size() == 3 ? parseBeats(args[2]) : std::nullopt;
    return clip && at && length ? clips.trim(*clip, *at, *length) : usageError(trimUsage);
}

Status printClips(IClips& clips, const Arguments& args)
{
    if (!args.empty()) {
        return usageError(listUsage);
    }
    const auto list = clips.list();
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& clip : list.value()) {
        std::cout << "id " << clip.id << " faixa " << clip.track << " \"" << clip.name << "\" início "
                  << clip.start.value << " duração " << clip.length.value;
        if (clip.scene) {
            std::cout << " cena " << *clip.scene;
        }
        if (clip.colour) {
            std::cout << " cor " << clip.colour->hex();
        }
        if (clip.take) {
            std::cout << " take " << *clip.take;
        }
        std::cout << '\n';
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerClipCommands(CommandRegistry& registry, IClips& clips)
{
    const auto help = importUsage + " | " + midiUsage + " | " + moveUsage + " | " + splitUsage + " | " + removeUsage
                      + " | " + listUsage + " | " + joinUsage + " | " + infoUsage + " | " + renameUsage + " | " + audioUsage + " | "
                      + loopUsage + " | " + trimUsage + " | " + followUsage;
    addSubcommands<IClips>(registry, "clip", help, clips,
                           {{"import", importClip},
                            {"midi", addMidiClip},
                            {"mv", moveClip},
                            {"split", splitClip},
                            {"rm", removeClip},
                            {"join", joinClips},
                            {"ls", printClips},
                            {"info", clipInfo},
                            {"nome", renameClip},
                            {"audio", audioClip},
                            {"loop", loopClip},
                            {"borda", trimClip},
                            {"follow", followClip}});
}
}  // namespace daw
