// Teste standalone da conta de zoom e rolagem da timeline (ui/timeline/TimelineZoom.h). Sem JUCE.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/timeline_zoom_test.cpp -o <bin> && <bin>
#include "ui/timeline/TimelineZoom.h"

#include <cmath>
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

bool near(double a, double b)
{
    return std::fabs(a - b) < 1e-6;
}

using daw::ui::TimelineZoom;

void testFitHeight()
{
    check(near(TimelineZoom::fitHeight(525.0f, 5), 105.0), "H divide a área pelas faixas");
    check(near(TimelineZoom::fitHeight(525.0f, 3), 160.0), "H não passa de 160");
    check(near(TimelineZoom::fitHeight(525.0f, 40), 32.0) && near(TimelineZoom::fitHeight(-80.0f, 0), 32.0), "H não fica abaixo de 32");
}

void testDefaults()
{
    TimelineZoom zoom;
    check(near(zoom.visibleBars(), 32.0), "vista inicial de 32 compassos");
    check(near(zoom.scrollBars(), 0.0), "rolagem inicial no início");
    check(near(TimelineZoom::extentFor(0.0), 32.0), "sem clipes, extensão de 32 compassos");
    check(near(TimelineZoom::extentFor(40.0), 48.0), "extensão = fim do último clipe + folga de 8");
    check(near(TimelineZoom::extentFor(100.0), 108.0), "clipe longo estende a rolagem");
}

void testZoomKeepsAnchor()
{
    TimelineZoom zoom;
    zoom.scrollBy(10.0, 1000.0);
    const double anchor = 0.3;
    const double before = zoom.scrollBars() + anchor * zoom.visibleBars();
    zoom.zoom(1.0 / TimelineZoom::kWheelStep, anchor, 1000.0);
    const double after = zoom.scrollBars() + anchor * zoom.visibleBars();
    check(near(before, after), "zoom in mantém o compasso da âncora parado");
    check(zoom.visibleBars() < 32.0, "zoom in diminui a vista");
    const double before2 = zoom.scrollBars() + 0.5 * zoom.visibleBars();
    zoom.zoom(TimelineZoom::kKeyStep, 0.5, 1000.0);
    check(near(before2, zoom.scrollBars() + 0.5 * zoom.visibleBars()), "zoom out pela tecla mantém o centro");
}

void testLimits()
{
    TimelineZoom zoom;
    zoom.zoom(1e-9, 0.5, 1000.0);
    check(near(zoom.visibleBars(), TimelineZoom::kMinVisibleBars), "zoom máximo: 1 compasso");
    zoom.zoom(1e9, 0.5, TimelineZoom::extentFor(0.0));
    check(near(zoom.visibleBars(), 40.0), "zoom mínimo: 40 compassos em projeto curto");
    zoom.zoom(1e9, 0.5, TimelineZoom::extentFor(600.0));
    check(near(zoom.visibleBars(), 624.0), "projeto longo cabe inteiro, com a folga do W");
    zoom.show(0.0, 1040.0, TimelineZoom::extentFor(1000.0));
    check(near(zoom.visibleBars(), 1040.0), "W cabe em projeto longo");
    zoom.clampScroll(TimelineZoom::extentFor(0.0));
    check(near(zoom.visibleBars(), 40.0), "projeto encolheu, o zoom volta ao limite");
}

void testScrollClamp()
{
    TimelineZoom zoom;
    zoom.scrollBy(100.0, 40.0);
    check(near(zoom.scrollBars(), 8.0), "rolagem para no fim da extensão (40 - 32)");
    zoom.scrollBy(-100.0, 40.0);
    check(near(zoom.scrollBars(), 0.0), "rolagem não passa do início");
    zoom.zoom(16.0, 0.5, 40.0);
    zoom.scrollBy(50.0, 40.0);
    check(near(zoom.scrollBars(), 0.0), "vista maior que a extensão não rola");
}

void testMapping()
{
    TimelineZoom zoom;
    zoom.scrollBy(5.0, 100.0);
    check(near(zoom.xOfBar(5.0, 800.0f), 0.0f), "compasso da rolagem cai na borda esquerda");
    check(near(zoom.xOfBar(37.0, 800.0f), 800.0f), "fim da vista cai na borda direita");
    check(near(zoom.barAtX(400.0, 800.0f), 21.0), "meio da área é o compasso 21");
    check(near(zoom.fractionOf(5.0), 0.0), "fração do compasso de rolagem é 0");
    check(near(zoom.barAtX(zoom.xOfBar(12.25, 640.0f), 640.0f), 12.25), "barAtX inverte xOfBar");
    check(near(zoom.barAtX(10.0, 0.0f), 5.0), "área sem largura devolve a rolagem");
}

void testSteps()
{
    check(TimelineZoom::ruleStep(31.25, 44.0) == 2, "régua: 2 compassos quando cabe o rótulo");
    check(TimelineZoom::ruleStep(10.0, 6.0) == 1, "grade: um compasso quando sobra espaço");
    check(TimelineZoom::ruleStep(2.0, 6.0) == 4, "grade: 4 compassos quando o zoom está baixo");
    check(TimelineZoom::ruleStep(0.5, 6.0) == 16, "grade: potência de 2 até caber");
    check(TimelineZoom::labelStep(16.0, 100.0, 44.0) == 1, "rótulo de 1 em 1 até 18 compassos");
    check(TimelineZoom::labelStep(32.0, 40.0, 44.0) == 2, "rótulo de 2 em 2 até 36");
    check(TimelineZoom::labelStep(40.0, 30.0, 44.0) == 4, "rótulo de 4 em 4 acima");
    check(TimelineZoom::labelStep(16.0, 30.0, 44.0) == 2, "janela estreita dobra o passo");
    check(TimelineZoom::labelStep(624.0, 1.2, 44.0) == 64, "projeto longo dobra até não sobrepor");
    check(TimelineZoom::firstIndex(0.0, 4) == 0, "primeiro índice no início");
    check(TimelineZoom::firstIndex(5.0, 4) == 2, "primeiro índice arredonda para cima");
    check(TimelineZoom::firstIndex(8.0, 4) == 2, "múltiplo exato conta");
    check(TimelineZoom::firstIndex(-3.0, 4) == 0, "índice nunca negativo");
}
}  // namespace

int main()
{
    testDefaults();
    testFitHeight();
    testZoomKeepsAnchor();
    testLimits();
    testScrollClamp();
    testMapping();
    testSteps();
    if (failures == 0) {
        std::printf("timeline_zoom_test: OK\n");
        return 0;
    }
    std::printf("timeline_zoom_test: %d falha(s)\n", failures);
    return 1;
}
