#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

// Preferências do app (janela Opções): único lugar de valores, padrões e limites. Puro.
// Quem grava em disco é o app; aqui a troca é por chave e texto.
// Opção nova = um campo com o padrão e uma linha em preferenceFields().
namespace daw {
struct Preferences {
    // Aparência
    int interfaceScale = 100;  // %
    int gridStrength = 100;    // %
    int newTrackColour = 0;    // 0 = uma diferente por faixa; 1 = sempre a cor 1
    int newClipColour = 0;     // 0 = a da faixa; 1 = uma diferente por clipe
    bool followWindows = true;  // para as animações quando o Windows pede menos movimento
    // Áudio: nomes ("Entrada 1=Voz") e entradas fora da escolha da faixa; uma por linha
    std::string inputNames;
    std::string hiddenInputs;
    int stemsMode = 6;  // Separar Stems: último modo usado (4 ou 6)
    bool stemsCpu = false;  // Separar Stems no processador mesmo com placa
    // Gravação e clipes
    int recordBits = 24;       // 16, 24 ou 32 (ponto flutuante)
    int newTrackMonitor = 0;   // 0 = off, 1 = auto, 2 = on (MonitorMode)
    bool armExclusive = true;
    bool soloExclusive = false;
    bool edgeFade = true;
    // Arquivos; pasta vazia = padrão do app
    std::string projectsFolder;
    std::string libraryFolder;
    int autosaveMinutes = 10;  // 0 = nunca
    bool openLastProject = true;
    std::string lastProject;
    // Plugins
    std::string vstFolders;  // pastas a mais, uma por linha
    bool scanOnStart = true;
    bool openPluginWindow = true;
    bool manyPluginWindows = false;
    bool hideOtherPluginWindows = true;
    // Sobre
    bool checkUpdatesOnStart = true;
    std::string lastUpdateCheck;  // data AAAA-MM-DD: uma verificação por dia
    // Janela
    std::string section = "audio";  // última seção aberta (Ctrl+,)
    // Atualização
    std::string updateSeenVersion;  // a janela já abriu sozinha para esta versão
    std::string reopenProject;      // projeto a reabrir depois de instalar
    std::string installedVersion;   // novidades guardadas da versão que o usuário instalou
    std::string installedNotes;     // uma por linha
    // Controles e MIDI gravado
    bool pickupWait = true;      // controle mapeado: esperar passar pelo valor
    int recordQuantise = 0;      // acertar o MIDI ao gravar: 0 = desligado; 4, 8, 16 ou 32
    bool followTempo = true;     // áudio importado segue o andamento
    bool advanceScene = false;   // ir para a próxima cena ao disparar
};

struct NumberRange {
    int min, max, step;
};
inline constexpr NumberRange interfaceScaleRange{80, 150, 10};
inline constexpr NumberRange gridStrengthRange{40, 100, 10};
inline constexpr std::array<int, 3> recordBitChoices{16, 24, 32};
inline constexpr std::array<int, 4> autosaveChoices{0, 5, 10, 30};
inline constexpr std::array<int, 5> recordQuantiseChoices{0, 4, 8, 16, 32};

inline int stepped(NumberRange range, int value, int steps)
{
    return std::clamp(value + steps * range.step, range.min, range.max);
}

using PreferenceMember = std::variant<bool Preferences::*, int Preferences::*, std::string Preferences::*>;
struct PreferenceField {
    const char* key;
    PreferenceMember member;
    int min = 0, max = 0;                 // só inteiros
    const int* choices = nullptr;         // inteiro limitado a uma lista
    std::size_t choiceCount = 0;
};

inline const std::vector<PreferenceField>& preferenceFields()
{
    using P = Preferences;
    static const std::vector<PreferenceField> fields{
        {"escala", &P::interfaceScale, interfaceScaleRange.min, interfaceScaleRange.max},
        {"grade", &P::gridStrength, gridStrengthRange.min, gridStrengthRange.max},
        {"corFaixaNova", &P::newTrackColour, 0, 1},
        {"corClipeNovo", &P::newClipColour, 0, 1},
        {"seguirWindows", &P::followWindows},
        {"entradasNomes", &P::inputNames},
        {"entradasFora", &P::hiddenInputs},
        {"pastasVst", &P::vstFolders},
        {"formatoBits", &P::recordBits, 16, 32, recordBitChoices.data(), recordBitChoices.size()},
        {"monitorFaixaNova", &P::newTrackMonitor, 0, 2},
        {"modoStems", &P::stemsMode, 4, 6},
        {"stemsProcessador", &P::stemsCpu},
        {"armarUma", &P::armExclusive},
        {"soloUma", &P::soloExclusive},
        {"fadeBordas", &P::edgeFade},
        {"pastaProjetos", &P::projectsFolder},
        {"pastaBiblioteca", &P::libraryFolder},
        {"copiaMinutos", &P::autosaveMinutes, 0, 30, autosaveChoices.data(), autosaveChoices.size()},
        {"abrirUltimo", &P::openLastProject},
        {"ultimoProjeto", &P::lastProject},
        {"procurarPlugins", &P::scanOnStart},
        {"abrirJanelaPlugin", &P::openPluginWindow},
        {"variasJanelas", &P::manyPluginWindows},
        {"esconderJanelas", &P::hideOtherPluginWindows},
        {"verificarAtualizacao", &P::checkUpdatesOnStart},
        {"ultimaVerificacao", &P::lastUpdateCheck},
        {"secaoOpcoes", &P::section},
        {"atualizacaoVista", &P::updateSeenVersion},
        {"reabrirProjeto", &P::reopenProject},
        {"versaoInstalada", &P::installedVersion},
        {"notasInstaladas", &P::installedNotes},
        {"pegada", &P::pickupWait},
        {"acertarMidi", &P::recordQuantise, 0, 32, recordQuantiseChoices.data(), recordQuantiseChoices.size()},
        {"seguirAndamento", &P::followTempo},
        {"proximaCena", &P::advanceScene},
    };
    return fields;
}

// read devolve o texto gravado da chave, ou nada. Valor inválido fica no padrão; número fora do limite é cortado.
inline Preferences loadPreferences(const std::function<std::optional<std::string>(const char*)>& read)
{
    Preferences result;
    for (const auto& field : preferenceFields()) {
        const auto text = read(field.key);
        if (!text) {
            continue;
        }
        if (const auto* flag = std::get_if<bool Preferences::*>(&field.member)) {
            if (*text == "0" || *text == "1") {
                result.**flag = *text == "1";
            }
        } else if (const auto* number = std::get_if<int Preferences::*>(&field.member)) {
            char* end = nullptr;
            const long value = std::strtol(text->c_str(), &end, 10);
            if (text->empty() || *end != '\0') {
                continue;
            }
            const int clamped = static_cast<int>(std::clamp<long>(value, field.min, field.max));
            const auto* last = field.choices + field.choiceCount;
            if (field.choices == nullptr || std::find(field.choices, last, clamped) != last) {
                result.**number = clamped;
            }
        } else {
            result.*std::get<std::string Preferences::*>(field.member) = *text;
        }
    }
    return result;
}

inline void savePreferences(const Preferences& preferences,
                            const std::function<void(const char*, const std::string&)>& write)
{
    for (const auto& field : preferenceFields()) {
        if (const auto* flag = std::get_if<bool Preferences::*>(&field.member)) {
            write(field.key, preferences.**flag ? "1" : "0");
        } else if (const auto* number = std::get_if<int Preferences::*>(&field.member)) {
            write(field.key, std::to_string(preferences.**number));
        } else {
            write(field.key, preferences.*std::get<std::string Preferences::*>(field.member));
        }
    }
}

// Listas de uma linha por item.
inline std::vector<std::string> splitLines(std::string_view text)
{
    std::vector<std::string> lines;
    while (!text.empty()) {
        const auto end = text.find('\n');
        if (const auto line = text.substr(0, end); !line.empty()) {
            lines.emplace_back(line);
        }
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
    return lines;
}

inline std::string joinLines(const std::vector<std::string>& lines)
{
    std::string text;
    for (const auto& line : lines) {
        text += line + '\n';
    }
    return text;
}

// Nome que o usuário deu à entrada; vazio sem nome.
inline std::string inputName(const Preferences& preferences, std::string_view channel)
{
    for (const auto& line : splitLines(preferences.inputNames)) {
        const auto equals = line.find('=');
        if (equals != std::string::npos && std::string_view{line}.substr(0, equals) == channel) {
            return line.substr(equals + 1);
        }
    }
    return {};
}

inline void setInputName(Preferences& preferences, const std::string& channel, std::string name)
{
    std::erase(name, '\n');
    auto lines = splitLines(preferences.inputNames);
    std::erase_if(lines, [&](const std::string& line) { return line.starts_with(channel + "="); });
    if (!name.empty()) {
        lines.push_back(channel + "=" + name);
    }
    preferences.inputNames = joinLines(lines);
}

inline bool inputHidden(const Preferences& preferences, std::string_view channel)
{
    const auto lines = splitLines(preferences.hiddenInputs);
    return std::find(lines.begin(), lines.end(), channel) != lines.end();
}

inline void setInputHidden(Preferences& preferences, const std::string& channel, bool hidden)
{
    auto lines = splitLines(preferences.hiddenInputs);
    std::erase(lines, channel);
    if (hidden) {
        lines.push_back(channel);
    }
    preferences.hiddenInputs = joinLines(lines);
}

// Cópia automática: arquivo próprio na pasta "Cópias" ao lado do projeto. Nunca é o arquivo do projeto.
inline constexpr const char* autosaveFolderName = "Cópias";
inline constexpr int autosaveKept = 10;

// stamp: "AAAA-MM-DD HH-MM-SS" (ordena por nome). extension com ponto.
inline std::string autosaveName(std::string_view projectStem, std::string_view stamp, std::string_view extension)
{
    std::string name{projectStem};
    name.append(" (cópia ").append(stamp).append(")").append(extension);
    return name;
}

inline bool autosaveDue(int minutes, double secondsSinceLast, bool unsaved, bool recording)
{
    return minutes > 0 && unsaved && !recording && secondsSinceLast >= minutes * 60.0;
}

// Cópias do projeto além das mais novas que se guardam (para apagar). Só nomes deste projeto.
inline std::vector<std::string> autosavePrune(std::vector<std::string> names, std::string_view projectStem)
{
    const auto prefix = std::string{projectStem} + " (cópia ";
    std::erase_if(names, [&](const std::string& name) { return !name.starts_with(prefix); });
    std::sort(names.begin(), names.end());
    names.resize(names.size() > autosaveKept ? names.size() - autosaveKept : 0);
    return names;
}
}  // namespace daw
