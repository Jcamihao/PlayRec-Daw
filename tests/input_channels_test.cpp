// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/input_channels_test.cpp
#include "core/InputChannels.h"

#include <cstdio>

using namespace daw;

namespace {
int failures = 0;
void check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}
}  // namespace

int main()
{
    const std::vector<std::string> two{"Mic 1", "Mic 2"};
    const auto options = inputChannelsOf(two);
    check(options.size() == 3, "2 canais: dois monos e um par");
    check(options[0].key == "Entrada 1" && options[0].label == "Entrada 1 (Mic 1)", "mono 1 com o nome do driver");
    check(options[1].key == "Entrada 2", "mono 2");
    check(options[2].key == "Entrada 1+2" && options[2].label == "Entrada 1+2 (Mic 1 + Mic 2)", "par");
    check(inputChannelsOf({}).empty(), "sem canais, sem opções");
    check(inputChannelsOf({"a"}).size() == 1, "1 canal: sem par");
    check(inputChannelsOf({"a", "b", "c"}).size() == 4, "3 canais: um par só");
    check(inputChannelsOf({""})[0].label == "Entrada 1", "driver sem nome");

    check(parseInput("entrada 2", two) == InputChoice{1, false}, "chave sem diferenciar maiúsculas");
    check(parseInput("Entrada 1+2", two) == InputChoice{0, true}, "chave do par");
    check(parseInput("Mic 2", two) == InputChoice{1, false}, "nome do driver");
    check(parseInput("Input 1", two) == InputChoice{0, false}, "projeto antigo mono");
    check(parseInput("Input 1 + 2", two) == InputChoice{0, true}, "projeto antigo par");
    check(!parseInput("Entrada 3", two), "canal que a placa não tem");
    check(!parseInput("Entrada 2", {"a"}), "driver com menos canais");

    check(!inputsClash({0, false}, {1, false}), "dois monos convivem");
    check(!inputsClash({0, true}, {0, true}), "duas faixas no mesmo par");
    check(!inputsClash({0, true}, {2, false}), "par e mono de outro par");
    check(inputsClash({0, true}, {1, false}), "par contra mono do mesmo par");
    return failures == 0 ? 0 : 1;
}
