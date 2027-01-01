#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>

namespace daw {
// MP3 pelo codificador do Windows (Media Foundation). Fora do Windows, open() falha.
class Mp3Writer {
public:
    // Taxa 44100 ou 48000; 1 ou 2 canais; kbps 192, 256 ou 320. nullptr: não foi possível criar.
    static std::unique_ptr<Mp3Writer> open(const std::filesystem::path& file, int sampleRate, int channels, int kbps);
    ~Mp3Writer();

    bool write(const std::int16_t* interleaved, int frames);
    bool finish();  // sem isto o arquivo fica incompleto

private:
    struct Impl;
    explicit Mp3Writer(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
}  // namespace daw
