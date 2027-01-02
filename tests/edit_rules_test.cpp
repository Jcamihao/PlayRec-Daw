// Teste standalone das regras dos menus e avisos de edição (ui/timeline/EditRules.h) e do nome de cópia. Sem JUCE.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/edit_rules_test.cpp -o <bin> && <bin>
#include "core/CopyName.h"
#include "ui/timeline/EditRules.h"

#include <cstdio>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        ++failures;
        std::printf("FALHOU: %s\n", name);
    }
}

using namespace daw::ui::edit;
using daw::ClipboardKind;

const MenuItem* find(const std::vector<MenuItem>& items, Action action)
{
    for (const auto& item : items) {
        if (item.action == action) {
            return &item;
        }
    }
    return nullptr;
}
}  // namespace

int main()
{
    MenuContext clip;
    clip.where = "8.2.1";
    auto items = menuFor(clip);
    check(items.size() == 9 && !find(items, Action::stems)->enabled, "sem áudio: Separar Stems apagado");
    check(!find(items, Action::paste)->enabled && find(items, Action::paste)->note == "nada copiado ainda", "colar sem nada");
    check(find(items, Action::split)->note == "em 8.2.1", "cortar diz onde");
    check(find(items, Action::join)->note == "marque 2 ou mais com Ctrl+clique", "consolidar um só");

    clip.midi = true;
    check(!find(menuFor(clip), Action::cut)->enabled, "MIDI não recorta");
    check(find(menuFor(clip), Action::copy)->enabled, "MIDI copia");

    MenuContext audio;
    audio.audio = true;
    audio.recording = true;
    check(find(menuFor(audio), Action::stems)->enabled, "gravando a janela ainda abre");
    MenuContext stem;
    stem.kind = MenuCase::track;
    check(find(menuFor(stem), Action::detail) == nullptr, "faixa comum sem Detalhar");
    stem.stem = "drums";
    check(find(menuFor(stem), Action::detail)->enabled, "Detalhar na bateria");
    stem.stem = "bass";
    check(find(menuFor(stem), Action::detail)->note == "só Bateria, Voz e Guitarra", "Detalhar apagado no baixo");
    stem.stem = "guitar";
    check(find(menuFor(stem), Action::detail)->enabled, "Detalhar na guitarra");
    MenuContext clips;
    clips.kind = MenuCase::clips;
    clips.count = 3;
    clips.clipboard = ClipboardKind::clip;
    items = menuFor(clips);
    check(!items.front().separated && items.front().label == "Copiar 3 clipes", "vários: sem editor");
    check(find(items, Action::join)->enabled && find(items, Action::join)->label == "Consolidar 3 clipes", "consolidar vários");
    clips.tracksSpanned = 2;
    check(find(menuFor(clips), Action::join)->note == "estão em faixas diferentes", "faixas diferentes");

    clips.recording = true;
    items = menuFor(clips);
    check(find(items, Action::copy)->enabled && find(items, Action::colour)->enabled, "gravando: copiar e cor valem");
    check(!find(items, Action::paste)->enabled && !find(items, Action::remove)->enabled, "gravando: o resto apaga");
    check(find(items, Action::join)->note.empty(), "gravando: sem motivo por item");

    MenuContext empty;
    empty.kind = MenuCase::empty;
    empty.clipboard = ClipboardKind::track;
    items = menuFor(empty);
    check(items.size() == 1 && items[0].label == "Colar faixa" && items[0].note == "entra no fim da lista", "área vazia");

    MenuContext track;
    track.kind = MenuCase::track;
    items = menuFor(track);
    check(!find(items, Action::group)->enabled && find(items, Action::ungroup)->note == "não está em grupo", "faixa solta");
    check(find(items, Action::leaveGroup) == nullptr && find(items, Action::input)->label == "Entrada: Padrão", "faixa: entrada");
    check(find(items, Action::instrument) == nullptr && find(items, Action::timbre) != nullptr, "faixa de áudio: timbre, sem instrumento");
    track.midi = true;
    check(find(menuFor(track), Action::instrument) != nullptr, "faixa MIDI: instrumento");

    MenuContext group;
    group.kind = MenuCase::group;
    group.collapsed = true;
    items = menuFor(group);
    check(find(items, Action::collapse)->label == "Abrir grupo" && !find(items, Action::group)->enabled, "grupo");

    check(listNames({"Bateria", "Guitarra"}) == "Bateria e Guitarra" && listNames({"A", "B", "C"}) == "A, B e C", "nomes");
    check(noticeFor(Notice::recording).action == "Parar gravação", "aviso de gravação tem botão");
    check(positionLabel(0.0) == "1.1.1" && positionLabel(29.2) == "8.2.1", "posição");
    check(daw::copyName("Guitarra", {"Guitarra"}) == "Guitarra 2", "cópia 2");
    check(daw::copyName("Guitarra 2", {"Guitarra", "Guitarra 2"}) == "Guitarra 3", "cópia da cópia");

    check(kPastedBadgeMs == 2500.0, "selo some em 2,5 s");

    std::printf(failures == 0 ? "ok\n" : "%d falha(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
