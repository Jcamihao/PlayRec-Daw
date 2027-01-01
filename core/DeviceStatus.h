#pragma once

#include <string>

namespace daw {
// Placa em uso agora. Nome vazio: sem canal aberto naquele sentido. Taxa 0: sem áudio.
struct DeviceStatus {
    std::string output;
    std::string input;
    double sampleRate = 0.0;
    double cpu = 0.0;  // carga do áudio, de 0 a 1
};
}  // namespace daw
