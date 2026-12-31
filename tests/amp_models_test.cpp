#include "ui/fx/AmpModels.h"

#include <iostream>
#include <vector>

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}

const std::string kRoot = "C:\\Users\\x\\Documentos\\PlayRec DAW\\Modelos";
}  // namespace

int main()
{
    using namespace daw::ui::nam;

    check(gearMeta("").empty(), "sem gear_type não há coluna");
    check(gearMeta("amp") == "S\xc3\xb3 amp", "só o amp");
    check(gearMeta("amp_cab") == "Amp e gab.", "amp com gabinete");

    const auto jcm = makeItem(kRoot, kRoot + "\\Marshall\\JCM 800.nam");
    check(jcm && jcm->group == "Marshall" && jcm->name == "JCM 800", "subpasta vira grupo e nome sem .nam");
    const auto solo = makeItem(kRoot, kRoot + "\\Solo.nam");
    check(solo && solo->group.empty() && solo->name == "Solo", "arquivo da raiz fica sem grupo");
    const auto deep = makeItem(kRoot, kRoot + "\\A\\B\\x.NAM");
    check(deep && deep->group == "A/B" && deep->name == "x", "subpasta aninhada vira A/B; extensão sem diferença de maiúscula");
    check(!makeItem(kRoot, "C:\\Users\\x\\Documentos\\PlayRec DAW\\Modelosx\\a.nam"), "pasta irmã com prefixo igual fica de fora");
    check(!makeItem(kRoot, kRoot + "\\texto.txt"), "arquivo que não é .nam fica de fora");
    check(!makeItem(kRoot, kRoot + "\\.nam"), "nome vazio fica de fora");
    check(!makeItem(kRoot, kRoot), "a própria pasta não é modelo");

    check(isInside("C:/m", "c:/M/x.nam"), "dentro, sem diferença de maiúscula e com /");
    check(!isInside("C:/m", "C:/m"), "a própria pasta não é dentro");

    std::vector<ModelItem> items;
    for (const char* rel : {"\\Gama\\b.nam", "\\beta\\z.nam", "\\Solo.nam", "\\alfa\\A.nam", "\\Gama\\a.nam", "\\Alfa.nam"}) {
        items.push_back(*makeItem(kRoot, kRoot + rel));
    }
    const auto list = ordered(items);
    check(list.size() == 6, "ordenar não perde item");
    check(list[0].group.empty() && list[0].name == "Alfa", "raiz primeiro (Alfa)");
    check(list[1].group.empty() && list[1].name == "Solo", "raiz depois por nome (Solo)");
    check(list[2].group == "alfa" && list[2].name == "A", "grupo alfa, sem diferença de maiúscula");
    check(list[3].group == "beta", "grupo beta depois de alfa");
    check(list[4].group == "Gama" && list[4].name == "a", "Gama: a antes de b");
    check(list[5].group == "Gama" && list[5].name == "b", "Gama: b por último");

    check(search(list, "  ").size() == 6, "busca vazia mostra tudo");
    check(search(list, "ALF").size() == 2, "busca sem maiúscula acha nome e grupo");
    check(search(list, " gam ").size() == 2, "busca ignora espaços das pontas");
    check(search(list, " beta ").size() == 1, "busca por grupo");
    check(search(list, "jcm").empty(), "busca sem resultado fica vazia");

    check(indexOf(list, list[3].path) == 3, "indexOf acha o caminho");
    check(indexOf(list, kRoot + "\\nada.nam") == -1, "caminho fora da lista é -1");
    check(step(3, 2, 1) == 0, "próximo volta ao início");
    check(step(3, 0, -1) == 2, "anterior volta ao fim");
    check(step(3, -1, 1) == 1, "posição -1 conta como 0");
    check(step(0, 0, 1) == -1, "lista vazia");

    if (failures == 0) {
        std::cout << "amp_models_test ok\n";
    }
    return failures == 0 ? 0 : 1;
}
