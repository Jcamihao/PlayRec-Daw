#pragma once

#include <string>

namespace daw {
// O que o editor de clipe mostra além de ClipInfo. Tempos de fade em segundos.
struct ClipDetail {
    bool midi = false;
    bool looped = false;
    double gainDb = 0.0;   // só áudio
    double fadeIn = 0.0;   // só áudio
    double fadeOut = 0.0;  // só áudio
    bool followsTempo = false;  // só áudio
    std::string file;      // só áudio: caminho do arquivo (UTF-8)
    int sampleRate = 0;
    int bits = 0;
    int channels = 0;
};
}  // namespace daw
