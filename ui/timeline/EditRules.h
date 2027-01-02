#pragma once

#include "core/ports/IClipboard.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// Regras dos menus de contexto e dos avisos de edição (design FolhaEdicao). Sem JUCE: testado em tests/.
namespace daw::ui::edit {
enum class MenuCase { clip, clips, empty, track, tracks, group };

enum class Action {
    editor, copy, duplicate, cut, paste, split, join, colour, stems, remove,
    rename, group, ungroup, leaveGroup, expand, collapse, instrument, input, automation, icon, timbre, detail
};

struct MenuContext {
    MenuCase kind = MenuCase::clip;
    int count = 1;              // clipes ou faixas marcados
    int tracksSpanned = 1;      // faixas dos clipes marcados
    bool midi = false;          // algum clipe marcado é MIDI
    bool audio = false;         // o clipe aberto é de áudio (Separar Stems)
    ClipboardKind clipboard = ClipboardKind::empty;
    bool recording = false;
    bool inGroup = false;       // a faixa (ou alguma das marcadas) está num grupo
    bool expanded = false;
    bool collapsed = false;     // faixa recolhida ou grupo fechado
    std::string where;          // posição da marca, "8.2.1"
    std::string input;          // entrada da faixa
    std::string stem;           // faixa vinda de uma separação ("drums", "vocals"...)
};

struct MenuItem {
    Action action;
    std::string label;
    std::string shortcut;  // ">" abre outra camada
    std::string note;      // segunda linha: onde ou por que não vale
    bool enabled = true;
    bool separated = false;  // espaço acima
};

inline constexpr const char* kRecordingBanner = "Gravando: só dá para copiar";
// Selos "Colado" e "Nova" (design Faixas): somem sozinhos depois deste tempo.
inline constexpr double kPastedBadgeMs = 2500.0;

inline std::vector<MenuItem> menuFor(const MenuContext& c)
{
    const bool clipBoard = c.clipboard == ClipboardKind::clip;
    const bool trackBoard = c.clipboard == ClipboardKind::track;
    const bool nothing = c.clipboard == ClipboardKind::empty;
    const std::string paste = trackBoard ? "Colar faixa" : "Colar clipe";
    const std::string many = std::to_string(c.count);
    std::vector<MenuItem> items;
    const auto add = [&items](Action action, std::string label, std::string shortcut = "") -> MenuItem& {
        items.push_back({action, std::move(label), std::move(shortcut), "", true, false});
        return items.back();
    };
    const auto off = [](MenuItem& item, const char* why) {
        item.enabled = false;
        item.note = why;
    };
    const auto pasteItem = [&] {
        auto& item = add(Action::paste, paste, "Ctrl+V");
        if (nothing) {
            off(item, "nada copiado ainda");
        }
    };
    const auto clipItems = [&](const std::string& noun) {
        add(Action::copy, "Copiar " + noun, "Ctrl+C").separated = true;
        auto& cut = add(Action::cut, "Recortar " + noun, "Ctrl+X");
        if (c.midi) {
            off(cut, "só clipe de áudio");
        }
        pasteItem();
        auto& split = add(Action::split, "Cortar aqui", "Ctrl+E");
        split.separated = true;
        split.note = c.where.empty() ? "" : "em " + c.where;
        auto& join = add(Action::join, c.kind == MenuCase::clips ? "Consolidar " + noun : "Consolidar", "Ctrl+J");
        if (c.kind == MenuCase::clip) {
            off(join, "marque 2 ou mais com Ctrl+clique");
        } else if (c.tracksSpanned > 1) {
            off(join, "estão em faixas diferentes");
        }
        auto& stems = add(Action::stems, "Separar Stems");
        if (c.kind == MenuCase::clips) {
            off(stems, "um clipe por vez");
        } else if (!c.audio) {
            off(stems, "só clipe de áudio");
        }
        add(Action::colour, "Cor", ">").separated = true;
        add(Action::remove, "Apagar " + noun, "Del");
    };

    switch (c.kind) {
        case MenuCase::clip:
            add(Action::editor, "Abrir no editor");
            clipItems("clipe");
            break;
        case MenuCase::clips:
            clipItems(many + " clipes");
            items.front().separated = false;
            break;
        case MenuCase::empty: {
            pasteItem();
            if (items.back().enabled) {
                items.back().note = trackBoard ? "entra no fim da lista" : c.where.empty() ? "" : "em " + c.where;
            }
            break;
        }
        case MenuCase::track: {
            add(Action::rename, "Renomear", "F2");
            add(Action::copy, "Copiar faixa", "Ctrl+C").separated = true;
            add(Action::duplicate, "Duplicar faixa", "Ctrl+D");
            auto& item = add(Action::paste, clipBoard ? "Colar clipe" : "Colar faixa", "Ctrl+V");
            if (nothing) {
                off(item, "nada copiado ainda");
            }
            auto& group = add(Action::group, "Agrupar", "Ctrl+G");
            group.separated = true;
            off(group, "marque 2 ou mais com Ctrl+clique");
            auto& ungroup = add(Action::ungroup, "Desagrupar", "Ctrl+Shift+G");
            if (!c.inGroup) {
                off(ungroup, "não está em grupo");
            } else {
                add(Action::leaveGroup, "Tirar do grupo");
            }
            if (!c.stem.empty()) {
                auto& detail = add(Action::detail, "Detalhar");
                if (c.stem != "drums" && c.stem != "vocals" && c.stem != "guitar") {
                    off(detail, "só Bateria, Voz e Guitarra");
                }
            }
            add(Action::expand, c.expanded ? "Altura normal" : "Expandir").separated = true;
            add(Action::collapse, c.collapsed ? "Altura normal" : "Recolher");
            if (c.midi) {
                add(Action::instrument, "Instrumento", ">");
            }
            add(Action::input, "Entrada: " + (c.input.empty() ? std::string{"Padrão"} : c.input), ">");
            add(Action::automation, "Automação", ">");
            add(Action::colour, "Cor", ">");
            add(Action::icon, "Ícone", ">");
            add(Action::timbre, "Timbre", ">");
            add(Action::remove, "Remover faixa", "Del").separated = true;
            break;
        }
        case MenuCase::tracks: {
            add(Action::copy, "Copiar " + many + " faixas", "Ctrl+C");
            add(Action::duplicate, "Duplicar " + many + " faixas", "Ctrl+D");
            auto& item = add(Action::paste, clipBoard ? "Colar clipe" : "Colar faixa", "Ctrl+V");
            if (nothing) {
                off(item, "nada copiado ainda");
            }
            auto& group = add(Action::group, "Agrupar " + many + " faixas", "Ctrl+G");
            group.separated = true;
            if (c.inGroup) {
                off(group, "uma delas já está em grupo");
            }
            auto& ungroup = add(Action::ungroup, "Desagrupar", "Ctrl+Shift+G");
            if (!c.inGroup) {
                off(ungroup, "não estão em grupo");
            }
            add(Action::colour, "Cor", ">").separated = true;
            add(Action::icon, "Ícone", ">");
            add(Action::remove, "Remover " + many + " faixas", "Del");
            break;
        }
        case MenuCase::group: {
            add(Action::rename, "Renomear", "F2");
            add(Action::colour, "Cor", ">");
            add(Action::collapse, c.collapsed ? "Abrir grupo" : "Recolher grupo");
            auto& group = add(Action::group, "Agrupar", "Ctrl+G");
            group.separated = true;
            off(group, "já é um grupo");
            add(Action::ungroup, "Desagrupar", "Ctrl+Shift+G");
            break;
        }
    }
    if (c.recording) {
        for (auto& item : items) {
            switch (item.action) {
                case Action::copy:
                case Action::editor:
                case Action::rename:
                case Action::colour:
                case Action::icon:
                case Action::expand:
                case Action::collapse:
                case Action::automation:
                case Action::detail:
                case Action::stems: break;  // a janela abre; o Separar de dentro é que trava
                default: item.enabled = false; item.note.clear();
            }
        }
    }
    return items;
}

enum class Notice { differentTracks, cutTrack, recording, cutMidi, wrongKind, noMark, oneClip, oneTrack };

struct NoticeText {
    std::string title;
    std::string body;
    std::string action;    // vazio: sem botão
    std::string shortcut;
};

// names: as faixas dos clipes, já em texto ("Bateria e Guitarra").
inline NoticeText noticeFor(Notice kind, const std::string& names = "")
{
    switch (kind) {
        case Notice::differentTracks:
            return {"Consolidar só junta clipes da mesma faixa", "Os marcados estão em " + names + ".", "", ""};
        case Notice::cutTrack:
            return {"Não dá para recortar uma faixa", "Recortar vale só para clipe de áudio. Copie a faixa e remova a original.",
                    "Copiar faixa", "Ctrl+C"};
        case Notice::recording:
            return {"Pare a gravação para editar", "Enquanto grava, só dá para copiar.", "Parar gravação", "R"};
        case Notice::cutMidi:
            return {"Não dá para recortar clipe MIDI", "Recortar vale só para clipe de áudio. Copiar e colar funcionam.", "", ""};
        case Notice::wrongKind:
            return {"Este clipe não entra nesta faixa", "Áudio vai em faixa de áudio, e MIDI em faixa MIDI.", "", ""};
        case Notice::noMark: return {"Falta marcar onde cortar", "Clique dentro do clipe, no ponto do corte.", "", ""};
        case Notice::oneClip:
            return {"Falta marcar mais clipes", "Marque 2 ou mais clipes da mesma faixa com Ctrl+clique.", "", ""};
        case Notice::oneTrack:
            return {"Falta marcar mais faixas", "Marque 2 ou mais faixas com Ctrl+clique no nome.", "", ""};
    }
    return {};
}

// "A", "A e B", "A, B e C"
inline std::string listNames(const std::vector<std::string>& names)
{
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) {
        out += (i == 0 ? "" : i + 1 == names.size() ? " e " : ", ") + names[i];
    }
    return out;
}

// A marca anda de 1 em 1 tempo.
inline double snapBeat(double beats) { return std::max(0.0, std::round(beats)); }

// "compasso.tempo.1", em 4/4.
inline std::string positionLabel(double beats)
{
    const auto beat = static_cast<long long>(snapBeat(beats));
    return std::to_string(beat / 4 + 1) + "." + std::to_string(beat % 4 + 1) + ".1";
}
}  // namespace daw::ui::edit
