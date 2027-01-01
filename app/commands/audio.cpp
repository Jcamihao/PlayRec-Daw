#include "app/Arguments.h"
#include "app/CommandRegistry.h"
#include "app/commands/Commands.h"
#include "core/AudioSetup.h"
#include "core/ports/IAudioSetup.h"

#include <iomanip>
#include <iostream>
#include <sstream>

namespace daw {
namespace {
const std::string driverUsage = "driver <wasapi|wasapi-ll|asio>";
const std::string bufferUsage = "buffer [amostras]";
const std::string rateUsage = "rate [hz]";

std::string fixed(double value, int digits)
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(digits) << value;
    return out.str();
}

std::string joinSizes(const std::vector<int>& sizes)
{
    std::string out;
    for (const auto size : sizes) {
        out += (out.empty() ? "" : " ") + std::to_string(size);
    }
    return out;
}

std::string joinRates(const std::vector<double>& rates)
{
    std::string out;
    for (const auto rate : rates) {
        out += (out.empty() ? "" : " ") + fixed(rate, 0);
    }
    return out;
}

Status printDrivers(const IAudioSetup& audio)
{
    const auto list = audio.drivers();
    if (!list.ok()) {
        return list.error();
    }
    const auto now = audio.current();
    for (const auto kind : list.value()) {
        const bool active = now.ok() && now.value().driver == kind;
        std::cout << (active ? "* " : "  ") << driverName(kind) << "  " << driverLabel(kind) << "\n";
    }
    return Status{std::monostate{}};
}

Status printLatency(const IAudioSetup& audio)
{
    const auto now = audio.current();
    if (!now.ok()) {
        return now.error();
    }
    const auto& setup = now.value();
    std::cout << "driver: " << driverLabel(setup.driver) << "\n"
              << "placa: " << setup.device << "\n"
              << "buffer: " << setup.bufferSize << " amostras\n"
              << "taxa: " << fixed(setup.sampleRate, 0) << " Hz\n"
              << "latência de saída informada: " << setup.outputLatencySamples << " amostras ("
              << fixed(latencyMs(setup.outputLatencySamples, setup.sampleRate), 1) << " ms)\n"
              << "latência de entrada informada: " << setup.inputLatencySamples << " amostras ("
              << fixed(latencyMs(setup.inputLatencySamples, setup.sampleRate), 1) << " ms)\n";
    return Status{std::monostate{}};
}

Status printBuffer(const IAudioSetup& audio)
{
    const auto now = audio.current();
    if (!now.ok()) {
        return now.error();
    }
    std::cout << "buffer atual: " << now.value().bufferSize << " amostras\n"
              << "disponíveis: " << joinSizes(now.value().bufferSizes) << "\n";
    return Status{std::monostate{}};
}

Status printRate(const IAudioSetup& audio)
{
    const auto now = audio.current();
    if (!now.ok()) {
        return now.error();
    }
    std::cout << "taxa atual: " << fixed(now.value().sampleRate, 0) << " Hz\n"
              << "disponíveis: " << joinRates(now.value().sampleRates) << "\n";
    return Status{std::monostate{}};
}
}  // namespace

void registerAudioCommands(CommandRegistry& registry, IAudioSetup& audio)
{
    registry.add("drivers", "drivers", [&audio](const Arguments&) { return printDrivers(audio); });
    registry.add("driver", driverUsage, [&audio](const Arguments& args) {
        const auto kind = args.size() == 1 ? parseDriver(args[0]) : std::nullopt;
        if (!kind) {
            return usageError(driverUsage);
        }
        return audio.selectDriver(*kind);
    });
    registry.add("buffer", bufferUsage, [&audio](const Arguments& args) {
        if (args.empty()) {
            return printBuffer(audio);
        }
        const auto samples = args.size() == 1 ? parseInteger(args[0]) : std::nullopt;
        if (!samples) {
            return usageError(bufferUsage);
        }
        return audio.setBufferSize(*samples);
    });
    registry.add("rate", rateUsage, [&audio](const Arguments& args) {
        if (args.empty()) {
            return printRate(audio);
        }
        const auto hz = args.size() == 1 ? parseNumber(args[0]) : std::nullopt;
        if (!hz) {
            return usageError(rateUsage);
        }
        return audio.setSampleRate(*hz);
    });
    registry.add("latency", "latency", [&audio](const Arguments&) { return printLatency(audio); });
}
}  // namespace daw
