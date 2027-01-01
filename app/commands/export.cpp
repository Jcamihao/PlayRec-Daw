#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/ports/IExporter.h"
#include "core/ports/ITracks.h"

#include <algorithm>
#include <iostream>
#include <sstream>

namespace daw {
namespace {
const std::string usage =
    "export <arquivo.wav> | export <arquivo> [--formato wav|flac|mp3] [--bits 16|24|32] [--kbps 192|256|320] "
    "[--taxa hz] [--origem master|todas|id,id] [--trecho 1.1.1 3.1.1] [--cauda] [--mono] [--normalizar] "
    "[--sem-dither] [--substituir] [--cancelar-em 0..1]";

std::string utf8(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

struct Options {
    ExportRequest request;
    std::string origin = "master";
    std::optional<double> cancelAt;
};

std::optional<Options> parse(const Arguments& args)
{
    Options options;
    auto& request = options.request;
    request.tail = false;
    const auto file = toPath(args[0]);
    const auto extension = utf8(file.extension());
    if (const auto format = exporting::formatFromName(extension.empty() ? "" : extension.substr(1))) {
        request.encoding.format = *format;
    }
    for (std::size_t i = 1; i < args.size(); ++i) {
        const auto& name = args[i];
        if (name == "--cauda") {
            request.tail = true;
        } else if (name == "--mono") {
            request.encoding.mono = true;
        } else if (name == "--normalizar") {
            request.normalise = true;
        } else if (name == "--sem-dither") {
            request.encoding.dither = false;
        } else if (name == "--substituir") {
            request.overwrite = true;
        } else if (i + 1 >= args.size()) {
            return std::nullopt;
        } else if (name == "--formato") {
            const auto format = exporting::formatFromName(args[++i]);
            if (!format) {
                return std::nullopt;
            }
            request.encoding.format = *format;
        } else if (name == "--origem") {
            options.origin = args[++i];
        } else if (name == "--cancelar-em") {
            options.cancelAt = parseNumber(args[++i]);
        } else if (name == "--trecho") {
            const auto from = exporting::parsePosition(args[++i]);
            const auto to = i + 1 < args.size() ? exporting::parsePosition(args[++i]) : std::nullopt;
            if (!from || !to) {
                return std::nullopt;
            }
            request.fromBeat = *from;
            request.toBeat = *to;
        } else {
            const auto value = parseInteger(args[++i]);
            if (!value) {
                return std::nullopt;
            }
            if (name == "--bits") {
                request.encoding.bits = *value;
            } else if (name == "--kbps") {
                request.encoding.kbps = *value;
            } else if (name == "--taxa") {
                request.encoding.sampleRate = *value;
            } else {
                return std::nullopt;
            }
        }
    }
    return options;
}

// Um item no Master, ou um por faixa: "<nome>, <número> <faixa>.<ext>" ao lado do arquivo pedido.
Status addItems(Options& options, const std::filesystem::path& file, ITracks& tracks)
{
    auto& request = options.request;
    if (options.origin == "master") {
        request.items.push_back({std::nullopt, file});
        return Status{std::monostate{}};
    }
    std::vector<Id> wanted;
    if (options.origin != "todas") {
        std::istringstream list(options.origin);
        for (std::string part; std::getline(list, part, ',');) {
            const auto id = parseId(part);
            if (!id) {
                return usageError(usage);
            }
            wanted.push_back(*id);
        }
    }
    const auto all = tracks.list();
    if (!all.ok()) {
        return Error{all.error().message};
    }
    int number = 0;
    for (const auto& track : all.value()) {
        if (track.kind == TrackKind::group) {
            continue;
        }
        ++number;
        if (options.origin == "todas" || std::find(wanted.begin(), wanted.end(), track.id) != wanted.end()) {
            const auto name = exporting::trackFileName(utf8(file.stem()), number, track.name, request.encoding.format);
            request.items.push_back({track.id, file.parent_path() / toPath(name)});
        }
    }
    return request.items.empty() ? Status{Error{"faixa não encontrada"}} : Status{std::monostate{}};
}

Status run(IExporter& exporter, const Options& options)
{
    const auto started = exporter.start(options.request);
    if (!started.ok()) {
        return started;
    }
    for (;;) {
        const auto progress = exporter.step();
        switch (progress.state) {
            case ExportProgress::State::running:
                if (options.cancelAt && progress.fraction >= *options.cancelAt) {
                    exporter.cancel();
                    std::cout << "cancelado" << std::endl;
                    return Status{std::monostate{}};
                }
                break;
            case ExportProgress::State::done:
                for (const auto& item : options.request.items) {
                    std::cout << "arquivo: " << utf8(item.file) << std::endl;
                }
                std::cout << "bytes: " << progress.bytes << std::endl;
                std::cout << "pontos acima de 0 dB: " << progress.overPoints << std::endl;
                return Status{std::monostate{}};
            case ExportProgress::State::failed: return Error{progress.error};
            case ExportProgress::State::idle: return Error{"exportação interrompida"};
        }
    }
}
}  // namespace

void registerExportCommands(CommandRegistry& registry, IExporter& exporter, ITracks& tracks)
{
    registry.add("export", usage, [&exporter, &tracks](const Arguments& args) -> Status {
        if (args.size() == 1) {
            return exporter.exportWav(toPath(args[0]));  // uso antigo: WAV 24 bits, sem cauda
        }
        auto options = args.empty() ? std::nullopt : parse(args);
        if (!options) {
            return usageError(usage);
        }
        const auto items = addItems(*options, toPath(args[0]), tracks);
        return items.ok() ? run(exporter, *options) : items;
    });
}
}  // namespace daw
