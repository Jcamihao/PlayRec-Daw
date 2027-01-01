#pragma once

#include <algorithm>
#include <cmath>

namespace daw::ui {
// Zoom e rolagem horizontal da timeline, em compassos. Sem JUCE: o teste em tests/ usa só este arquivo.
// A área de clipes mostra visibleBars() compassos a partir de scrollBars(). O zoom mantém fixo o
// compasso que está na fração `anchor` da área (0 = borda esquerda, 1 = borda direita).
class TimelineZoom {
public:
    static constexpr double kDefaultBars = 32.0;     // vista inicial; também a extensão mínima da rolagem
    static constexpr double kMinVisibleBars = 1.0;   // zoom máximo: um compasso na tela
    static constexpr double kMinMaxVisibleBars = 40.0;  // zoom mínimo: os 40 compassos do design, ou o projeto todo
    static constexpr double kTailBars = 8.0;         // folga depois do último clipe
    static constexpr double kWheelStep = 1.25;       // fator de zoom por passo da roda
    static constexpr double kKeyStep = 1.5;          // fator de zoom por tecla
    static constexpr double kScrollFraction = 0.125; // Shift+roda: fração da vista por clique da roda
    static constexpr double kWheelNotch = 0.234;    // delta do JUCE para um clique da roda no Windows

    double visibleBars() const { return visible_; }
    double scrollBars() const { return scroll_; }

    // Extensão rolável: até o fim do último clipe mais a folga, e nunca menos que a vista inicial.
    // A folga acompanha a do W (4% do projeto) nos projetos longos, para ele sempre caber.
    static double extentFor(double lastEndBars)
    {
        return std::max(kDefaultBars, lastEndBars + std::max(kTailBars, lastEndBars * 0.04));
    }

    // Limite do zoom out: 40 compassos ou, em projeto longo, a extensão inteira.
    static double maxVisibleFor(double extentBars) { return std::max(kMinMaxVisibleBars, extentBars); }

    // Rótulos da régua: passo do design (1 até 18 compassos na tela, 2 até 36, 4 acima),
    // dobrado enquanto dois rótulos ficariam mais perto que minPx.
    static int labelStep(double visible, double pxPerBar, double minPx)
    {
        const int design = visible <= 18.0 ? 1 : visible <= 36.0 ? 2 : 4;
        return std::max(design, ruleStep(pxPerBar, minPx));
    }

    // Passo em potência de 2 (em compassos) que deixa pelo menos minPx entre marcas.
    static int ruleStep(double pxPerBar, double minPx)
    {
        int step = 1;
        while (step < 4096 && step * pxPerBar < minPx) {
            step *= 2;
        }
        return step;
    }

    // Primeiro índice k com k * step >= scrollBars (k nunca é negativo).
    static long long firstIndex(double scrollBars, int step)
    {
        return std::max(0LL, static_cast<long long>(std::ceil(scrollBars / step)));
    }

    // x (px a partir da borda esquerda da área) do compasso bars.
    float xOfBar(double bars, float areaWidth) const
    {
        return static_cast<float>((bars - scroll_) / visible_ * areaWidth);
    }

    // Compasso sob x (px a partir da borda esquerda da área).
    double barAtX(double x, float areaWidth) const
    {
        return areaWidth > 0.0f ? scroll_ + x / areaWidth * visible_ : scroll_;
    }

    // Fração da área onde cai o compasso (0 = borda esquerda; fora de 0..1 = fora da tela).
    double fractionOf(double bars) const { return (bars - scroll_) / visible_; }

    // Quanto a vista anda por passo do Shift+roda, em compassos.
    // delta é o da roda (positivo ou negativo): anda em proporção, sem passar de 4 cliques por evento.
    double scrollStep(double delta = kWheelNotch) const
    {
        return visible_ * kScrollFraction * std::clamp(std::abs(delta) / kWheelNotch, 0.1, 4.0);
    }

    // Multiplica a vista visível; o compasso na fração anchor fica no mesmo lugar (quando não há limite).
    void zoom(double factor, double anchor, double extentBars)
    {
        const double pinned = scroll_ + anchor * visible_;
        visible_ = std::clamp(visible_ * factor, kMinVisibleBars, maxVisibleFor(extentBars));
        scroll_ = pinned - anchor * visible_;
        clampScroll(extentBars);
    }

    void scrollBy(double bars, double extentBars)
    {
        scroll_ += bars;
        clampScroll(extentBars);
    }

    // H: altura de cada faixa normal, dividindo o que sobra da área (de 32 a 160 px)
    static float fitHeight(float area, int rows)
    {
        return std::clamp(std::floor(area / static_cast<float>(std::max(1, rows))), 32.0f, 160.0f);
    }

    // Vista exata (W e voltar ao zoom de antes): limita visível e rolagem aos mesmos limites do zoom
    void show(double scroll, double visible, double extentBars)
    {
        visible_ = std::clamp(visible, kMinVisibleBars, maxVisibleFor(extentBars));
        scroll_ = scroll;
        clampScroll(extentBars);
    }

    // Zoom no limite e rolagem entre o início e o fim da extensão (ou 0 se a vista já cobre tudo).
    void clampScroll(double extentBars)
    {
        visible_ = std::min(visible_, maxVisibleFor(extentBars));  // o projeto encolheu: o zoom out também
        scroll_ = std::clamp(scroll_, 0.0, std::max(0.0, extentBars - visible_));
    }

private:
    double visible_ = kDefaultBars;
    double scroll_ = 0.0;
};
}  // namespace daw::ui
