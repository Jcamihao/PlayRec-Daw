// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/update_model_test.cpp
#include "ui/update/UpdateModel.h"

#include <cassert>

using namespace daw::ui::update_window;

int main()
{
    UpdateFact u;
    u.state = UpdateState::available;
    u.version = "0.2.0";
    u.sizeMb = 84;
    u.notes = {"Novo: tema.", "Correção: medidor.", "Outra"};
    Context c;
    c.installed = "0.1.1";

    auto s = screenFor(u, c);
    assert(s.primary == "Baixar" && s.middle == "Depois" && s.notes.size() == 3);
    assert(s.notes[0].tag == "Novo" && s.notes[0].text == "tema." && s.notes[1].tag == "Corrigido");
    assert(s.notes[2].tag.empty());

    u.state = UpdateState::downloading;
    u.percent = 46;
    s = screenFor(u, c);
    assert(s.barLeft == "38,6 de 84 MB" && s.barRight == "46%" && s.ring == Ring::part);
    u.percent = 100;
    assert(screenFor(u, c).ring == Ring::spin && screenFor(u, c).title == "Conferindo a assinatura");

    u.state = UpdateState::ready;
    c.playing = true;
    s = screenFor(u, c);
    assert(s.primary.empty() && s.locked == "Instalar e reabrir" && !s.reason.empty());
    c.playing = false;
    c.asking = true;
    assert(screenFor(u, c).primary == "Salvar e instalar");

    u.state = UpdateState::signature;
    assert(screenFor(u, c).primary == "Tentar de novo");

    u.state = UpdateState::current;
    s = screenFor(u, c);
    assert(!s.hasNew && s.shownVersion == "0.1.1" && s.notes.empty());
}
