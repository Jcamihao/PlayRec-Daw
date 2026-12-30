#include "core/Effect.h"
#include "ui/fx/FxModel.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
int failures = 0;

void check(bool condition, const char* what)
{
    if (!condition) {
        std::cerr << "FALHOU: " << what << '\n';
        ++failures;
    }
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-6; }
}  // namespace

int main()
{
    using namespace daw::ui::fx;

    for (const auto& spec : fxSpecs()) {
        check(spec.cardOrder.size() <= spec.controls.size(), "peça não tem mais controles que a janela");
        for (const int index : spec.cardOrder) {
            check(index >= 0 && index < static_cast<int>(spec.controls.size()), "índice da peça existe");
        }
        check(windowRows(spec) * windowColumns(spec) >= static_cast<int>(spec.controls.size()), "janela mostra todos");
        for (const auto& c : spec.controls) {
            check(c.def >= c.min && c.def <= c.max, "padrão dentro da faixa");
            check(c.preset >= c.min && c.preset <= c.max, "preset dentro da faixa");
            check(near(fromNorm(c, toNorm(c, c.def)), c.def), "posição do botão ida e volta");
            check(near(fromNorm(c, 0.0), c.min) && near(fromNorm(c, 1.0), c.max), "extremos do botão");
            check(near(fromEngine(c.map, toEngine(c.map, c.def)), c.def), "conversão com o motor ida e volta");
        }
    }
    check(near(toEngine(Map::dbToAmp, -40.0), 0.01), "limiar mínimo do motor");
    check(near(toEngine(Map::inverse, 4.0), 0.25), "razão vira inclinação");
    check(near(toEngine(Map::percent, 25.0), 0.25) && near(fromEngine(Map::percent, 0.25), 25.0), "porcento vira fração");
    check(near(toEngine(Map::dbToPercent, 50.0), 20.0 * std::log10(0.5)), "realimentação 50% vira dB");
    for (double p : {3.17, 35.0, 52.0, 95.0}) {
        check(near(fromEngine(Map::dbToPercent, toEngine(Map::dbToPercent, p)), p), "realimentação ida e volta");
    }
    check(specOf(daw::EffectKind::delay) != nullptr && specOf(daw::EffectKind::delay)->controls.size() == 4, "delay tem 4 controles");

    check(format(Unit::db, -18.0) == "\xe2\x88\x92" "18,0 dB", "dB negativo");
    check(format(Unit::db, 4.0, true) == "+4,0 dB", "dB com sinal");
    check(format(Unit::db, -0.01, true) == "0,0 dB", "zero sem sinal");
    check(format(Unit::ratio, 4.0) == "4,0:1", "razão");
    check(format(Unit::ms, 4.0) == "4,0 ms" && format(Unit::ms, 120.0) == "120 ms", "ms");
    check(format(Unit::ms, 1000.0) == "1,00 s", "segundos");
    check(format(Unit::hz, 85.0) == "85 Hz" && format(Unit::hz, 6800.0) == "6,8 kHz", "Hz");
    check(format(Unit::percent, 85.0) == "85%", "porcento");
    check(format(Unit::cutHz, 20.0) == "Desligado" && format(Unit::cutHz, 20000.0) == "Desligado", "corte nos extremos é Desligado");
    check(format(Unit::cutHz, 85.0) == "85 Hz" && format(Unit::cutHz, 6800.0) == "6,8 kHz", "corte entre os extremos mostra Hz");
    check(parse(Unit::cutHz, "6,8 k") == 6800.0, "digitar kHz num corte");
    check(specOf(daw::EffectKind::cabinet) != nullptr && specOf(daw::EffectKind::cabinet)->controls.size() == 4, "gabinete tem 4 controles");
    check(specOf(daw::EffectKind::amp) != nullptr && specOf(daw::EffectKind::amp)->controls.size() == 6, "amp tem 6 controles");
    check(specOf(daw::EffectKind::gate) != nullptr && specOf(daw::EffectKind::gate)->controls.size() == 4, "gate tem 4 controles");
    check(format(Unit::tone, 5.0) == "5,0", "tom do amp com uma casa");
    check(format(Unit::gate, -80.0) == "Desligado" && format(Unit::gate, -50.0) == "\xe2\x88\x92" "50,0 dB", "noise gate no mínimo desliga");

    check(parse(Unit::db, "\xe2\x88\x92" "12,5 dB") == -12.5, "digitar com vírgula");
    check(parse(Unit::hz, "6,8 k") == 6800.0, "digitar kHz");
    check(parse(Unit::ms, "1,5 s") == 1500.0, "digitar segundos");
    check(!parse(Unit::db, "abc").has_value(), "texto inválido");

    check(near(compressorOutDb(-30.0, -18.0, 4.0), -30.0), "abaixo do limiar não muda");
    check(compressorOutDb(0.0, -18.0, 4.0) < -6.0, "acima do limiar reduz");
    check(near(compressorOutDb(0.0, -18.0, 1.0), 0.0), "razão 1 não reduz");

    check(near(daw::gainReductionDb(-12.0, -14.7, 4.0), 6.7), "redução desconta o ganho");
    check(daw::gainReductionDb(-12.0, -8.0, 4.0) == 0.0, "redução nunca negativa");
    check(daw::gainReductionDb(-100.0, -100.0, 4.0) == 0.0, "silêncio sem redução");

    for (double m : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        const auto [wet, dry] = daw::reverbLevelsOf(m);
        check(wet >= 0.0 && wet <= 1.0 && dry >= 0.0 && dry <= 1.0, "níveis do reverb dentro de 0 e 1");
        check(near(daw::reverbMixOf(wet, dry), m), "mistura do reverb ida e volta");
    }
    {
        const auto [wet, dry] = daw::reverbLevelsOf(0.5);
        check(near(wet, 1.0 / 3.0) && near(dry, 0.5), "mistura 0,5 é o padrão do motor");
    }

    {
        const auto& list = figureList();
        check(list.size() == 13, "13 figuras");
        for (std::size_t i = 1; i < list.size(); ++i) {
            check(list[i].beats > list[i - 1].beats, "figuras da menor para a maior");
        }
        const int eighth = figureIndex("1/8", "");
        check(eighth >= 0 && std::lround(figureMs(list[static_cast<std::size_t>(eighth)], 96.0)) == 313, "1/8 em 96 BPM dá 313 ms");
        check(figureAt(313.0, 96.0) == eighth, "313 ms é 1/8 em 96 BPM");
        check(figureAt(314.0, 96.0) == -1, "314 ms é tempo livre");
        check(nearestFigure(300.0, 96.0) == eighth, "figura mais próxima de 300 ms");
        check(figureBase("1/16.") == "1/16" && figureVariation("1/16.") == ".", "separa base e variação pontuada");
        check(figureVariation("1/1") == "", "1/1 é reta");
        const int dottedEighth = figureIndex("1/8", ".");
        check(dottedEighth >= 0 && std::lround(figureMs(list[static_cast<std::size_t>(dottedEighth)], 96.0)) == 469,
              "1/8 pontuada em 96 BPM dá 469 ms");
        check(figureIndex("1/32", "T") == figureIndex("1/32", ""), "variação inexistente cai na reta");
        check(figureIndex("1/9", "") == -1, "base inexistente");
    }

    check(near(driveShape(0, 0.0), 0.0) && near(driveShape(0, 0.5), std::tanh(0.5)), "overdrive é tanh");
    check(near(driveShape(1, 0.5), 1.5 * 0.5 - 0.5 * 0.125), "distortion é cúbica");
    check(near(driveShape(1, 1.0), 1.0) && near(driveShape(1, 3.0), 1.0) && near(driveShape(1, -3.0), -1.0), "distortion corta em ±1");
    check(near(driveShape(0, -0.7), -driveShape(0, 0.7)) && near(driveShape(1, -0.4), -driveShape(1, 0.4)), "formas são ímpares");
    check(near(driveOut(0, 0.0, 0.5), std::tanh(0.5)), "drive 0 dB não pré-amplifica");
    check(near(driveOut(0, 20.0, 0.1), std::tanh(1.0)), "drive 20 dB multiplica a entrada por 10");
    check(near(driveOut(1, 40.0, 0.01), 1.0), "drive 40 dB leva a distortion ao corte");
    check(specOf(daw::EffectKind::drive) != nullptr && specOf(daw::EffectKind::drive)->graph == Graph::drive &&
              specOf(daw::EffectKind::drive)->typeButtons,
          "overdrive tem desenho e botões de tipo");

    check(irStateOf("", false, false) == IrState::empty, "sem caminho é vazio");
    check(irStateOf("a.wav", true, true) == IrState::loaded, "IR lido é carregado");
    check(irStateOf("a.wav", false, false) == IrState::missing, "caminho sem arquivo é ausente");
    check(irStateOf("a.wav", false, true) == IrState::invalid, "arquivo que não carrega é inválido");
    check(specOf(daw::EffectKind::cabinet) != nullptr && specOf(daw::EffectKind::cabinet)->graph == Graph::file,
          "gabinete tem área do arquivo");

    const Spec* eq8 = specOf(daw::EffectKind::eq8);
    check(eq8 != nullptr && eq8->controls.size() == 24 && windowColumns(*eq8) == 8 && windowRows(*eq8) == 3,
          "EQ 8: 24 controles em 3 linhas de 8");
    {
        const EqPoint a{1000.0, 0.0, 1.0};
        const auto b = eqDrag(a, 1.0 / 3.0, -0.25, false);
        check(near(b.freq, 10000.0) && near(b.gain, 8.0) && near(b.q, 1.0), "arrasto: um terço da largura é uma década, para cima soma dB");
        check(near(eqDrag(a, 0.0, -0.25, true).gain, 1.2), "Shift: ajuste fino");
        check(near(eqDrag(a, 2.0, -2.0, false).freq, 20000.0) && near(eqDrag(a, -2.0, 2.0, false).gain, -12.0), "arrasto limitado");
        check(eqWheelQ(1.0, 0.2, false) > 1.0 && eqWheelQ(1.0, -0.2, false) < 1.0, "roda muda o Q nos dois sentidos");
        check(near(eqWheelQ(12.0, 1.0, false), 12.0) && near(eqWheelQ(0.3, -1.0, false), 0.3), "Q limitado");
        check(near(eq3PointFreq(1, 200.0, 3200.0), 800.0) && near(eq3PointFreq(0, 200.0, 3200.0), std::sqrt(4000.0)) &&
                  near(eq3PointFreq(2, 200.0, 3200.0), 8000.0),
              "pontos do EQ 3 no centro de cada parte");
        check(near(eqDefaultQ(0, 3), 0.707) && near(eqDefaultQ(1, 3), 1.0) && near(eqDefaultQ(4, 5), 0.707), "Q de fábrica");
    }
    check(format(Unit::q, 0.71) == "0,71" && format(Unit::q, 12.0) == "12,00", "Q sem ':1', 2 casas, vírgula");
    check(eq8 != nullptr && eq8->controls[13].key == std::string("b6-freq") && eq8->controls[13].preset == 3400.0,
          "banda 6 tem frequência com preset 3,4 kHz");

    check(eq8 != nullptr && eq8->bandButtons, "EQ 8 tem botões de banda");
    check(bandKey(0, "type") == "b1-type" && bandKey(7, "on") == "b8-on" && bandKey(2, "slope") == "b3-slope", "chaves de banda do motor");
    check(eq8IsCut(3) && eq8IsCut(4) && !eq8IsCut(0) && !eq8IsCut(1) && !eq8IsCut(2) && !eq8IsCut(5), "só corta-baixas e corta-altas têm inclinação");
    check(std::string(eq8TypeName(3)) == "Corta-baixas" && std::string(eq8TypeName(5)) == "Notch", "nomes dos tipos");
    {
        const int padraoTypes[8] = {3, 1, 0, 0, 0, 0, 2, 4};
        const bool padraoOn[8] = {false, true, true, true, true, true, true, false};
        const auto padrao = eq8Padrao();
        bool ok = true;
        for (int i = 0; i < 8; ++i) {
            ok = ok && padrao[i].type == padraoTypes[i] && padrao[i].on == padraoOn[i] && padrao[i].slope == 12;
        }
        check(ok, "padrão do desenho: tipos e ligadas por banda");
        const int presetTypes[8] = {3, 1, 0, 5, 0, 0, 2, 4};
        const auto preset = eq8Preset();
        ok = true;
        for (int i = 0; i < 8; ++i) {
            ok = ok && preset[i].type == presetTypes[i] && preset[i].on && preset[i].slope == 12;
        }
        check(ok, "preset Limpeza geral: tipos e todas ligadas");
    }

    check(eqFreqs().size() == 150 && near(eqFreqs().front(), 20.0) && near(eqFreqs().back(), 20000.0), "150 frequências de 20 Hz a 20 kHz");
    check(near(eqFreqToX(20.0), 0.0) && near(eqFreqToX(20000.0), 1.0) && near(eqFreqToX(1000.0), std::log10(50.0) / 3.0),
          "eixo de frequência em log");
    check(near(eqDbToY(0.0), 0.5) && near(eqDbToY(16.0), 0.0) && near(eqDbToY(-16.0), 1.0) && near(eqDbToY(40.0), 0.0) &&
              near(eqDbToY(-40.0), 1.0),
          "eixo de dB de +16 a -16, limitado");
    check(specOf(daw::EffectKind::eq5)->graph == Graph::eqResponse && specOf(daw::EffectKind::eq3)->graph == Graph::eqResponse &&
              specOf(daw::EffectKind::eq8)->graph == Graph::eqResponse,
          "EQ 3, 5 e 8 têm curva de resposta");

    {
        const Spec* geq = specOf(daw::EffectKind::geq10);
        check(geq != nullptr && geq->bandFaders && geq->graph == Graph::eqResponse && geq->controls.size() == 10 && windowRows(*geq) == 1,
              "EQ gráfico 10: 10 bandas, com curva");
        check(geq != nullptr && geq->controls[0].key == std::string("b1-gain") && geq->controls[9].key == std::string("b10-gain") &&
                  geq->controls[5].shortLabel == std::string("1 k") && geq->controls[9].shortLabel == std::string("16 k"),
              "EQ gráfico 10: chaves bN-gain e nomes das bandas");
        check(geq != nullptr && geq->controls[0].unit == Unit::db && near(geq->controls[0].min, -12.0) &&
                  near(geq->controls[0].max, 12.0) && near(geq->controls[0].def, 0.0) && near(geq->controls[0].preset, 0.0),
              "EQ gráfico 10: -12 a 12 dB, padrão 0");
    }

    {
        const Spec* g15 = specOf(daw::EffectKind::geq15);
        const Spec* g31 = specOf(daw::EffectKind::geq31);
        check(g15 != nullptr && g15->controls.size() == 15 && g31 != nullptr && g31->controls.size() == 31,
              "EQ gráfico 15 e 31: um ganho por banda");
        check(g31 != nullptr && g31->controls[0].shortLabel == std::string("20") && g31->controls[2].shortLabel == std::string("31,5") &&
                  g31->controls[30].shortLabel == std::string("20 k") && g31->controls[30].label == std::string("20 kHz") &&
                  g31->controls[30].key == std::string("b31-gain"),
              "EQ gráfico 31: nomes e chaves das bandas");
        check(bandShortName(1250.0) == "1,25 k" && bandShortName(12500.0) == "12,5 k" && bandShortName(100.0) == "100" &&
                  bandShortName(31.5) == "31,5" && bandShortName(16000.0) == "16 k",
              "nomes curtos: vírgula, sem zeros sobrando");
    }

    {
        AbCompare ab;
        const std::map<std::string, double> first{{"b1-gain", 3.0}, {"out", -1.0}};
        const std::map<std::string, double> second{{"b1-gain", -6.0}, {"out", 0.0}};
        check(ab.swap(first) == first && ab.active == 1, "A/B: B nasce igual a A");
        check(ab.swap(second) == first && ab.active == 0, "A/B: voltar para A devolve o que era A");
        check(ab.swap(first) == second && ab.active == 1, "A/B: B guardou o ajuste feito nele");
        ab.copyToOther(second);
        check(ab.swap(second) == second && ab.active == 0, "A/B: copiar deixa os dois lados iguais");
    }

    check(near(irCorrectedDb(-6.0, 1000.0, 20.0, 20000.0, 0.0, 1.0), -6.0) &&
              near(irCorrectedDb(-6.0, 1000.0, 20.0, 20000.0, 6.0, 1.0), 0.0) &&
              near(irCorrectedDb(-30.0, 1000.0, 20.0, 20000.0, 0.0, 0.0), 0.0),
          "gabinete: volume soma no IR e mistura 0 é o seco");
    check(std::abs(irCorrectedDb(0.0, 100.0, 100.0, 20000.0, 0.0, 1.0) + 3.0103) < 0.001 &&
              std::abs(irCorrectedDb(0.0, 8000.0, 20.0, 8000.0, 0.0, 1.0) + 3.0103) < 0.001,
          "gabinete: cortes com -3 dB na frequência de corte");

    check(near(reverbTailSeconds(0.0), 0.3) && near(reverbTailSeconds(1.0), 8.0) && near(reverbTailSeconds(2.0), 8.0) &&
              specOf(daw::EffectKind::reverb)->graph == Graph::reverbTail,
          "reverb: cauda desenhada de 0,3 s a 8 s");

    {
        const Control percent{"mix", "Mistura", Unit::percent, 0.0, 100.0, 25.0, 32.0, false, false, Map::percent};
        const auto [low, high] = autoRange(percent, 0.2, 0.7);
        const Control inverted{"x", "X", Unit::percent, 0.0, 100.0, 0.0, 0.0, false, false, Map::inverse};
        const auto [a, b] = autoRange(inverted, 0.2, 0.7);
        check(near(low, 0.2) && near(high, 0.7) && a < b, "automação: faixa na posição do botão, sempre em ordem");
    }

    check(irReason("IR silencioso (todas as amostras são zero)") == "IR silencioso (todas as amostras são zero)." &&
              irReason("arquivo do IR não encontrado: C:\\a.wav") == "arquivo do IR não encontrado." && irReason("").empty(),
          "motivo do IR inválido sem o caminho");

    if (failures == 0) {
        std::cout << "fx_model_test OK\n";
    }
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
