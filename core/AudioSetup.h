#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace daw {
// Tipo de driver de áudio. O nome é o que o console aceita (driver <nome>).
enum class DriverKind { Wasapi, WasapiLowLatency, Asio };

inline std::optional<DriverKind> parseDriver(const std::string& name)
{
    if (name == "wasapi") {
        return DriverKind::Wasapi;
    }
    if (name == "wasapi-ll") {
        return DriverKind::WasapiLowLatency;
    }
    if (name == "asio") {
        return DriverKind::Asio;
    }
    return std::nullopt;
}

inline std::string driverName(DriverKind kind)
{
    switch (kind) {
    case DriverKind::Wasapi:
        return "wasapi";
    case DriverKind::WasapiLowLatency:
        return "wasapi-ll";
    case DriverKind::Asio:
        return "asio";
    }
    return "";
}

inline std::string driverLabel(DriverKind kind)
{
    switch (kind) {
    case DriverKind::Wasapi:
        return "WASAPI";
    case DriverKind::WasapiLowLatency:
        return "WASAPI baixa latência";
    case DriverKind::Asio:
        return "ASIO";
    }
    return "";
}

// Latência em milissegundos a partir de amostras. Taxa inválida: 0.
inline double latencyMs(int samples, double sampleRate)
{
    return sampleRate > 0.0 ? samples * 1000.0 / sampleRate : 0.0;
}

// A placa aceita o valor exato? (buffer em amostras; taxa com tolerância de meio hertz)
inline bool supportsBuffer(const std::vector<int>& available, int samples)
{
    return std::find(available.begin(), available.end(), samples) != available.end();
}

inline bool supportsRate(const std::vector<double>& available, double hz)
{
    return std::any_of(available.begin(), available.end(),
                       [hz](double rate) { return std::fabs(rate - hz) < 0.5; });
}

// Estado do áudio em uso. Latências vêm do que o driver informa (amostras).
struct AudioSetup {
    DriverKind driver = DriverKind::Wasapi;
    std::string device;
    double sampleRate = 0.0;
    int bufferSize = 0;
    int inputLatencySamples = 0;
    int outputLatencySamples = 0;
    std::vector<int> bufferSizes;     // tamanhos aceitos pela placa agora
    std::vector<double> sampleRates;  // taxas aceitas pela placa agora
    bool hasControlPanel = false;     // o driver tem janela própria de configuração (ASIO)
};
}  // namespace daw
