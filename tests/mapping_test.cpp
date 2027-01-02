// Teste standalone do mapa de teclas e MIDI, da régua dos faders e do acerto do MIDI gravado. Sem JUCE.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/mapping_test.cpp -o <bin> && <bin>
#include "core/FaderScale.h"
#include "core/Mapping.h"
#include "core/RecordQuantise.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        ++failures;
        std::printf("FALHOU: %s\n", name);
    }
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

struct Fake : daw::IMapTargets {
    double level = 0.5;
    bool missing = false;
    int sets = 0;
    std::vector<std::string> triggered;

    std::optional<double> value(const daw::Target&) override
    {
        return missing ? std::nullopt : std::optional{level};
    }
    daw::Status set(const daw::Target&, double v) override
    {
        ++sets;
        level = v;
        return daw::success();
    }
    daw::Status trigger(const daw::Target& target) override
    {
        triggered.push_back(daw::targetText(target));
        return daw::success();
    }
};

daw::MidiEvent cc(int value, int number = 7) { return {false, 1, number, value}; }

const daw::Target volume{daw::TargetKind::volume, 1};

void testTargets()
{
    for (const char* text : {"play", "stopall", "nextscene", "scene:3", "volume:2", "clip:1:4"}) {
        const auto target = daw::parseTarget(text);
        check(target && daw::targetText(*target) == text, text);
    }
    for (const char* text : {"", "volume", "volume:0", "volume:x", "clip:1", "play:1", "scene:1:2"}) {
        check(!daw::parseTarget(text), "alvo inválido recusado");
    }
}

void testJump()
{
    Fake fake;
    daw::MapRouter router{fake};
    router.setPickup(false);
    check(router.bind("cc:1:7", volume).ok(), "liga CC ao volume");
    router.midi(cc(0));
    check(fake.sets == 1 && near(fake.level, 0.0), "pular: vale na hora");
}

void testPickup()
{
    Fake fake;
    daw::MapRouter router{fake};
    router.bind("cc:1:7", volume);
    router.midi(cc(0));
    router.midi(cc(30));
    check(fake.sets == 0, "longe do valor: ignora");
    router.midi(cc(100));  // passou por 0,5 (63,5)
    check(fake.sets == 1, "cruzou o valor: pega");
    router.midi(cc(10));
    check(fake.sets == 2 && near(fake.level, 10 / 127.0), "depois de pegar, acompanha");
    fake.level = 0.9;  // mexeram na tela
    router.midi(cc(20));
    check(fake.sets == 2, "valor mudou na tela: espera de novo");
    router.midi(cc(127));
    check(fake.sets == 3, "passou de novo: pega");

    Fake close;
    daw::MapRouter near_{close};
    near_.bind("cc:1:7", volume);
    near_.midi(cc(64));
    check(close.sets == 1, "perto do valor: pega na primeira");

    Fake gone;
    gone.missing = true;
    daw::MapRouter router2{gone};
    router2.bind("cc:1:7", volume);
    check(router2.midi(cc(64)).ok() && gone.sets == 0, "faixa que não existe: nada");
}

void testButtons()
{
    Fake fake;
    daw::MapRouter router{fake};
    router.bind("cc:1:20", {daw::TargetKind::play});
    router.bind("note:1:36", {daw::TargetKind::scene, 2});
    router.bind("key:q", {daw::TargetKind::mute, 1});
    router.midi(cc(127, 20));
    router.midi(cc(127, 20));
    router.midi(cc(0, 20));
    router.midi(cc(127, 20));
    check(fake.triggered.size() == 2, "CC dispara só na subida");
    router.midi({true, 1, 36, 10});
    router.midi({true, 1, 36, 0});
    router.midi({true, 1, 36, 100});
    check(fake.triggered.size() == 4, "nota dispara a cada aperto, não na soltura");
    router.key("q");
    router.key("q");
    router.key("w");
    check(fake.triggered.size() == 6 && fake.triggered.back() == "mute:1", "tecla dispara a cada aperto");
    check(!router.bind("note:1:1", volume).ok(), "nota não controla volume");
    check(!router.bind("key:a b", {daw::TargetKind::play}).ok(), "fonte com espaço recusada");
}

void testLearnAndFile()
{
    Fake fake;
    daw::MapRouter router{fake};
    router.learn(daw::Target{daw::TargetKind::stop});
    router.midi({true, 2, 40, 0});
    check(router.learning(), "soltar nota não ensina");
    router.midi(cc(127, 30));
    check(!router.learning() && fake.triggered.empty(), "ensinar não dispara");
    router.midi(cc(127, 30));
    check(fake.triggered.empty(), "botão ainda apertado não dispara");
    router.midi(cc(0, 30));
    router.midi(cc(127, 30));
    check(fake.triggered.size() == 1, "depois de soltar, dispara");
    router.bind("cc:1:7", volume);
    const auto text = router.serialise();
    daw::MapRouter other{fake};
    other.load(text + "lixo\ncc:1:9 nada\n");
    check(other.serialise() == text, "grava e lê o mapa");
    check(other.unbind("cc:1:7") && !other.unbind("cc:1:7"), "remove");
}

void testScaleAndQuantise()
{
    for (const double db : {-100.0, -36.0, -6.0, 0.0, 6.0}) {
        check(near(daw::rulerDb(daw::rulerPosition(db)), db), "régua ida e volta");
    }
    check(near(daw::recordGridBeats(16), 0.25) && near(daw::recordGridBeats(0), 0.0), "grade por figura");
    check(near(daw::snapRecordedStart(0.9, 0.0, 0.0, 0.5), 1.0), "vai para a grade");
    check(near(daw::snapRecordedStart(0.1, 0.3, 0.0, 1.0), 0.0), "não sai do clipe");
    check(near(daw::snapRecordedStart(0.6, 0.3, 0.0, 1.0), 0.7), "grade é a da timeline");
    check(near(daw::snapRecordedStart(0.9, 0.0, 0.0, 0.0), 0.9), "desligado não mexe");
}
}  // namespace

int main()
{
    testTargets();
    testJump();
    testPickup();
    testButtons();
    testLearnAndFile();
    testScaleAndQuantise();
    std::printf(failures == 0 ? "ok\n" : "%d falha(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
