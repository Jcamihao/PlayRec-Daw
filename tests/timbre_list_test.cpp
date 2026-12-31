// Regras da lista do navegador de timbres (sem JUCE). Compilar: g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_list_test.cpp
#include "ui/shell/timbres/TimbreList.h"

#include <cstdlib>
#include <iostream>

namespace {
int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FALHOU: " << what << '\n';
    }
}

daw::TimbreInfo timbre(const char* id, const char* name, const char* group, bool favorite)
{
    daw::TimbreInfo t;
    t.id = id;
    t.name = name;
    t.group = group;
    t.favorite = favorite;
    return t;
}

const std::vector<daw::TimbreInfo> library{
    timbre("a", "Violão de praia", "Violão", true),
    timbre("b", "Dedilhado seco", "Violão", false),
    timbre("c", "Base de estrada", "Guitarra", true),
    timbre("d", "Solo sujo", "Guitarra", false),
    timbre("e", "Piano de igreja", "Piano", true),
};
}  // namespace

int main()
{
    using namespace daw::ui::timbres;

    // Busca ignora caixa, acento e espaços nas pontas.
    ListState s;
    s.search = "  VIOLAO ";
    check(visibleTimbres(library, s).size() == 1, "busca sem acento acha Violão de praia");
    s.search = "piano";
    check(visibleTimbres(library, s).size() == 1, "busca acha Piano de igreja");
    s.search = "   ";
    check(!searching(s) && visibleTimbres(library, s).size() == library.size(), "busca só de espaços = sem busca");

    // Favoritos filtram por estrela.
    ListState f;
    f.favoritesOnly = true;
    check(visibleTimbres(library, f).size() == 3, "favoritos: três estrelas");

    // Sem filtro: quatro grupos, mesmo vazio o grupo aparece.
    ListState none;
    const auto all = groupsOf(library, none, {});
    check(all.size() == 4, "sem filtro: quatro grupos");
    check(all[3].name == "Outros" && all[3].shown.empty(), "grupo Outros aparece vazio");

    // Busca: só grupos com resultado, e todos abertos mesmo recolhidos à mão.
    ListState b;
    b.search = "solo";
    const auto searchGroups = groupsOf(library, b, {"Guitarra"});
    check(searchGroups.size() == 1 && searchGroups[0].name == "Guitarra", "busca: só o grupo com resultado");
    check(!searchGroups.empty() && searchGroups[0].open, "busca abre grupo recolhido");

    // Favoritos: grupo sem favorito some; recolhido à mão continua fechado sem busca.
    ListState fav;
    fav.favoritesOnly = true;
    const auto favGroups = groupsOf(library, fav, {"Violão"});
    check(favGroups.size() == 3, "favoritos: três grupos com estrela");
    check(!favGroups.empty() && !favGroups[0].open && favGroups[0].shown.size() == 1, "recolhido sem busca: fechado, com 1");

    // Estados vazios.
    check(emptyStateOf(0, 0, none) == Empty::noTimbres, "sem timbre nenhum");
    check(emptyStateOf(5, 0, b) == Empty::noSearch, "busca sem resultado");
    ListState fav2;
    fav2.favoritesOnly = true;
    check(emptyStateOf(5, 0, fav2) == Empty::noFavorites, "favoritos sem resultado");
    check(emptyStateOf(5, 1, fav2) == Empty::none, "com resultado não é vazio");

    // Grupos saem em ordem de nome, mesmo se o motor devolve fora de ordem.
    {
        const std::vector<daw::TimbreInfo> shuffled{timbre("z", "Zumbido", "Violão", false), timbre("y", "acorde", "Violão", false)};
        const auto sorted = daw::ui::timbres::groupsOf(shuffled, {}, {});
        check(!sorted.empty() && sorted[0].shown.size() == 2 && sorted[0].shown[0].name == "acorde", "ordena por nome sem caixa");
    }

    // Nome do plugin na cadeia: o do design; VST3 mostra o nome dele.
    daw::TimbrePlugin p;
    p.kind = "drive";
    check(pluginName(p) == "Overdrive", "drive vira Overdrive");
    p.kind = "ir";
    check(pluginName(p) == "Gabinete IR", "ir vira Gabinete IR");
    p.kind = "geq10";
    check(pluginName(p) == "EQ gráfico", "geq10 vira EQ gráfico");
    p.kind = "vst";
    p.name = "Reverb de mola";
    check(pluginName(p) == "Reverb de mola", "vst mostra o nome");
    p.kind = "xyz";
    check(pluginName(p) == "xyz", "tipo desconhecido fica cru");

    // Dica do arrasto (design Main: tbFant) e dica do timbre na faixa.
    using daw::ui::timbres::dropHint;
    using daw::ui::timbres::trackTip;
    check(dropHint("", false, false, false) == "Solte em cima de uma faixa", "fora de faixa");
    check(dropHint("Bateria", false, true, true) == "Bateria é de áudio: só entra em faixa MIDI", "instrumento em áudio");
    check(dropHint("Guitarra", false, false, true) == "Trocar a cadeia de Guitarra", "faixa com plugins");
    check(dropHint("Voz", false, false, false) == "Aplicar em Voz", "faixa vazia");
    check(dropHint("Teclado", true, true, false) == "Aplicar em Teclado", "instrumento em MIDI");
    check(trackTip("", false, false) == "Timbre: nenhum. Salvar ou escolher", "sem timbre");
    check(trackTip("Base", true, true) == "Timbre: Base, alterado, falta plugin", "alterado e ausente");

    if (failures == 0) {
        std::cout << "timbre_list_test: ok\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
