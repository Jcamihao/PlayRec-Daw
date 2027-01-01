#pragma once

#include "ui/options/OptionsModel.h"

#include <string>
#include <vector>

// A janela de atualização em texto (mockups Atualizacao e At*): o que ela mostra em cada estado. Sem JUCE.
namespace daw::ui::update_window {
using options::UpdateFact;
using options::UpdateState;

struct Context {
    std::string installed;                   // versão que está rodando
    bool playing = false, recording = false;
    bool asking = false;                     // há mudanças sem salvar e o usuário mandou instalar
    std::string projectName;
    std::vector<std::string> installedNotes; // o que a versão instalada trouxe
};

enum class Ring { empty, full, part, spin, fail };
enum class Bar { none, fraction, moving };

struct Note {
    std::string tag, text;  // "Novo", "Melhorou", "Corrigido" ou ""
};

struct Screen {
    bool hasNew = true;                // mostra "Instalada > Nova"; senão só a instalada
    std::string shownVersion;          // o número grande
    std::string title, text, footer, reason;
    std::string left, middle, primary; // botões, da esquerda para a direita
    std::string locked;                // botão desligado (motivo em reason)
    Bar bar = Bar::none;
    double fraction = 0.0;
    std::string barLeft, barRight;
    std::string notesTitle = "O que muda";
    std::vector<Note> notes;
    Ring ring = Ring::empty;           // o sulco de fora
};

inline Note noteFrom(const std::string& line)
{
    for (const char* tag : {"Novo", "Melhorou", "Corrigido"}) {
        const std::string head = std::string{tag} + ": ";
        if (line.rfind(head, 0) == 0) {
            return {tag, line.substr(head.size())};
        }
    }
    const std::string fix = "Correção: ";
    if (line.rfind(fix, 0) == 0) {
        return {"Corrigido", line.substr(fix.size())};
    }
    return {"", line};
}

inline Screen screenFor(const UpdateFact& u, const Context& c)
{
    Screen s;
    s.shownVersion = u.version;
    const auto total = std::to_string(u.sizeMb);
    const auto megabytes = [&] {
        return options::comma([&] {
            const int tenths = u.sizeMb * u.percent / 10;
            return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
        }());
    };
    const auto installedOnly = [&] {
        s.hasNew = false;
        s.shownVersion = c.installed;
        s.notesTitle = "O que tem nesta versão";
    };
    bool newNotes = true;

    switch (u.state) {
    case UpdateState::unchecked:
    case UpdateState::current:
        installedOnly();
        newNotes = false;
        s.title = u.state == UpdateState::current ? "Você está na versão mais nova" : "Procurar uma versão nova";
        s.text = u.state == UpdateState::current && !u.checkedAt.empty() ? "Verificado hoje às " + u.checkedAt + "."
                                                                        : "Nada é baixado sem você mandar.";
        s.middle = u.state == UpdateState::current ? "Procurar de novo" : "Procurar agora";
        s.primary = "Fechar";
        s.ring = u.state == UpdateState::current ? Ring::full : Ring::empty;
        break;
    case UpdateState::checking:
        installedOnly();
        newNotes = false;
        s.title = "Procurando uma versão nova";
        s.text = "Leva poucos segundos.";
        s.bar = Bar::moving;
        s.middle = "Cancelar";
        s.ring = Ring::spin;
        break;
    case UpdateState::available:
        s.title = "Versão " + u.version + " disponível";
        s.text = "Download de " + total + " MB. O app continua aberto enquanto baixa.";
        s.middle = "Depois";
        s.primary = "Baixar";
        break;
    case UpdateState::downloading:
        s.middle = "Cancelar";
        if (u.percent >= 100) {
            s.title = "Conferindo a assinatura";
            s.text = "O app confere se o arquivo veio mesmo do PlayRec e chegou inteiro.";
            s.bar = Bar::moving;
            s.barLeft = total + " MB baixados";
            s.ring = Ring::spin;
            break;
        }
        s.title = "Baixando a versão " + u.version;
        s.text = "Pode fechar esta janela e continuar trabalhando. O download segue.";
        s.bar = Bar::fraction;
        s.fraction = u.percent / 100.0;
        s.barLeft = megabytes() + " de " + total + " MB";
        s.barRight = std::to_string(u.percent) + "%";
        s.ring = Ring::part;
        break;
    case UpdateState::ready:
        s.ring = Ring::full;
        if (c.asking) {
            s.title = "Salvar antes de instalar?";
            s.text = (c.projectName.empty() ? std::string{"O projeto"} : c.projectName)
                     + " tem mudanças que ainda não foram salvas. O app precisa fechar para instalar. "
                       "Sem salvar, elas se perdem.";
            s.left = "Voltar";
            s.middle = "Instalar sem salvar";
            s.primary = "Salvar e instalar";
            break;
        }
        s.title = "Pronta para instalar";
        s.text = "O app fecha, instala e abre de novo na versão " + u.version + ".";
        s.middle = "Depois";
        if (c.recording || c.playing) {
            s.reason = c.recording ? "Você está gravando. Pare a gravação para instalar."
                                   : "O projeto está tocando. Pare a música para instalar.";
            s.locked = "Instalar e reabrir";
        } else {
            s.footer = "Assinatura conferida.";
            s.primary = "Instalar e reabrir";
        }
        break;
    case UpdateState::error: {
        installedOnly();
        newNotes = false;
        const bool offline = u.message.find("conectar") != std::string::npos
                             || u.message.find("rede ") != std::string::npos;
        s.title = offline ? "Sem conexão com a internet" : "Não deu para verificar";
        s.text = offline ? "Não deu para procurar uma versão nova. O app funciona normalmente sem ela."
                         : u.message + ".";
        s.middle = "Fechar";
        s.primary = "Tentar de novo";
        s.ring = Ring::fail;
        break;
    }
    case UpdateState::failed:
        s.title = "O download parou";
        s.text = u.message + " em " + megabytes() + " de " + total + " MB. Nada foi instalado, e você continua na "
                 + c.installed + ".";
        s.middle = "Depois";
        s.primary = "Tentar de novo";
        s.ring = Ring::fail;
        break;
    case UpdateState::signature:
        s.title = "O arquivo não passou na conferência";
        s.text = "A assinatura não é a do PlayRec. O arquivo foi apagado e nada foi instalado. "
                 "Tentar de novo baixa outra cópia.";
        s.middle = "Depois";
        s.primary = "Tentar de novo";
        s.ring = Ring::fail;
        break;
    }
    for (const auto& line : newNotes ? u.notes : c.installedNotes) {
        s.notes.push_back(noteFrom(line));
    }
    return s;
}
}  // namespace daw::ui::update_window
