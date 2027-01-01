#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/INotes.h"

#include <iostream>

namespace daw {
namespace {
const std::string addUsage = "note add <clipe> <altura 0..127> <início> <duração> [velocidade 1..127]";
const std::string setUsage = "note set <clipe> <nota> <altura> <início> <duração> <velocidade>";
const std::string removeUsage = "note rm <clipe> <nota>";
const std::string listUsage = "note ls <clipe>";
const std::string quantiseUsage = "note quantise <clipe> <grade em batidas> [força 0..1]";
const std::string transposeUsage = "note transpose <clipe> <semitons>";
const std::string scaleUsage = "note scale <clipe> <raiz 0..11, 0 = dó> <major|minor|harmonic-minor|dorian|mixolydian|pentatonic|minor-pentatonic>";
const std::string humaniseUsage = "note humanise <clipe> <variação de tempo em batidas> <variação de velocidade 0..127> [semente]";
constexpr int defaultVelocity = 100;

// Lê "<altura> <início> <duração> [velocidade]" a partir de args[first].
std::optional<Note> parseNote(const Arguments& args, std::size_t first, Id id)
{
    const auto pitchNumber = parseInteger(args[first]);
    const auto start = parseNumber(args[first + 1]);
    const auto length = parseNumber(args[first + 2]);
    const auto velocityNumber = args.size() > first + 3 ? parseInteger(args[first + 3])
                                                        : std::optional<int>{defaultVelocity};
    const auto pitch = pitchNumber ? Pitch::from(*pitchNumber) : std::nullopt;
    const auto velocity = velocityNumber ? Velocity::from(*velocityNumber) : std::nullopt;
    if (!pitch || !velocity || !start || !length) {
        return std::nullopt;
    }
    return Note{id, *pitch, Beats{*start}, Beats{*length}, *velocity};
}

Status addNote(INotes& notes, const Arguments& args)
{
    const bool validCount = args.size() == 4 || args.size() == 5;
    const auto clip = validCount ? parseId(args[0]) : std::nullopt;
    const auto note = validCount ? parseNote(args, 1, Id{}) : std::nullopt;
    if (!clip || !note) {
        return usageError(addUsage);
    }
    const auto added = notes.add(*clip, *note);
    if (!added.ok()) {
        return added.error();
    }
    std::cout << "nota " << added.value() << '\n';
    return Status{std::monostate{}};
}

Status setNote(INotes& notes, const Arguments& args)
{
    const auto clip = args.size() == 6 ? parseId(args[0]) : std::nullopt;
    const auto id = args.size() == 6 ? parseId(args[1]) : std::nullopt;
    const auto note = clip && id ? parseNote(args, 2, *id) : std::nullopt;
    return note ? notes.update(*clip, *note) : usageError(setUsage);
}

Status removeNote(INotes& notes, const Arguments& args)
{
    const auto clip = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto note = args.size() == 2 ? parseId(args[1]) : std::nullopt;
    return clip && note ? notes.remove(*clip, *note) : usageError(removeUsage);
}

Status quantiseNotes(INotes& notes, const Arguments& args)
{
    const bool validCount = args.size() == 2 || args.size() == 3;
    const auto clip = validCount ? parseId(args[0]) : std::nullopt;
    const auto grid = validCount ? parseNumber(args[1]) : std::nullopt;
    const auto strength = args.size() == 3 ? parseNumber(args[2]) : std::optional<double>{1.0};
    if (!clip || !grid || !strength) {
        return usageError(quantiseUsage);
    }
    return notes.quantise(*clip, Beats{*grid}, *strength);
}

Status transposeNotes(INotes& notes, const Arguments& args)
{
    const auto clip = args.size() == 2 ? parseId(args[0]) : std::nullopt;
    const auto semitones = args.size() == 2 ? parseInteger(args[1]) : std::nullopt;
    if (!clip || !semitones) {
        return usageError(transposeUsage);
    }
    return notes.transpose(*clip, *semitones);
}

Status humaniseNotes(INotes& notes, const Arguments& args)
{
    const bool validCount = args.size() == 3 || args.size() == 4;
    const auto clip = validCount ? parseId(args[0]) : std::nullopt;
    const auto timing = validCount ? parseNumber(args[1]) : std::nullopt;
    const auto velocity = validCount ? parseInteger(args[2]) : std::nullopt;
    const auto seed = args.size() == 4 ? parseId(args[3]) : std::optional<Id>{1};
    if (!clip || !timing || !velocity || !seed) {
        return usageError(humaniseUsage);
    }
    return notes.humanise(*clip, Beats{*timing}, *velocity, *seed);
}

Status scaleNotes(INotes& notes, const Arguments& args)
{
    const auto clip = args.size() == 3 ? parseId(args[0]) : std::nullopt;
    const auto root = args.size() == 3 ? parseInteger(args[1]) : std::nullopt;
    const auto type = args.size() == 3 ? scaleFromName(args[2]) : std::nullopt;
    if (!clip || !root || *root < 0 || *root > 11 || !type) {
        return usageError(scaleUsage);
    }
    return notes.snapToScale(*clip, *root, *type);
}

Status printNotes(INotes& notes, const Arguments& args)
{
    const auto clip = args.size() == 1 ? parseId(args[0]) : std::nullopt;
    if (!clip) {
        return usageError(listUsage);
    }
    const auto list = notes.list(*clip);
    if (!list.ok()) {
        return list.error();
    }
    for (const auto& note : list.value()) {
        std::cout << "id " << note.id << " altura " << note.pitch.value() << " início " << note.start.value
                  << " duração " << note.length.value << " velocidade " << note.velocity.value() << '\n';
    }
    return Status{std::monostate{}};
}
}  // namespace

void registerNoteCommands(CommandRegistry& registry, INotes& notes)
{
    const auto help = addUsage + " | " + setUsage + " | " + removeUsage + " | " + listUsage + " | " + quantiseUsage
        + " | " + transposeUsage + " | " + humaniseUsage + " | " + scaleUsage;
    addSubcommands<INotes>(registry, "note", help, notes,
                           {{"add", addNote}, {"set", setNote}, {"rm", removeNote}, {"ls", printNotes},
                            {"quantise", quantiseNotes}, {"transpose", transposeNotes}, {"humanise", humaniseNotes}, {"scale", scaleNotes}});
}
}  // namespace daw
