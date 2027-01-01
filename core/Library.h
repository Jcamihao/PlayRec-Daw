#pragma once

#include "core/InstrumentChoice.h"

#include <algorithm>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

// Biblioteca do navegador: árvore de pastas de áudio, filtros, favoritos, marcadores e lugares. Sem JUCE.
namespace daw::library {
struct File {
    std::string name;  // sem extensão
    std::string path;
    double seconds = 0.0;
};

struct Folder {
    std::string name;
    std::string path;
    std::vector<Folder> folders;
    std::vector<File> files;
};

struct Line {
    int depth = 0;
    bool folder = false;
    bool open = false;
    std::string name;
    std::string path;
    double seconds = 0.0;
};

// Recebe o arquivo e o caminho relativo à raiz ("Bateria/Loops/groove_96").
using Keep = std::function<bool(const File&, const std::string&)>;

// "0:01": arredonda para cima, para nenhum som aparecer como 0:00.
inline std::string clock(double seconds)
{
    const int total = seconds <= 0.0 ? 0 : static_cast<int>(seconds + 0.999);
    const int rest = total % 60;
    return std::to_string(total / 60) + (rest < 10 ? ":0" : ":") + std::to_string(rest);
}

// Tags da lista de samples: pelo nome das pastas e do arquivo; "Curto" é até 2 s.
inline bool matchesTag(const std::string& tag, const std::string& relative, double seconds)
{
    if (tag == "Curto") {
        return seconds > 0.0 && seconds <= 2.0;
    }
    const auto key = searchKey(relative);
    const auto has = [&key](const char* word) { return key.find(word) != std::string::npos; };
    if (tag == "Bateria") {
        return has("bateria") || has("drum") || has("bumbo") || has("caixa") || has("prato") || has("kick") || has("snare");
    }
    if (tag == "Loop") {
        return has("loop") || has("groove");
    }
    if (tag == "Voz") {
        return has("voz") || has("vocal") || has("coro");
    }
    return false;
}

namespace detail {
inline bool walk(const Folder& folder, const std::string& relative, int depth, const std::set<std::string>& closed,
                 const Keep& keep, std::vector<Line>& out)
{
    bool any = false;
    for (const auto& child : folder.folders) {
        const bool open = keep != nullptr || closed.count(child.path) == 0;
        const std::size_t mark = out.size();
        out.push_back({depth, true, open, child.name, child.path, 0.0});
        bool found = false;
        if (open) {
            found = walk(child, relative + child.name + "/", depth + 1, closed, keep, out);
        }
        if (keep != nullptr && !found) {
            out.resize(mark);  // filtrando: pasta sem nada some
        } else {
            any = true;
        }
    }
    for (const auto& file : folder.files) {
        if (keep == nullptr || keep(file, relative + file.name)) {
            out.push_back({depth, false, false, file.name, file.path, file.seconds});
            any = true;
        }
    }
    return any;
}
}  // namespace detail

// Linhas visíveis do conteúdo de root (a própria raiz não aparece).
inline std::vector<Line> lines(const Folder& root, const std::set<std::string>& closed, const Keep& keep = nullptr)
{
    std::vector<Line> out;
    detail::walk(root, {}, 0, closed, keep, out);
    return out;
}

struct Mark {
    bool favourite = false;
    int colour = 0;  // token paleta-N; 0 = sem marcador
};

struct Settings {
    std::map<std::string, Mark> marks;                // chave: caminho do arquivo ou "inst:nome", "fx:nome"...
    std::optional<std::vector<std::string>> places;   // nullopt = lugares padrão
};

inline std::string write(const Settings& settings)
{
    std::string out;
    for (const auto& [key, mark] : settings.marks) {
        if (mark.favourite || mark.colour != 0) {
            out += std::string{"marca\t"} + (mark.favourite ? "1" : "0") + "\t" + std::to_string(mark.colour) + "\t" + key + "\n";
        }
    }
    if (settings.places) {
        out += "lugares\n";
        for (const auto& place : *settings.places) {
            out += "lugar\t" + place + "\n";
        }
    }
    return out;
}

// Linha que não se entende é ignorada: o arquivo pode ter sido editado à mão.
inline Settings read(const std::string& text)
{
    Settings settings;
    for (std::size_t from = 0; from < text.size();) {
        auto to = text.find('\n', from);
        to = to == std::string::npos ? text.size() : to;
        auto line = text.substr(from, to - from);
        from = to + 1;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (line == "lugares") {
            settings.places.emplace();
        } else if (line.rfind("lugar\t", 0) == 0 && line.size() > 6) {
            if (!settings.places) {
                settings.places.emplace();
            }
            settings.places->push_back(line.substr(6));
        } else if (line.rfind("marca\t", 0) == 0) {
            const auto second = line.find('\t', 6);
            const auto third = second == std::string::npos ? second : line.find('\t', second + 1);
            if (third == std::string::npos) {
                continue;
            }
            const auto colour = line.substr(second + 1, third - second - 1);
            if (colour.empty() || colour.size() > 3 || colour.find_first_not_of("0123456789") != std::string::npos) {
                continue;
            }
            settings.marks[line.substr(third + 1)] = {line.substr(6, second - 6) == "1", std::stoi(colour)};
        }
    }
    return settings;
}

// Grupo "Tipo" da lista de plugins, a partir da categoria do VST3 ("Fx|Dynamics").
inline std::string effectGroup(const std::string& category)
{
    const auto key = searchKey(category);
    const auto has = [&key](const char* word) { return key.find(word) != std::string::npos; };
    if (has("dynamics")) {
        return "Dinâmica";
    }
    if (has("eq") || has("filter")) {
        return "Equalização";
    }
    if (has("modulation")) {
        return "Modulação";
    }
    if (has("delay") || has("reverb")) {
        return "Tempo e espaço";
    }
    if (has("distortion")) {
        return "Distorção";
    }
    return "Utilitários";
}
}  // namespace daw::library
