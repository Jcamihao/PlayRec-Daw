#include "ui/fx/FxGraphs.h"

#include "core/AmpTone.h"
#include "core/NoiseGate.h"
#include "ui/fx/FxModel.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>

namespace daw::ui::fxgraph {
namespace {
juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }

void label(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const char* colour,
           juce::Justification justification, int weight = 400)
{
    draw::drawText(g, text, area, fonts::text(11.0f, weight), token(colour), justification);
}

void dashed(juce::Graphics& g, juce::Line<float> line)
{
    const float dashes[] = {4.0f, 4.0f};
    g.setColour(token("texto-apoio"));
    g.drawDashedLine(line, dashes, 2, 1.0f);
}
}  // namespace

juce::Rectangle<float> eqPlot(juce::Rectangle<float> area, bool card, bool full)
{
    return full ? area : area.withTrimmedTop(26.0f).withTrimmedBottom(card ? 28.0f : 26.0f).reduced(9.0f, 0.0f);
}

void eqResponseCurve(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& db, bool on, bool card,
                     bool full)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto plot = eqPlot(area, card, full);
    const auto x = [&](double freq) { return plot.getX() + static_cast<float>(fx::eqFreqToX(freq)) * plot.getWidth(); };
    const auto y = [&](double level) { return plot.getY() + static_cast<float>(fx::eqDbToY(level)) * plot.getHeight(); };
    g.setColour(token("grade-forte"));
    for (const double level : {12.0, 6.0, -6.0, -12.0}) {
        g.fillRect(plot.getX(), y(level), plot.getWidth(), 1.0f);
    }
    for (const double freq : {50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0}) {
        if (full || freq == 100.0 || freq == 1000.0 || freq == 10000.0) {
            g.fillRect(x(freq), plot.getY(), 1.0f, plot.getHeight());
        }
    }
    dashed(g, {plot.getX(), y(0.0), plot.getRight(), y(0.0)});
    const auto& freqs = fx::eqFreqs();
    juce::Path line;
    for (std::size_t i = 0; i < freqs.size() && i < db.size(); ++i) {
        if (i == 0) {
            line.startNewSubPath(x(freqs[i]), y(db[i]));
        } else {
            line.lineTo(x(freqs[i]), y(db[i]));
        }
    }
    if (on && !line.isEmpty()) {
        juce::Path fill = line;
        fill.lineTo(plot.getRight(), y(0.0));
        fill.lineTo(plot.getX(), y(0.0));
        fill.closeSubPath();
        g.setColour(token("lampada").withAlpha(0.2f));
        g.fillPath(fill);
        g.setColour(token("lampada"));
        g.strokePath(line, juce::PathStrokeType{2.0f});
    } else {
        // desligado: linha reta e a curva guardada em tracejado
        juce::Path kept;
        const float dashes[] = {4.0f, 4.0f};
        juce::PathStrokeType{1.5f}.createDashedStroke(kept, line, dashes, 2);
        g.setColour(token("texto-apoio"));
        g.fillPath(kept);
        g.setColour(token("texto-desabilitado"));
        g.fillRect(plot.getX(), y(0.0) - 1.0f, plot.getWidth(), 2.0f);
    }
    if (full) {
        for (const auto& [level, text] : {std::pair{12.0, "+12"}, std::pair{6.0, "+6"}, std::pair{0.0, "0"},
                                          std::pair{-6.0, "\xe2\x88\x92" "6"}, std::pair{-12.0, "\xe2\x88\x92" "12"}}) {
            label(g, juce::String::fromUTF8(text), {area.getX() + 4.0f, y(level) - 7.0f, 30.0f, 13.0f}, "texto-apoio",
                  juce::Justification::centredLeft);
        }
    } else {
        label(g, "Resposta", area.withHeight(26.0f).reduced(9.0f, 0.0f), card ? "texto-apoio" : "texto",
              juce::Justification::centredLeft, card ? 400 : 700);
    }
    const auto foot = area.withTop(area.getBottom() - (full ? 16.0f : 26.0f));
    for (const auto& [freq, text] : {std::pair{100.0, "100 Hz"}, std::pair{1000.0, "1 kHz"}, std::pair{10000.0, "10 kHz"}}) {
        label(g, text, {x(freq) - 30.0f, foot.getY(), 60.0f, foot.getHeight()}, "texto-apoio", juce::Justification::centred);
    }
    if (!on) {
        const juce::Rectangle<float> badge{area.getRight() - 85.0f, area.getY() + 5.0f, 80.0f, 20.0f};
        g.setColour(token("controle"));
        g.fillRect(badge);
        label(g, "Desligado", badge, "texto", juce::Justification::centred, 700);
    }
}

void irResponse(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& raw,
                const std::vector<double>& corrected, double lowCutHz, double highCutHz, bool on)
{
    const auto plot = area.withTrimmedTop(24.0f).withTrimmedBottom(18.0f);
    const auto x = [&](double freq) { return plot.getX() + static_cast<float>(fx::eqFreqToX(freq)) * plot.getWidth(); };
    const auto y = [&](double db) {
        return plot.getY() + static_cast<float>((12.0 - std::clamp(db, -36.0, 12.0)) / 48.0) * plot.getHeight();
    };
    g.setColour(token("grade-forte"));
    for (const double db : {0.0, -12.0, -24.0}) {
        g.fillRect(plot.getX(), y(db), plot.getWidth(), 1.0f);
    }
    for (const double freq : {100.0, 1000.0, 10000.0}) {
        g.fillRect(x(freq), plot.getY(), 1.0f, plot.getHeight());
    }
    const auto& freqs = fx::eqFreqs();
    const auto lineOf = [&](const std::vector<double>& db) {
        juce::Path path;
        for (std::size_t i = 0; i < std::min(db.size(), freqs.size()); ++i) {
            i == 0 ? path.startNewSubPath(x(freqs[i]), y(db[i])) : path.lineTo(x(freqs[i]), y(db[i]));
        }
        return path;
    };
    if (auto fill = lineOf(raw); !fill.isEmpty()) {
        fill.lineTo(plot.getRight(), plot.getBottom());
        fill.lineTo(plot.getX(), plot.getBottom());
        fill.closeSubPath();
        g.setColour(token("texto-apoio").withAlpha(0.22f));
        g.fillPath(fill);
    }
    if (on) {
        if (lowCutHz > 20.5) {
            dashed(g, {x(lowCutHz), plot.getY(), x(lowCutHz), plot.getBottom()});
        }
        if (highCutHz < 19999.0) {
            dashed(g, {x(highCutHz), plot.getY(), x(highCutHz), plot.getBottom()});
        }
        g.setColour(token("lampada"));
        g.strokePath(lineOf(corrected), juce::PathStrokeType{2.0f});
    } else {
        g.setColour(token("texto-desabilitado"));
        g.fillRect(plot.getX(), y(0.0) - 1.0f, plot.getWidth(), 2.0f);
        juce::Path kept;
        const float dashes[] = {4.0f, 4.0f};
        juce::PathStrokeType{1.5f}.createDashedStroke(kept, lineOf(corrected), dashes, 2);
        g.setColour(token("texto-apoio"));
        g.fillPath(kept);
    }
    for (const auto& [freq, text] : {std::pair{100.0, "100 Hz"}, std::pair{1000.0, "1 kHz"}, std::pair{10000.0, "10 kHz"}}) {
        label(g, text, {x(freq) - 30.0f, plot.getBottom() + 2.0f, 60.0f, 15.0f}, "texto-apoio", juce::Justification::centred);
    }
}

void reverbTail(juce::Graphics& g, juce::Rectangle<float> area, double room, double damping, double mix, double preDelay,
                bool on, bool card)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const double tail = fx::reverbTailSeconds(room);
    const float base = area.getBottom() - 1.0f - (card ? 28.0f : 18.0f);
    const float top = area.getY() + 29.0f;
    // eixo do tempo em raiz quadrada, 0 a 6 s: o começo, onde está o que se ajusta, fica mais largo
    const auto x = [&](double t) {
        return area.getX() + 6.0f + static_cast<float>(std::sqrt(std::clamp(t, 0.0, 6.0) / 6.0)) * (area.getWidth() - 12.0f);
    };
    const std::pair<double, const char*> marks[] = {{0.05, "50 ms"}, {0.25, "250 ms"}, {1.0, "1 s"}, {2.0, "2 s"}, {4.0, "4 s"}};
    g.setColour(token("grade-forte"));
    for (const auto& [t, text] : marks) {
        g.fillRect(x(t), area.getY(), 1.0f, area.getHeight());
    }
    g.fillRect(area.getX(), base, area.getWidth(), 1.0f);
    for (const auto& [t, text] : marks) {
        if (!card || t > 0.1) {  // na peça os dois primeiros rótulos se encostam
            label(g, text, {x(t) + 3.0f, base + 4.0f, 46.0f, 14.0f}, "texto-apoio", juce::Justification::centredLeft);
        }
    }
    const float height = base - top;
    const float wet = 0.3f + 0.68f * static_cast<float>(mix);
    g.setColour(token("controle-ativo"));
    const float direct = height * (1.0f - static_cast<float>(mix) * 0.75f);
    g.fillRect(area.getX() + 4.0f, base - direct, 5.0f, direct);
    if (on) {
        const auto envelope = [&](double seconds) {
            juce::Path path;
            for (int i = 0; i <= 80; ++i) {
                const double t = preDelay + std::pow(i / 80.0, 2.0) * (6.0 - preDelay);
                const float y = base - height * wet * static_cast<float>(std::exp(-3.4 * (t - preDelay) / seconds));
                i == 0 ? path.startNewSubPath(x(t), y) : path.lineTo(x(t), y);
            }
            return path;
        };
        const auto line = envelope(tail);
        juce::Path fill = line;
        fill.lineTo(x(6.0), base);
        fill.lineTo(x(preDelay), base);
        fill.closeSubPath();
        g.setColour(token("lampada").withAlpha(0.2f));
        g.fillPath(fill);
        g.setColour(token("lampada"));
        g.strokePath(line, juce::PathStrokeType{2.0f});
        g.fillRect(x(preDelay) - 1.0f, base - height * wet, 2.0f, height * wet);
        // primeiras reflexões: seis riscos, mais espaçados numa sala maior
        constexpr double jitter[6] = {0.85, 1.20, 0.75, 1.05, 1.30, 0.90};
        for (int i = 0; i < 6; ++i) {
            const double t = preDelay + 0.006 + 0.012 * i * jitter[i] * (1.0 + room);
            const float length = height * wet * (0.95f - static_cast<float>(i) * 0.09f);
            g.fillRect(x(t), base - length, 1.0f, length);
        }
        juce::Path highs;
        const float dashes[] = {4.0f, 4.0f};
        juce::PathStrokeType{1.5f}.createDashedStroke(highs, envelope(tail * (1.0 - 0.75 * damping)), dashes, 2);
        g.setColour(token("texto-apoio"));
        g.fillPath(highs);
    }
    label(g, "Cauda no tempo", {area.getX() + 9.0f, area.getY() + 5.0f, 120.0f, 15.0f}, card ? "texto-apoio" : "texto",
          juce::Justification::centredLeft, card ? 400 : 700);
    if (!on) {
        label(g, "Desligado: o som passa direto", area, "texto", juce::Justification::centred, 700);
    } else if (!card) {
        label(g, utf8("primeira barra: som direto. Tracejado: agudos"),
              {area.getX() + 110.0f, area.getY() + 5.0f, 280.0f, 15.0f}, "texto-apoio", juce::Justification::centredLeft);
        label(g, "Dura " + utf8(fx::decimal(tail, 1)) + " s", {area.getRight() - 90.0f, area.getY() + 5.0f, 81.0f, 15.0f},
              "visor-texto", juce::Justification::centredRight, 700);
    }
}

void reverbWidth(juce::Graphics& g, juce::Rectangle<float> area, double width, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const juce::Point<float> centre{area.getCentreX(), area.getBottom() - 24.0f};
    const float radius = std::min(area.getWidth() / 2.0f - 14.0f, area.getHeight() - 54.0f);
    const auto sector = [&](double degrees) {
        const auto angle = static_cast<float>(juce::degreesToRadians(degrees));
        juce::Path path;
        path.startNewSubPath(centre);
        path.addCentredArc(centre.x, centre.y, radius, radius, 0.0f, -angle, angle);
        path.lineTo(centre);
        path.closeSubPath();
        return path;
    };
    g.setColour(token("grade-forte"));
    g.strokePath(sector(90.0), juce::PathStrokeType{1.0f});
    g.fillRect(centre.x, centre.y - radius, 1.0f, radius);
    if (on) {
        const auto fan = sector(10.0 + 80.0 * std::clamp(width, 0.0, 1.0));
        g.setColour(token("lampada").withAlpha(0.2f));
        g.fillPath(fan);
        g.setColour(token("lampada"));
        g.strokePath(fan, juce::PathStrokeType{2.0f});
    }
    label(g, "Largura", {area.getX() + 9.0f, area.getY() + 5.0f, 90.0f, 15.0f}, "texto", juce::Justification::centredLeft, 700);
    if (on) {
        label(g, juce::String(juce::roundToInt(width * 100.0)) + "%", {area.getRight() - 59.0f, area.getY() + 5.0f, 50.0f, 15.0f},
              "visor-texto", juce::Justification::centredRight, 700);
    }
    const float foot = area.getBottom() - 18.0f;
    label(g, "E", {centre.x - radius - 6.0f, foot, 14.0f, 14.0f}, "texto-apoio", juce::Justification::centred);
    label(g, "Centro", {centre.x - 30.0f, foot, 60.0f, 14.0f}, "texto-apoio", juce::Justification::centred);
    label(g, "D", {centre.x + radius - 8.0f, foot, 14.0f, 14.0f}, "texto-apoio", juce::Justification::centred);
}

void reverbTailCell(juce::Graphics& g, juce::Rectangle<float> area, double seconds, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    label(g, "Cauda", area.withHeight(20.0f), "texto-apoio", juce::Justification::centred, 700);
    const juce::Rectangle<float> bar{area.getCentreX() - 27.0f, area.getY() + 39.0f, 54.0f, 13.0f};
    g.setColour(token("controle-ativo"));
    g.drawRect(bar, 1.0f);
    if (on) {
        const float width = static_cast<float>(std::clamp(seconds / 6.0, 0.0, 1.0)) * (bar.getWidth() - 2.0f);
        g.setColour(token("lampada"));
        g.fillRect(bar.getRight() - 1.0f - width, bar.getY() + 1.0f, width, bar.getHeight() - 2.0f);
    }
    label(g, on ? utf8(fx::decimal(seconds, 1)) + " s" : juce::String::fromUTF8("\xe2\x80\x93"),
          area.withTop(area.getBottom() - 24.0f), "visor-texto", juce::Justification::centred, 700);
}

void compressorCurve(juce::Graphics& g, juce::Rectangle<float> area, double thresholdDb, double ratio, bool on,
                     double inputDb, bool card)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto plot = card ? area.withTrimmedTop(26.0f).withTrimmedBottom(28.0f).reduced(9.0f, 0.0f) : area;
    const auto x = [&](double db) { return plot.getX() + static_cast<float>((db + 60.0) / 60.0) * plot.getWidth(); };
    const auto y = [&](double db) { return plot.getBottom() - static_cast<float>((db + 60.0) / 60.0) * plot.getHeight(); };
    g.setColour(token("grade-forte"));
    for (int k = 1; k < 5; ++k) {
        g.fillRect(plot.getX() + plot.getWidth() * 0.2f * k, plot.getY(), 1.0f, plot.getHeight());
        g.fillRect(plot.getX(), plot.getY() + plot.getHeight() * 0.2f * k, plot.getWidth(), 1.0f);
    }
    dashed(g, {x(-60.0), y(-60.0), x(0.0), y(0.0)});
    juce::Path line;
    line.startNewSubPath(x(-60.0), y(-60.0));
    for (int db = -59; db <= 0; ++db) {
        line.lineTo(x(db), y(on ? fx::compressorOutDb(db, thresholdDb, ratio) : db));
    }
    if (on) {
        juce::Path fill = line;
        fill.lineTo(x(0.0), plot.getBottom());
        fill.closeSubPath();
        g.setColour(token("lampada").withAlpha(0.2f));
        g.fillPath(fill);
        dashed(g, {x(thresholdDb), plot.getY(), x(thresholdDb), plot.getBottom()});
    }
    g.setColour(token(on ? "lampada" : "texto-desabilitado"));
    g.strokePath(line, juce::PathStrokeType{2.0f});
    if (inputDb > -60.0) {
        const double in = std::min(inputDb, 0.0);
        g.setColour(token("texto"));
        g.fillEllipse(x(in) - 4.0f, y(on ? fx::compressorOutDb(in, thresholdDb, ratio) : in) - 4.0f, 8.0f, 8.0f);
    }
    const auto top = area.withHeight(26.0f).reduced(9.0f, 0.0f);
    label(g, "Curva", top, card ? "texto-apoio" : "texto", juce::Justification::centredLeft, card ? 400 : 700);
    if (card) {
        label(g, "Limiar " + utf8(fx::format(fx::Unit::db, thresholdDb)), top, "visor-texto",
              juce::Justification::centredRight, 700);
        const auto foot = area.withTop(area.getBottom() - 26.0f).reduced(9.0f, 0.0f);
        label(g, utf8("\xe2\x88\x92" "60"), foot, "texto-apoio", juce::Justification::centredLeft);
        label(g, "Entrada", foot, "texto-apoio", juce::Justification::centred);
        label(g, "0 dB", foot, "texto-apoio", juce::Justification::centredRight);
    } else {
        label(g, utf8(fx::format(fx::Unit::ratio, on ? ratio : 1.0)), top, "visor-texto",
              juce::Justification::centredRight, 700);
    }
}

void History::push(float inDb, float outDb)
{
    std::rotate(in.begin(), in.begin() + 1, in.end());
    std::rotate(out.begin(), out.begin() + 1, out.end());
    in.back() = inDb;
    out.back() = outDb;
}

void levelHistory(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double thresholdDb, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto plot = area.withTrimmedTop(23.0f);
    const auto y = [&](double db) {
        return plot.getY() + static_cast<float>((6.0 - std::max(-48.0, db)) / 54.0) * plot.getHeight();
    };
    const auto x = [&](std::size_t i) {
        return plot.getX() + plot.getWidth() * static_cast<float>(i) / static_cast<float>(History::size - 1);
    };
    g.setColour(token("grade-forte"));
    for (const int db : {0, -12, -24, -36}) {
        g.fillRect(plot.getX(), y(db), plot.getWidth(), 1.0f);
    }
    juce::Path in, out;
    in.startNewSubPath(x(0), plot.getBottom());
    for (std::size_t i = 0; i < History::size; ++i) {
        in.lineTo(x(i), std::min(y(history.in[i]), plot.getBottom()));
        const juce::Point<float> p{x(i), std::min(y(history.out[i]), plot.getBottom() - 1.0f)};
        i == 0 ? out.startNewSubPath(p) : out.lineTo(p);
    }
    in.lineTo(x(History::size - 1), plot.getBottom());
    g.setColour(token("controle"));
    g.fillPath(in);
    g.setColour(token(on ? "lampada" : "texto-desabilitado"));
    g.strokePath(out, juce::PathStrokeType{2.0f});
    if (on) {
        dashed(g, {plot.getX(), y(thresholdDb), plot.getRight(), y(thresholdDb)});
    }
    const auto top = area.withHeight(23.0f).reduced(9.0f, 0.0f);
    label(g, utf8("N\xc3\xadvel no tempo"), top, "texto", juce::Justification::centredLeft, 700);
    if (on) {
        label(g, "fundo: entrada", top.withTrimmedLeft(92.0f), "texto-apoio", juce::Justification::centredLeft);
        label(g, "Limiar " + utf8(fx::format(fx::Unit::db, thresholdDb)), top, "visor-texto",
              juce::Justification::centredRight, 700);
    } else {
        label(g, "Desligado: o som passa direto", plot, "texto-apoio", juce::Justification::centred);
    }
}

void compressorMeters(juce::Graphics& g, juce::Rectangle<float> area, const EffectMeter& meter, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const float column = area.getWidth() / 3.0f;
    const auto level = [](double db) { return static_cast<float>(std::clamp((db + 60.0) / 66.0, 0.0, 1.0)); };
    const char* names[] = {"Entra", "Reduz", "Sai"};
    for (int i = 0; i < 3; ++i) {
        const juce::Rectangle<float> cell{area.getX() + column * i, area.getY(), column, area.getHeight()};
        label(g, names[i], cell.withHeight(22.0f), "texto", juce::Justification::centred, 700);
        const juce::Rectangle<float> bar{cell.getCentreX() - 7.0f, cell.getY() + 22.0f, 14.0f, cell.getHeight() - 48.0f};
        g.setColour(token("controle-ativo"));
        g.drawRect(bar, 1.0f);
        const float fraction = i == 1 ? static_cast<float>(std::clamp(meter.reductionDb / 20.0, 0.0, 1.0))
                                      : level(i == 0 ? meter.inDb : meter.outDb);
        const float height = fraction * (bar.getHeight() - 2.0f);
        for (float d = 0.0f; d + 3.0f <= height; d += 5.0f) {
            const float top = i == 1 ? bar.getY() + 1.0f + d : bar.getBottom() - 4.0f - d;
            const float at = d / (bar.getHeight() - 2.0f);
            g.setColour(token(i == 1 ? (on ? "lampada" : "texto-desabilitado")
                                     : (at > 0.89f ? "medidor-pico" : at > 0.8f ? "medidor-alto" : "medidor")));
            g.fillRect(bar.getX() + 1.0f, top, bar.getWidth() - 2.0f, 3.0f);
        }
        const double db = i == 0 ? meter.inDb : meter.outDb;
        const juce::String text =
            i == 1 ? (meter.reductionDb < 0.05 ? juce::String{"0,0"} : utf8(fx::decimal(-meter.reductionDb, 1)))
                   : (db <= -100.0 ? draw::kMinus + draw::kInfinity : utf8(fx::decimal(db, 1)));
        label(g, text, cell.withTop(cell.getBottom() - 24.0f), "visor-texto", juce::Justification::centred, 600);
    }
}

void reductionCell(juce::Graphics& g, juce::Rectangle<float> area, double reductionDb, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    label(g, utf8("Redu\xc3\xa7\xc3\xa3o"), area.withHeight(20.0f), "texto-apoio", juce::Justification::centred, 700);
    const juce::Rectangle<float> bar{area.getCentreX() - 27.0f, area.getY() + 39.0f, 54.0f, 13.0f};
    g.setColour(token("controle-ativo"));
    g.drawRect(bar, 1.0f);
    const float width = static_cast<float>(std::clamp(reductionDb / 20.0, 0.0, 1.0)) * (bar.getWidth() - 2.0f);
    g.setColour(token(on ? "lampada" : "texto-desabilitado"));
    g.fillRect(bar.getRight() - 1.0f - width, bar.getY() + 1.0f, width, bar.getHeight() - 2.0f);
    label(g, (reductionDb < 0.05 ? juce::String{"0,0"} : utf8(fx::decimal(-reductionDb, 1))) + " dB",
          area.withTop(area.getBottom() - 24.0f), "visor-texto", juce::Justification::centred, 700);
}
void driveWave(juce::Graphics& g, juce::Rectangle<float> area, int type, double driveDb, bool on, bool card)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto plot = card ? area.withTrimmedTop(26.0f).withTrimmedBottom(28.0f).reduced(9.0f, 0.0f) : area;
    const float mid = plot.getCentreY();
    const float amp = plot.getHeight() * 0.5f - 4.0f;
    constexpr int n = 240;
    const auto x = [&](int i) { return plot.getX() + plot.getWidth() * static_cast<float>(i) / static_cast<float>(n); };
    const auto y = [&](double v) { return mid - static_cast<float>(v) * amp; };
    g.setColour(token("grade-forte"));
    g.fillRect(plot.getX(), plot.getY(), plot.getWidth(), 1.0f);
    g.fillRect(plot.getX(), plot.getBottom() - 1.0f, plot.getWidth(), 1.0f);
    dashed(g, {plot.getX(), mid, plot.getRight(), mid});
    // Entrada de desenho: seno de 0,5 de amplitude, dois ciclos. Tracejado: um traço sim, um não.
    constexpr double input = 0.5;
    g.setColour(token("texto-apoio"));
    for (int i = 0; i < n; ++i) {
        if ((i / 4) % 2 == 0) {
            const double a = 4.0 * juce::MathConstants<double>::pi * i / n;
            const double b = 4.0 * juce::MathConstants<double>::pi * (i + 1) / n;
            g.drawLine(x(i), y(input * std::sin(a)), x(i + 1), y(input * std::sin(b)), 1.0f);
        }
    }
    juce::Path wave;
    for (int i = 0; i <= n; ++i) {
        const double phase = 4.0 * juce::MathConstants<double>::pi * i / n;
        const double out = fx::driveOut(type, driveDb, input * std::sin(phase));
        if (i == 0) {
            wave.startNewSubPath(x(i), y(out));
        } else {
            wave.lineTo(x(i), y(out));
        }
    }
    if (on) {
        juce::Path fill = wave;
        fill.lineTo(plot.getRight(), mid);
        fill.lineTo(plot.getX(), mid);
        fill.closeSubPath();
        g.setColour(token("lampada").withAlpha(0.2f));
        g.fillPath(fill);
    }
    g.setColour(token(on ? "lampada" : "texto-desabilitado"));
    g.strokePath(wave, juce::PathStrokeType{2.0f});
    if (!card) {
        label(g, juce::String(type == 0 ? "Overdrive" : "Distortion"),
              {plot.getX() + 8.0f, plot.getY() + 4.0f, 160.0f, 18.0f}, "texto-apoio", juce::Justification::centredLeft, 700);
    }
}

namespace {
// Entrada no tempo (fundo) e depois do gate (linha), de 0 a -80 dB, com o limiar. Comum ao Gate e ao amp.
void gatePlot(juce::Graphics& g, juce::Rectangle<float> plot, const History& history, double thresholdDb, bool line,
              bool dragging)
{
    const auto y = [&](double db) { return plot.getY() + static_cast<float>(-std::clamp(db, -80.0, 0.0) / 80.0) * plot.getHeight(); };
    const auto x = [&](std::size_t i) {
        return plot.getX() + plot.getWidth() * static_cast<float>(i) / static_cast<float>(History::size - 1);
    };
    g.setColour(token("grade-forte"));
    for (const int db : {-20, -40, -60}) {
        g.fillRect(plot.getX(), y(db), plot.getWidth(), 1.0f);
    }
    juce::Path in, out;
    in.startNewSubPath(x(0), plot.getBottom());
    for (std::size_t i = 0; i < History::size; ++i) {
        in.lineTo(x(i), y(history.in[i]));
        const juce::Point<float> p{x(i), std::min(y(history.out[i]), plot.getBottom() - 1.0f)};
        i == 0 ? out.startNewSubPath(p) : out.lineTo(p);
    }
    in.lineTo(x(History::size - 1), plot.getBottom());
    g.setColour(token("controle"));
    g.fillPath(in);
    if (line) {
        g.setColour(token("lampada"));
        g.strokePath(out, juce::PathStrokeType{2.0f});
    }
    const float limit = y(thresholdDb);
    if (dragging) {
        g.setColour(token("selecao"));
        g.fillRect(plot.getX(), limit - 1.0f, plot.getWidth(), 2.0f);
    } else if (thresholdDb > NoiseGate::kOffDb) {
        dashed(g, {plot.getX(), limit, plot.getRight(), limit});
    }
}
}  // namespace

void gateLevel(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double thresholdDb, bool open, bool on,
               bool dragging)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    gatePlot(g, area.withTrimmedTop(32.0f).withTrimmedBottom(24.0f), history, thresholdDb, on, dragging);
    const auto top = area.withHeight(28.0f).reduced(9.0f, 0.0f);
    label(g, utf8("N\xc3\xadvel"), top, "texto-apoio", juce::Justification::centredLeft);
    label(g, !on ? "Desligado" : open ? "Aberto" : "Fechado", top, on && open ? "visor-texto" : "texto-apoio",
          juce::Justification::centredRight, 700);
    label(g, utf8("Fundo: entrada. Linha: sa\xc3\xad" "da"), area.withTrimmedTop(area.getHeight() - 22.0f).reduced(9.0f, 0.0f),
          "texto-apoio", juce::Justification::centredLeft);
}

void ampGate(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double inputDb, double gateDb, bool open,
             bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const bool gated = gateDb > NoiseGate::kOffDb;
    gatePlot(g, area.withTrimmedTop(32.0f).withTrimmedBottom(25.0f), history, gateDb, on && gated, false);
    label(g, "Entrada", area.withHeight(32.0f).reduced(10.0f, 0.0f), "texto-apoio", juce::Justification::centredLeft);
    const auto foot = area.withTrimmedTop(area.getHeight() - 24.0f).reduced(10.0f, 0.0f);
    const juce::String value = inputDb <= -100.0 ? draw::kMinus + draw::kInfinity : utf8(fx::decimal(inputDb, 1));
    label(g, value + " dB" + (inputDb > -0.05 ? " alto" : ""), foot, "visor-texto", juce::Justification::centredLeft);
    label(g, !gated ? "Noise gate desligado" : open ? "Noise gate aberto" : "Noise gate fechado",
          foot.withTrimmedLeft(118.0f), "texto-apoio", juce::Justification::centredLeft);
}

void ampResponse(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& model, double bass, double mid,
                 double treble, bool on)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    label(g, "Resposta", {area.getX() + 9.0f, area.getY() + 7.0f, 120.0f, 18.0f}, "texto-apoio",
          juce::Justification::centredLeft);
    const bool large = area.getHeight() > 140.0f;  // a janela tem os nomes das frequências embaixo
    const auto plot = area.withTrimmedTop(32.0f).withTrimmedBottom(large ? 24.0f : 0.0f);
    const auto x = [&](double hz) {
        return plot.getX() + static_cast<float>(std::log(hz / 20.0) / std::log(1000.0)) * plot.getWidth();
    };
    const auto y = [&](double db) {
        return plot.getCentreY() - static_cast<float>(std::clamp(db, -18.0, 18.0) / 18.0) * plot.getHeight() * 0.5f;
    };
    g.setColour(token("grade-forte"));
    for (const double hz : {100.0, 1000.0, 10000.0}) {
        g.fillRect(x(hz), plot.getY(), 1.0f, plot.getHeight());
    }
    g.fillRect(plot.getX(), y(6.0), plot.getWidth(), 1.0f);
    g.fillRect(plot.getX(), y(-6.0), plot.getWidth(), 1.0f);
    if (large) {
        const auto foot = area.withTrimmedTop(area.getHeight() - 22.0f);
        const std::pair<double, const char*> names[] = {{100.0, "100 Hz"}, {1000.0, "1 kHz"}, {10000.0, "10 kHz"}};
        for (const auto& [hz, name] : names) {
            label(g, name, {x(hz) - 40.0f, foot.getY(), 80.0f, foot.getHeight()}, "texto-apoio", juce::Justification::centred);
        }
    }
    const auto tone = ampTone(bass, mid, treble);
    const std::vector<BandSettings> bands{tone.begin(), tone.end()};
    juce::Path line, base;
    const int points = static_cast<int>(model.size());
    for (int i = 0; i < points; ++i) {
        const double at = static_cast<double>(i) / static_cast<double>(points - 1);
        const double hz = 20.0 * std::pow(1000.0, at);
        const double db = model[static_cast<std::size_t>(i)];
        const float px = plot.getX() + static_cast<float>(at) * plot.getWidth();
        const juce::Point<float> raw{px, y(db)}, toned{px, y(db + responseDb(bands, 48000.0, hz))};
        if (i == 0) {
            base.startNewSubPath(raw);
            line.startNewSubPath(toned);
        } else {
            base.lineTo(raw);
            line.lineTo(toned);
        }
    }
    if (points < 2) {
        return;
    }
    base.lineTo(plot.getRight(), plot.getBottom());
    base.lineTo(plot.getX(), plot.getBottom());
    base.closeSubPath();
    g.setColour(token("controle"));
    g.fillPath(base);
    g.setColour(token(on ? "lampada" : "texto-desabilitado"));
    g.strokePath(line, juce::PathStrokeType{2.0f});
}

void ampInput(juce::Graphics& g, juce::Rectangle<float> area, double inputDb, double gateDb)
{
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto top = area.withHeight(20.0f).reduced(9.0f, 0.0f);
    label(g, "Entrada", top, "texto-apoio", juce::Justification::centredLeft);
    const juce::String value = inputDb <= -100.0 ? draw::kMinus + draw::kInfinity : utf8(fx::decimal(inputDb, 1));
    label(g, value + " dB" + (inputDb > 0.0 ? " alto" : ""), top, "visor-texto", juce::Justification::centredRight, 700);
    const juce::Rectangle<float> bar{area.getX() + 9.0f, area.getY() + 21.0f, area.getWidth() - 18.0f, 8.0f};
    g.setColour(token("controle-ativo"));
    g.drawRect(bar, 1.0f);
    const auto at = [&bar](double db) { return static_cast<float>(std::clamp((db + 72.0) / 72.0, 0.0, 1.0)) * (bar.getWidth() - 2.0f); };
    g.setColour(token(inputDb > 0.0 ? "medidor-pico" : "medidor"));
    g.fillRect(bar.getX() + 1.0f, bar.getY() + 1.0f, at(inputDb), bar.getHeight() - 2.0f);
    if (gateDb > NoiseGate::kOffDb) {
        g.setColour(token("texto"));
        g.fillRect(bar.getX() + 1.0f + at(gateDb), bar.getY() - 2.0f, 2.0f, bar.getHeight() + 4.0f);
    }
}
}  // namespace daw::ui::fxgraph
