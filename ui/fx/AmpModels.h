#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

// Biblioteca de modelos do amp (.nam), sem JUCE (testada em tests/amp_models_test.cpp).
// Pasta: Documentos/PlayRec DAW/Modelos. Cada subpasta vira um grupo; os modelos da raiz vêm primeiro.
namespace daw::ui::nam {

inline constexpr const char* kLibraryFolder = "PlayRec DAW/Modelos";  // dentro da pasta de documentos

struct ModelItem {
    std::string group;  // subpasta a partir da raiz, com '/'; vazio = raiz
    std::string name;   // nome do arquivo sem ".nam"
    std::string path;   // caminho completo, como o sistema entrega
};

// Minúsculas de ASCII. Acentos não são dobrados (sem ICU).
inline std::string fold(std::string s)
{
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return s;
}

inline std::string slashes(std::string s)
{
    std::replace(s.begin(), s.end(), '\\', '/');
    return s;
}

inline std::string trim(const std::string& s)
{
    const auto first = s.find_first_not_of(" \t");
    if (first == std::string::npos) {
        return {};
    }
    return s.substr(first, s.find_last_not_of(" \t") - first + 1);
}

// true se path está dentro de root (\ e / tanto faz; sem diferença de maiúscula). A própria pasta não conta.
inline bool isInside(const std::string& root, const std::string& path)
{
    const std::string r = fold(slashes(root));
    const std::string p = fold(slashes(path));
    return p.size() > r.size() + 1 && p.compare(0, r.size(), r) == 0 && p[r.size()] == '/';
}

// Arquivo .nam dentro de root vira item. Fora da raiz, sem .nam ou sem nome: nada.
inline std::optional<ModelItem> makeItem(const std::string& root, const std::string& path)
{
    if (!isInside(root, path)) {
        return std::nullopt;
    }
    const std::string p = slashes(path);
    const std::string rel = p.substr(slashes(root).size() + 1);
    const auto slash = rel.rfind('/');
    const std::string file = slash == std::string::npos ? rel : rel.substr(slash + 1);
    const std::size_t ext = file.size() - 4;
    if (file.size() <= 4 || fold(file.substr(ext)) != ".nam") {
        return std::nullopt;
    }
    return ModelItem{slash == std::string::npos ? std::string{} : rel.substr(0, slash), file.substr(0, ext), path};
}

// Ordem da lista: raiz primeiro, depois grupos e nomes sem diferença de maiúscula.
inline bool before(const ModelItem& a, const ModelItem& b)
{
    if (a.group != b.group) {
        if (a.group.empty() || b.group.empty()) {
            return a.group.empty();
        }
        if (fold(a.group) != fold(b.group)) {
            return fold(a.group) < fold(b.group);
        }
        return a.group < b.group;
    }
    if (fold(a.name) != fold(b.name)) {
        return fold(a.name) < fold(b.name);
    }
    return a.path < b.path;
}

inline std::vector<ModelItem> ordered(std::vector<ModelItem> items)
{
    std::sort(items.begin(), items.end(), before);
    return items;
}

// Busca por nome ou grupo, sem diferença de maiúscula; espaços das pontas não contam. Mantém a ordem.
inline std::vector<ModelItem> search(const std::vector<ModelItem>& items, const std::string& query)
{
    const std::string q = fold(trim(query));
    if (q.empty()) {
        return items;
    }
    std::vector<ModelItem> out;
    for (const auto& item : items) {
        if (fold(item.name).find(q) != std::string::npos || fold(item.group).find(q) != std::string::npos) {
            out.push_back(item);
        }
    }
    return out;
}

// Coluna da lista a partir de metadata.gear_type do .nam: o treino gravou o gabinete junto ou só o amp. Sem o dado, nada.
inline std::string gearMeta(const std::string& gearType)
{
    if (gearType.empty()) {
        return {};
    }
    return gearType.find("cab") != std::string::npos ? "Amp e gab." : "S\xc3\xb3 amp";
}

// Posição do caminho na lista, ou -1.
inline int indexOf(const std::vector<ModelItem>& items, const std::string& path)
{
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].path == path) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Vizinho: delta +1 (próximo) ou -1 (anterior), com volta no fim e no início. Posição -1 conta como 0. Lista vazia: -1.
inline int step(int count, int index, int delta)
{
    if (count <= 0) {
        return -1;
    }
    const int from = std::max(0, index);
    return ((from + delta) % count + count) % count;
}
}  // namespace daw::ui::nam
