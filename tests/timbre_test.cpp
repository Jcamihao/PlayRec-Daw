// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/timbre_test.cpp
#include "core/Timbre.h"

#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}
}  // namespace

int main()
{
    using namespace daw;

    check(foldName("Violão ÀÉÎÕÜÇ x") == "violao aeiouc x", "sem acento e minúsculo");
    check(foldName("Base") == foldName("BASE"), "maiúscula não conta");
    check(foldName("é€") == "e€", "outros caracteres ficam");

    check(cleanTimbreName("  Base  ") == std::optional<std::string>{"Base"}, "tira espaços das pontas");
    check(!cleanTimbreName("   "), "vazio não vale");
    check(!cleanTimbreName("a\nb"), "controle não vale");
    check(!cleanTimbreName(std::string(61, 'a')) && cleanTimbreName(std::string(60, 'a')), "limite de 60");

    check(validTimbreId(std::string(32, 'a')), "id de 32 hex");
    check(!validTimbreId("../x") && !validTimbreId(std::string(32, '.')) && !validTimbreId(std::string(31, 'a')),
          "id nunca é caminho");

    check(timbreGroupFor("Violão 2") == "Violão" && timbreGroupFor("GUITARRA") == "Guitarra"
              && timbreGroupFor("Teclado") == "Piano" && timbreGroupFor("Voz") == "Outros",
          "grupo pelo nome da faixa");

    const TimbrePlugin synth{"Sampler", "sampler", true, true, false, ""};
    const TimbrePlugin comp{"Compressor", "comp", true, false, false, ""};
    TimbreInfo effects;
    effects.plugins = {comp};
    TimbreInfo withSynth;
    withSynth.instrument = true;
    withSynth.plugins = {synth, comp};

    TrackTimbre loose;
    loose.chain = {synth, comp};
    auto plan = planTimbre(true, loose, effects);
    check(plan.blocked.empty() && plan.leaving.size() == 1 && plan.confirm, "MIDI mantém o instrumento e pergunta");
    plan = planTimbre(true, loose, withSynth);
    check(plan.leaving.size() == 2 && plan.entering.size() == 2, "timbre com instrumento troca tudo");
    plan = planTimbre(false, loose, withSynth);
    check(!plan.blocked.empty() && !plan.confirm, "instrumento não entra em faixa de áudio");

    TrackTimbre linked = loose;
    linked.id = std::string(32, 'a');
    check(!planTimbre(true, linked, effects).confirm, "igual ao salvo troca direto");
    linked.modified = true;
    check(planTimbre(true, linked, effects).confirm, "alterado pergunta");

    TrackTimbre empty;
    check(!planTimbre(false, empty, effects).confirm, "faixa sem plugins troca direto");
    TrackTimbre onlySynth;
    onlySynth.chain = {synth};
    check(!planTimbre(true, onlySynth, effects).confirm, "só instrumento: nada sai");

    check(!anyMissing({comp}), "nada falta");
    check(anyMissing({TimbrePlugin{"Amp", "amp", true, false, false, "x.nam"}}), "arquivo ausente conta");

    if (failures == 0) {
        std::cout << "timbre_test: ok\n";
    }
    return failures == 0 ? 0 : 1;
}
