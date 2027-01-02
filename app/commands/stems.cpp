#include "app/Subcommands.h"
#include "app/commands/Commands.h"
#include "core/ports/IStems.h"

#include <iostream>
#include <optional>
#include <string>
#include <utility>

namespace daw {
namespace {
const std::string sepUsage = "stems sep <clipe> [model=roformer_hybrid|htdemucs|htdemucs_6s|stem_fission|drumsep|vocals_split|guitar_split] [keep=vocals,drums,...] [mute=on|off] [gpu=on|off]";
const std::string statusUsage = "stems status";
const std::string cancelUsage = "stems cancel";
const std::string configUsage = "stems config [python=<caminho>] [script=<caminho do separar_stems.py>]";

// "chave=valor" -> (chave, valor); nullopt se não tem "=".
std::optional<std::pair<std::string, std::string>> keyValue(const std::string& text)
{
    const auto at = text.find('=');
    if (at == std::string::npos) {
        return std::nullopt;
    }
    return std::make_pair(text.substr(0, at), text.substr(at + 1));
}

std::vector<std::string> commaList(const std::string& text)
{
    std::vector<std::string> items;
    std::string current;
    for (const char c : text) {
        if (c == ',') {
            if (!current.empty()) items.push_back(current);
            current.clear();
        } else {
            current += c;
        }
    }
    if (!current.empty()) items.push_back(current);
    return items;
}

Status separate(IStems& stems, const Arguments& args)
{
    const auto clip = args.empty() ? std::nullopt : parseId(args[0]);
    if (!clip) {
        return usageError(sepUsage);
    }
    StemOptions options;
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto pair = keyValue(args[i]);
        if (!pair) {
            return usageError(sepUsage);
        }
        const auto& [key, value] = *pair;
        if (key == "model") {
            const auto model = stemModelFromName(value);
            if (!model) {
                return usageError(sepUsage);
            }
            options.model = *model;
        } else if (key == "keep") {
            options.keep = commaList(value);
        } else if (key == "mute") {
            const auto on = parseSwitch(value);
            if (!on) {
                return usageError(sepUsage);
            }
            options.muteOriginal = *on;
        } else if (key == "gpu") {
            const auto on = parseSwitch(value);
            if (!on) {
                return usageError(sepUsage);
            }
            options.gpu = *on;
        } else {
            return usageError(sepUsage);
        }
    }
    const auto started = stems.start(*clip, options);
    if (!started.ok()) {
        return started;
    }
    std::cout << "separação iniciada (stems status mostra o andamento)" << '\n';
    return Status{std::monostate{}};
}

Status printStatus(IStems& stems, const Arguments& args)
{
    if (!args.empty()) {
        return usageError(statusUsage);
    }
    const auto status = stems.status();
    const char* state = "parado";
    switch (status.state) {
    case StemState::idle: state = "parado"; break;
    case StemState::running: state = "separando"; break;
    case StemState::done: state = "pronto"; break;
    case StemState::failed: state = "erro"; break;
    case StemState::cancelled: state = "cancelado"; break;
    }
    std::cout << state << " " << static_cast<int>(status.progress * 100.0) << "% " << status.message;
    if (status.state == StemState::done) {
        std::cout << " grupo " << status.group;
    }
    std::cout << '\n';
    return Status{std::monostate{}};
}

Status cancelSeparation(IStems& stems, const Arguments& args)
{
    if (!args.empty()) {
        return usageError(cancelUsage);
    }
    return stems.cancel();
}

Status configure(IStems& stems, const Arguments& args)
{
    std::string python;
    std::string script;
    for (const auto& arg : args) {
        const auto pair = keyValue(arg);
        if (!pair) {
            return usageError(configUsage);
        }
        if (pair->first == "python") {
            python = pair->second;
        } else if (pair->first == "script") {
            script = pair->second;
        } else {
            return usageError(configUsage);
        }
    }
    return stems.configure(python, script);
}
}  // namespace

void registerStemCommands(CommandRegistry& registry, IStems& stems)
{
    const auto help = sepUsage + " | " + statusUsage + " | " + cancelUsage + " | " + configUsage;
    addSubcommands<IStems>(registry, "stems", help, stems,
                           {{"sep", separate}, {"status", printStatus}, {"cancel", cancelSeparation}, {"config", configure}});
}
}  // namespace daw
