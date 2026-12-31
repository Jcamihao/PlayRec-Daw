// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/library_test.cpp
#include "core/Library.h"

#include <cassert>
#include <iostream>

using namespace daw::library;

int main()
{
    assert(clock(0.0) == "0:00");
    assert(clock(0.2) == "0:01");
    assert(clock(10.0) == "0:10");
    assert(clock(61.5) == "1:02");

    assert(matchesTag("Bateria", "Bateria/bumbo_seco", 0.5));
    assert(matchesTag("Loop", "Loops/groove_96", 10.0));
    assert(matchesTag("Voz", "Vozes/coro_aberto", 8.0));
    assert(matchesTag("Curto", "x", 2.0));
    assert(!matchesTag("Curto", "x", 2.1));
    assert(!matchesTag("Voz", "Ambientes/chuva", 8.0));

    const Folder root{"Biblioteca", "/r",
                      {{"Bateria", "/r/Bateria", {{"Pratos", "/r/Bateria/Pratos", {}, {{"ride", "/r/ride.wav", 1.0}}}},
                        {{"bumbo", "/r/bumbo.wav", 0.5}}}},
                      {{"solto", "/r/solto.wav", 3.0}}};
    auto all = lines(root, {});
    assert(all.size() == 5);
    assert(all[0].folder && all[0].open && all[0].depth == 0);
    assert(all[2].name == "ride" && all[2].depth == 2);
    assert(all[4].name == "solto" && all[4].depth == 0);

    auto shut = lines(root, {"/r/Bateria"});
    assert(shut.size() == 2 && !shut[0].open);

    // filtro abre tudo (mesmo pasta fechada) e tira pasta vazia
    auto found = lines(root, {"/r/Bateria"}, [](const File& f, const std::string&) { return f.name == "bumbo"; });
    assert(found.size() == 2 && found[1].name == "bumbo");
    assert(lines(root, {}, [](const File&, const std::string&) { return false; }).empty());

    Settings settings;
    settings.marks["/r/bumbo.wav"] = {true, 20};
    settings.marks["vazia"] = {};
    settings.places = std::vector<std::string>{"/a b"};
    const auto back = read(write(settings) + "lixo\nmarca\t1\n");
    assert(back.marks.size() == 1 && back.marks.at("/r/bumbo.wav").favourite && back.marks.at("/r/bumbo.wav").colour == 20);
    assert(back.places && back.places->size() == 1 && back.places->front() == "/a b");
    assert(!read("").places);
    assert(read("lugares\n").places->empty());

    assert(effectGroup("Fx|Dynamics") == "Dinâmica");
    assert(effectGroup("Fx|Reverb") == "Tempo e espaço");
    assert(effectGroup("") == "Utilitários");
    std::cout << "library_test ok\n";
    return 0;
}
