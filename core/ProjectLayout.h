#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

// Pasta de um projeto: <Nome>/<Nome>.prc com tudo que ele usa em subpastas (criadas só quando há o que guardar).
namespace daw::layout {
inline constexpr const char* kRecordings = "Gravações";  // takes gravados
inline constexpr const char* kAudio = "Áudio";           // arquivos importados e consolidados
inline constexpr const char* kSamples = "Samples";       // drum rack, sampler e .sfz
inline constexpr const char* kModels = "Modelos";        // .nam e IR
inline constexpr const char* kExports = "Exportações";   // destino padrão do Exportar WAV

// Onde o projeto é gravado quando se escolhe `picked`: <pasta>/<Nome>/<Nome>.prc. Escolhendo de dentro de
// uma pasta já chamada <Nome>, não cria outra.
inline std::filesystem::path projectFileFor(const std::filesystem::path& picked)
{
    const auto lower = [](const std::filesystem::path& path) {
        auto text = path.u8string();
        std::transform(text.begin(), text.end(), text.begin(), [](char8_t c) {
            return c < 128 ? static_cast<char8_t>(std::tolower(static_cast<int>(c))) : c;
        });
        return text;
    };
    const auto name = picked.stem();
    auto file = name;
    file += ".prc";
    const auto parent = picked.parent_path();
    return lower(parent.filename()) == lower(name) ? parent / file : parent / name / file;
}

// Amostra de .sfz com caminho absoluto (o resto é relativo à pasta do .sfz, com "/").
inline bool isAbsoluteSample(const std::string& path)
{
    return (!path.empty() && path[0] == '/') || (path.size() > 1 && path[1] == ':');
}

// Quantas pastas acima da do .sfz as amostras relativas alcançam ("../x.wav" = 1). Copiar o .sfz essa
// quantidade de níveis mais fundo mantém os caminhos relativos dentro da pasta do projeto.
inline int levelsAbove(const std::vector<std::string>& samples)
{
    int lowest = 0;
    for (const auto& sample : samples) {
        if (isAbsoluteSample(sample)) {
            continue;
        }
        int depth = 0;
        std::size_t from = 0;
        while (from <= sample.size()) {
            const auto slash = std::min(sample.find('/', from), sample.size());
            const auto part = sample.substr(from, slash - from);
            if (part == "..") {
                lowest = std::min(lowest, --depth);
            } else if (!part.empty() && part != ".") {
                ++depth;
            }
            from = slash + 1;
        }
    }
    return -lowest;
}
}  // namespace daw::layout
