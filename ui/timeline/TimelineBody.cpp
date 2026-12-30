#include "ui/timeline/TrackIconArt.h"
#include "ui/timeline/TimelineBody.h"

#include "core/Beats.h"
#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineZoom.h"
#include "ui/widgets/LevelMeter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace daw::ui {
using namespace draw;

namespace {
const char* kChevronDown = "<path d=\"M3 5.5 8 10.5 13 5.5\"/>";
const char* kChevronRight = "<path d=\"M5.5 3 10.5 8 5.5 13\"/>";
const char* kFolder = "<path d=\"M1.5 2h5l1.5 2h6.5v7h-13z\"/>";
const char* kAudioIcon = "<path d=\"M1.5 6v0M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v0\"/>";
const char* kSmallChevron = "<path d=\"M2 3.5 5 6.5 8 3.5\"/>";
constexpr float kAutoPad = 6.0f;  // respiro da linha de automação dentro da faixa

std::string iconArt(const std::optional<std::string>& icon)
{
    return icon ? std::string{daw::ui::trackIconBody(*icon)} : std::string{};
}

const char* kMidiIcon = "<path d=\"M2 2h5M8 6h6M3 10h6\"/>";
const char* kDots = "<circle cx=\"2\" cy=\"2\" r=\"1.6\"/><circle cx=\"7\" cy=\"2\" r=\"1.6\"/><circle cx=\"12\" cy=\"2\" r=\"1.6\"/>";
constexpr float kFaderX = 131.0f;
constexpr float kFaderW = 65.0f;
}  // namespace

TimelineBody::TimelineBody(TimelineView& view) : view_(view) {}

float TimelineBody::barX(double bars) const
{
    return view_.xOfBars(bars);
}

void TimelineBody::paint(juce::Graphics& g)
{
    hits_.clear();
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    // tudo que é tempo (laço, grade, clipes, cursor) fica à esquerda da coluna de cabeçalhos
    const auto area = juce::Rectangle<int>{0, 0, juce::roundToInt(view_.headerX()), juce::roundToInt(height)};
    g.fillAll(token("fundo"));

    g.saveState();
    g.reduceClipRegion(area);
    if (view_.loopOn()) {
        g.setColour(token("loop-fundo"));
        g.fillRect(barX(view_.loopFromBars()), 0.0f, barX(view_.loopToBars()) - barX(view_.loopFromBars()), height);
    }
    // grade: passo que deixa pelo menos 6 px entre linhas; linha forte a cada 4 compassos
    const int step = TimelineZoom::ruleStep(view_.areaWidth() / static_cast<float>(view_.visibleBars()), 6.0);
    const double last = view_.scrollBars() + view_.visibleBars();
    for (const bool strong : {false, true}) {
        g.setColour(strong ? token("grade-forte") : token("grade"));
        for (auto k = TimelineZoom::firstIndex(view_.scrollBars(), step); static_cast<double>(k * step) <= last; ++k) {
            const long long bar = k * step;
            if (bar > 0 && (bar % 4 == 0) == strong) {
                g.fillRect(barX(static_cast<double>(bar)), 0.0f, 1.0f, height);
            }
        }
    }
    g.restoreState();

    const auto& rows = view_.rows();
    bool anyRow = false;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const auto& row = rows[index];
        const float top = view_.rowTop(index);
        anyRow = anyRow || !row.removing;
        if (row.shown < 1.0f) {
            continue;
        }
        const float alpha = row.removing ? std::clamp(row.shown / row.full, 0.0f, 1.0f)
                            : rowDrag_ && row.id == dragRow_ ? 0.4f
                                                            : 1.0f;
        const auto hits = hits_.size();
        if (alpha < 1.0f) {
            g.beginTransparencyLayer(alpha);
        }
        paintRow(g, row, top, row.shown, width);
        if (alpha < 1.0f) {
            g.endTransparencyLayer();
        }
        if (row.removing) {
            hits_.resize(hits);  // linha saindo não recebe clique
        }
    }
    // borda de baixo do cabeçalho: arrastar muda a altura (por último, para ganhar o clique)
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const auto& row = rows[index];
        if (!row.removing && row.shown >= 1.0f) {
            hits_.push_back({{view_.headerX(), view_.rowTop(index) + row.shown - 3.0f, view_.headerWidth(), 7.0f}, Act::resize, row.id, 0});
        }
    }

    if (!anyRow) {
        paintEmpty(g, width);
    } else if (height - view_.bodyHeight() >= 40.0f) {
        // espaço livre abaixo das faixas: convite para soltar áudio (só áudio funciona hoje)
        drawText(g, juce::String::fromUTF8("Solte \xc3\xa1udio ou plugins aqui para criar uma faixa"),
                 {0.0f, view_.bodyHeight(), view_.headerX(), height - view_.bodyHeight()}, fonts::text(12.0f, 500),
                 token("texto-apoio"), juce::Justification::centred);
    }

    g.saveState();
    g.reduceClipRegion(area);
    g.setColour(token("cursor"));
    g.fillRect(barX(view_.cursorBars()) - 1.0f, 0.0f, 2.0f, height);
    g.restoreState();

    if (rowDrag_) {
        paintRowDrag(g, width);
    }
}

void TimelineBody::paintEmpty(juce::Graphics& g, float width)
{
    // cartão "Projeto vazio" centrado na área das faixas (mockup EstadoVazio)
    const auto font = fonts::text(13.0f, 600);
    struct Button {
        const char* label;
        bool primary;
        juce::Rectangle<float>* slot;
        Act act;
    };
    const std::array<Button, 3> buttons{{{"Faixa de \xc3\xa1udio", true, &emptyFaixa_, Act::emptyFaixa},
                                         {"Faixa MIDI", false, &emptyMidi_, Act::emptyMidi},
                                         {"Importar \xc3\xa1udio", false, &emptyImport_, Act::emptyImport}}};
    const auto widthOf = [&font](const Button& button) {
        return std::ceil(font.getStringWidthFloat(juce::String::fromUTF8(button.label))) + 32.0f;
    };
    float total = 16.0f;  // duas folgas de 8
    for (const auto& button : buttons) {
        total += widthOf(button);
    }
    const float cardW = total + 64.0f;
    const float cardH = 157.0f;
    const float cardX = (view_.headerX() - cardW) / 2.0f;
    const float cardY = (static_cast<float>(getHeight()) - cardH) / 2.0f;
    g.setColour(token("fundo"));
    g.fillRoundedRectangle(juce::Rectangle<float>{cardX, cardY, cardW, cardH}, 6.0f);
    drawText(g, "Projeto vazio", {cardX, cardY + 24.0f, cardW, 26.0f}, fonts::title(24.0f), token("texto"),
             juce::Justification::centred);
    drawText(g, juce::String::fromUTF8("Crie uma faixa ou importe um \xc3\xa1udio para come\xc3\xa7" "ar."),
             {cardX, cardY + 60.0f, cardW, 17.0f}, fonts::text(14.0f, 400), token("texto-apoio"), juce::Justification::centred);

    float x = cardX + 32.0f;
    for (const auto& button : buttons) {
        const juce::Rectangle<float> area{x, cardY + 97.0f, widthOf(button), 36.0f};
        *button.slot = area;
        drawKey(g, area, button.primary ? token("destaque") : token("controle"), false, 4.0f);
        drawText(g, juce::String::fromUTF8(button.label), area, font, button.primary ? token("destaque-texto") : token("texto"),
                 juce::Justification::centred);
        hits_.push_back({area, button.act, 0, 0});
        x += area.getWidth() + 8.0f;
    }
}

// Linha de automação (design FolhaFaixa, "Com parâmetro escolhido"): clipes escurecidos, linha reta entre os
// pontos e o rótulo do alvo no canto. Valor 0 em baixo, 1 em cima. A área inteira aceita clique (cria ponto).
void TimelineBody::paintAutomation(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width)
{
    const float span = height - 2.0f * kAutoPad;
    const auto yOf = [top, span](double value) { return top + kAutoPad + span * static_cast<float>(1.0 - std::clamp(value, 0.0, 1.0)); };
    const float left = barX(0.0);
    for (const auto& clip : row.clips) {
        const float x0 = barX(clip.startBars);
        const float x1 = barX(clip.startBars + clip.lengthBars);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRect(x0, top, x1 - x0, height - 1.0f);
    }
    hits_.push_back({{left, top, width - left, height}, Act::autoLane, row.id, 0, -1});

    const auto& points = row.autoPoints;
    if (!points.empty()) {
        juce::Path line;
        line.startNewSubPath(left, yOf(points.front().value));
        for (const auto& point : points) {
            line.lineTo(barX(point.at.value / kBeatsPerBar), yOf(point.value));
        }
        line.lineTo(width, yOf(points.back().value));
        g.setColour(token("texto"));
        g.strokePath(line, juce::PathStrokeType{1.6f});
    }
    const int selected = view_.selectedAutoPoint(row.id);
    for (int index = 0; index < static_cast<int>(points.size()); ++index) {
        const auto& point = points[static_cast<std::size_t>(index)];
        const float x = barX(point.at.value / kBeatsPerBar);
        const float y = yOf(point.value);
        if (index == selected) {
            g.setColour(token("selecao"));
            g.fillEllipse(x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        }
        g.setColour(token("texto"));
        g.fillEllipse(x - 3.5f, y - 3.5f, 7.0f, 7.0f);
        hits_.push_back({{x - 6.0f, y - 6.0f, 12.0f, 12.0f}, Act::autoPoint, row.id, 0, index});
    }
    drawText(g, row.autoName, {left + 6.0f, top + 3.0f, 160.0f, 16.0f}, fonts::text(11.0f, 600), token("texto"), juce::Justification::centredLeft);
}

void TimelineBody::paintRow(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width)
{
    const bool group = row.type == TimelineView::RowType::group;
    // altura pelo conteúdo (design FolhaTamanhos): até 55 px, uma linha; 56 a 75, duas; 76 ou mais, três
    const bool compact = row.mode == 0 || (!group && row.mode == 1 && height < 56.0f);  // recolhida: tudo numa linha
    const bool expanded = row.mode == 2;  // expandida: entrada e automação em linhas próprias
    const bool modern = !group && row.mode == 1 && !compact;  // faixa normal: cabeçalho do design Faixas
    const float shift = row.child ? kSpine : 0.0f;
    const auto text = token("texto");
    const auto apoio = token("texto-apoio");
    const auto borda = token("borda");
    const bool muted = row.muted;
    const float hw = view_.headerWidth();

    juce::Colour trackFio = row.tint.fio;
    if (row.group) {
        for (const auto& other : view_.rows()) {
            if (other.id == *row.group) {
                trackFio = other.tint.fio;
            }
        }
    }

    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>{0, static_cast<int>(top), static_cast<int>(width), static_cast<int>(std::ceil(height))});

    // cabeçalho na coluna da direita: o desenho fica em coordenadas locais e os acertos são deslocados no fim
    const float hx = view_.headerX();
    const auto hitsBefore = hits_.size();
    g.saveState();
    g.addTransform(juce::AffineTransform::translation(hx, 0.0f));

    // fundo do cabeçalho; o cabeçalho inteiro seleciona a faixa (os botões ficam por cima)
    const auto headBg = row.selected ? token("controle") : row.armed && !group ? token("gravacao-fundo")
                        : group              ? token("superficie-2")
                                             : token("superficie");
    g.setColour(headBg);
    g.fillRect(0.0f, top, view_.headerWidth(), height);
    hits_.push_back({{0.0f, top, view_.headerWidth(), height}, Act::name, row.id, 0});

    // recuo do grupo: trilho vertical e ramo horizontal
    if (row.child) {
        g.setColour(trackFio);
        const float trilhoBottom = row.lastChild ? top + height * 0.5f : top + height + 2.0f;
        g.fillRect(10.0f, top - 1.0f, 3.0f, trilhoBottom - top + 1.0f);
        g.fillRect(10.0f, top + height * 0.5f - 1.5f, kSpine - 10.0f, 3.0f);
    }

    if (modern) {
        paintTrackHeader(g, row, top, height, shift);
    } else {
    // coluna da cor: número (ou seta do grupo) e ícone, centrados
    const juce::Colour colourBg = muted ? token("faixa-muda") : row.tint.bg;
    const juce::Colour ink = muted ? token("texto-inverso") : row.tint.ink;
    const juce::Colour fio = muted ? token("faixa-muda") : row.tint.fio;
    g.setColour(colourBg);
    g.fillRect(shift, top, kColourW, height - 1.0f);
    g.setColour(fio);
    g.drawRect(juce::Rectangle<float>{shift, top, kColourW, height - 1.0f}, 1.0f);
    hits_.push_back({{shift, top, kColourW, height}, Act::colour, row.id, 0});

    const float upper = group ? 26.0f : 19.2f;
    const float stack = compact ? upper : upper + 6.0f + 12.0f;
    const float stackY = top + std::floor((height - 1.0f - stack) * 0.5f);
    if (group) {
        drawSvg(g, {shift + 10.0f, stackY + 6.0f, 14.0f, 14.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.5f),
                row.shut ? kChevronRight : kChevronDown, ink);
        hits_.push_back({{shift + 2.0f, stackY, 30.0f, 26.0f}, Act::groupChevron, row.id, 0});
    } else {
        drawText(g, juce::String(row.number), {shift, stackY, kColourW, upper}, fonts::text(16.0f, 700), ink,
                 juce::Justification::centred);
    }
    if (!compact) {
        if (row.icon) {
            const juce::Rectangle<float> glyph{shift + (kColourW - 14.0f) * 0.5f, stackY + upper + 5.0f, 14.0f, 14.0f};
            drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(1.6f), iconArt(row.icon), ink);
            hits_.push_back({glyph, Act::icon, row.id, 0});
        } else {
            drawSvg(g, {shift + 9.0f, stackY + upper + 6.0f, 16.0f, 12.0f}, 16.0f, 12.0f, kStroke + strokeWidth(1.6f),
                    group ? kFolder : row.kind == TrackKind::midi ? kMidiIcon : kAudioIcon, ink);
        }
    }

    const float y1 = top + 4.0f;
    const float right = compact ? hw - 24.0f : hw - 57.0f;  // fim do conteúdo, antes da coluna do medidor

    // seta de recolher e nome
    drawSvg(g, {shift + 42.0f, top + 9.0f, 12.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.4f),
            compact ? kChevronRight : kChevronDown, apoio);
    hits_.push_back({{shift + 38.0f, y1, 20.0f, 22.0f}, Act::trackChevron, row.id, 0});

    const auto field = [&](juce::Rectangle<float> area, const juce::String& label, juce::Colour labelColour) {
        g.setColour(token("campo"));
        g.fillRoundedRectangle(area, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(area.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, label, area.withTrimmedLeft(7.0f).withTrimmedRight(21.0f), fonts::text(12.0f, 500), labelColour,
                 juce::Justification::centredLeft);
        drawSvg(g, {area.getRight() - 16.0f, area.getCentreY() - 5.0f, 10.0f, 10.0f}, 10.0f, 10.0f,
                kStroke + strokeWidth(1.6f), kSmallChevron, apoio);
    };
    const auto toggle = [&](juce::Rectangle<float> area, const char* letter, bool on, const char* fill, const char* inkToken,
                            Act act) {
        drawKey(g, area, token(on ? fill : "controle"), on);
        drawText(g, letter, area, fonts::text(12.0f, 700), on ? token(inkToken) : text, juce::Justification::centred);
        hits_.push_back({area, act, row.id, 0});
    };
    const auto armButton = [&](juce::Rectangle<float> area) {
        drawKey(g, area, token(row.armed ? "gravacao" : "controle"), row.armed);
        drawSvg(g, {area.getCentreX() - 5.0f, area.getCentreY() - 5.0f, 10.0f, 10.0f}, 10.0f, 10.0f, "fill=\"currentColor\"",
                "<circle cx=\"5\" cy=\"5\" r=\"4.5\"/>", row.armed ? token("gravacao-texto") : apoio);
        hits_.push_back({area, Act::arm, row.id, 0});
    };
    const auto dbBox = [&](juce::Rectangle<float> area) {
        g.setColour(token("visor"));
        g.fillRoundedRectangle(area, 2.0f);
        drawText(g, dbLabel(row.gainDb, true), area, fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);
    };
    const bool clipping = heightOfDb(row.level.peakDb) > 70.8;
    const auto peakBox = [&](juce::Rectangle<float> area) {
        g.setColour(clipping ? token("gravacao") : token("visor"));
        g.fillRoundedRectangle(area, 1.0f);
        g.setColour(clipping ? token("gravacao-texto") : borda);
        g.drawRoundedRectangle(area.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, dbLabel(row.level.peakDb), area, fonts::number(15.0f, 500),
                 clipping ? token("gravacao-texto") : token("visor-texto"), juce::Justification::centred);
        hits_.push_back({area, Act::peak, row.id, 0});
    };
    // uma coluna do medidor (widget compartilhado com o mixer)
    const auto meter = [&](float x, float w, float lamp, float lampTop, float barTop, float barBottom) {
        drawMeter(g, {x, lampTop, w, lamp}, {x, barTop, w, barBottom - barTop}, row.level.levelDb, row.level.peakDb,
                  clipping, text);
    };

    const float nameX = shift + 62.0f;
    const auto nameFont = fonts::text(14.0f, 600);

    if (compact) {
        // recolhida: M, S, R, dB, pico e um medidor fino na mesma linha
        const float dbX = right - 97.0f;
        float x = dbX - (group ? 26.0f : 52.0f);
        drawText(g, row.name, {nameX, y1, x - 30.0f - nameX, 22.0f}, nameFont, text, juce::Justification::centredLeft);
        toggle({x - 26.0f, y1 + 1.0f, 22.0f, 20.0f}, "M", muted, "mute", "mute-texto", Act::mute);
        toggle({x, y1 + 1.0f, 22.0f, 20.0f}, "S", row.solo, "ligado", "ligado-texto", Act::solo);
        if (!group) {
            armButton({x + 26.0f, y1 + 1.0f, 22.0f, 20.0f});
        }
        dbBox({dbX, y1, 45.0f, 22.0f});
        peakBox({right - 48.0f, y1 + 1.0f, 48.0f, 20.0f});
        for (const float columnX : {hw - 18.0f, hw - 11.0f}) {
            meter(columnX, 5.0f, 3.0f, top + 3.0f, top + 8.0f, top + height - 4.0f);
        }
    } else {
        // linha 1: nome, entrada (só na altura normal) e menu
        // o nome cede espaço à entrada (right-107) ou ao menu (right-24)
        const float nameCap = group || expanded ? right - 28.0f - nameX : right - 111.0f - nameX;
        const float nameW = std::min(group || expanded ? std::min(140.0f, nameFont.getStringWidthFloat(row.name) + 1.0f) : 110.0f, nameCap);
        drawText(g, row.name, {nameX, y1, nameW, 22.0f}, nameFont, text, juce::Justification::centredLeft);
        if (group) {
            drawText(g, juce::String(row.childCount) + " faixas", {nameX + nameW + 6.0f, y1, 80.0f, 22.0f},
                     fonts::text(11.0f, 500), apoio, juce::Justification::centredLeft);
        } else if (!expanded) {
            const juce::Rectangle<float> entry{right - 107.0f, y1, 80.0f, 22.0f};
            field(entry, row.hasInput ? row.input : juce::String::fromUTF8("Padrão"), row.hasInput ? text : apoio);
            hits_.push_back({entry, Act::input, row.id, 0});
        }
        const juce::Rectangle<float> menuButton{right - 24.0f, y1, 24.0f, 22.0f};
        g.setColour(token("controle"));
        g.fillRoundedRectangle(menuButton, 2.0f);
        drawSvg(g, {menuButton.getX() + 5.0f, top + 13.0f, 14.0f, 4.0f}, 14.0f, 4.0f, "fill=\"currentColor\"", kDots, text);
        hits_.push_back({menuButton, Act::menu, row.id, 0});

        // linha 2: M, S, R, fader, dB e pan
        const float y2 = top + 30.0f;
        toggle({38.0f + shift, y2, 24.0f, 22.0f}, "M", muted, "mute", "mute-texto", Act::mute);
        toggle({66.0f + shift, y2, 24.0f, 22.0f}, "S", row.solo, "ligado", "ligado-texto", Act::solo);
        if (!group) {
            armButton({94.0f + shift, y2, 24.0f, 22.0f});
        }

        // fader: trilha, marca de 0 dB (70,8%) e polegar com a linha de gravação
        const float faderX = faderLeft(row);
        const float faderW = faderWidth(row);
        g.setColour(token("campo"));
        g.fillRect(faderX, y2 + 9.0f, faderW, 4.0f);
        g.setColour(token("texto-desabilitado"));
        g.fillRect(faderX + 0.708f * faderW, y2 + 4.0f, 1.0f, 14.0f);
        const auto position = static_cast<float>(std::clamp(heightOfDb(row.gainDb) / 100.0, 0.0, 1.0));
        const float thumbX = faderX + position * faderW;
        g.setColour(token("fader"));
        g.fillRoundedRectangle(juce::Rectangle<float>{thumbX - 6.0f, y2 + 2.0f, 12.0f, 18.0f}, 1.0f);
        g.setColour(token("gravacao"));
        g.fillRect(thumbX - 1.0f, y2 + 2.0f, 2.0f, 18.0f);
        hits_.push_back({{faderX - 6.0f, y2, faderW + 12.0f, 22.0f}, Act::fader, row.id, 0});

        dbBox({right - 77.0f, y2, 45.0f, 22.0f});

        // pan: arco do centro até o valor, bolinha e ponteiro (geometria do design, em 34 unidades)
        const double p = row.pan * 100.0;
        const float scale = 26.0f / 34.0f;
        const double angle = (p * 1.35 - 90.0) * juce::MathConstants<double>::pi / 180.0;
        const auto panColour = muted ? token("faixa-muda") : row.tint.fio;
        g.saveState();
        g.addTransform(juce::AffineTransform::scale(scale).translated(right - 26.0f, y2 - 2.0f));
        if (std::abs(p) >= 0.5) {
            // ângulos do JUCE: 0 é o topo, positivo no sentido horário
            const auto to = static_cast<float>(angle) + juce::MathConstants<float>::halfPi;
            juce::Path arc;
            arc.addCentredArc(17.0f, 17.0f, 14.0f, 14.0f, 0.0f, std::min(0.0f, to), std::max(0.0f, to), true);
            g.setColour(panColour);
            g.strokePath(arc, juce::PathStrokeType{3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
        } else {
            g.setColour(panColour);
            g.fillEllipse(15.5f, 1.5f, 3.0f, 3.0f);
        }
        g.setColour(token("controle-ativo"));
        g.fillEllipse(6.5f, 6.5f, 21.0f, 21.0f);
        g.setColour(token("campo"));
        g.drawEllipse(6.5f, 6.5f, 21.0f, 21.0f, 2.0f);
        juce::Path hand;
        hand.startNewSubPath(17.0f, 17.0f);
        hand.lineTo(static_cast<float>(17.0 + 9.0 * std::cos(angle)), static_cast<float>(17.0 + 9.0 * std::sin(angle)));
        g.setColour(text);
        g.strokePath(hand, juce::PathStrokeType{3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
        g.restoreState();
        hits_.push_back({{right - 26.0f, y2 - 2.0f, 26.0f, 26.0f}, Act::pan, row.id, 0});

        // automação sem backend: só a aparência dos campos, sem ação
        const float x0 = 38.0f + shift;
        if (expanded) {
            if (!group) {
                const float canal = row.kind == TrackKind::midi ? 70.0f : 0.0f;
                drawText(g, "Entrada", {x0, top + 56.0f, 62.0f, 22.0f}, fonts::text(11.0f, 400), apoio,
                         juce::Justification::centredLeft);
                const juce::Rectangle<float> entry{x0 + 66.0f, top + 56.0f, right - x0 - 66.0f - canal, 22.0f};
                field(entry, row.hasInput ? row.input : juce::String::fromUTF8("Padrão"), row.hasInput ? text : apoio);
                hits_.push_back({entry, Act::input, row.id, 0});
                if (canal > 0.0f) {
                    field({right - 66.0f, top + 56.0f, 66.0f, 22.0f}, "Todos", text);  // sem porta de canal MIDI
                }
            }
            const auto caption = [&](float y, const char* label) {
                drawText(g, juce::String::fromUTF8(label), {x0, y, 62.0f, 22.0f}, fonts::text(11.0f, 400), apoio,
                         juce::Justification::centredLeft);
            };
            caption(top + 82.0f, "Automa\xc3\xa7\xc3\xa3o");
            field({x0 + 66.0f, top + 82.0f, right - x0 - 66.0f, 22.0f}, "Mixer", text);
            caption(top + 108.0f, "Par\xc3\xa2metro");
            const juce::Rectangle<float> parameter{x0 + 66.0f, top + 108.0f, right - x0 - 66.0f, 22.0f};
            field(parameter, row.autoTarget ? row.autoName : juce::String::fromUTF8("Sem automa\xc3\xa7\xc3\xa3o"), row.autoTarget ? text : apoio);
            hits_.push_back({parameter, Act::autoTarget, row.id, 0, -1});
        } else if (height >= 78.0f) {
            const float half = (right - x0 - 4.0f) * 0.5f;
            field({x0, top + 56.0f, half, 22.0f}, "Mixer", text);
            field({x0 + half + 4.0f, top + 56.0f, half, 22.0f}, juce::String::fromUTF8("Sem automa\xc3\xa7\xc3\xa3o"), apoio);
        }

        // medidor: pico (zera ao clicar; duplo clique zera todos), duas colunas e nível
        const float levelTop = top + height - 1.0f - 4.0f - 15.0f;
        peakBox({hw - 50.0f, y1, 45.0f, 20.0f});
        for (const float columnX : {hw - 37.5f, hw - 27.5f}) {
            meter(columnX, 8.0f, 4.0f, top + 27.0f, top + 33.0f, levelTop - 3.0f);
        }
        drawText(g, dbLabel(row.level.levelDb), {hw - 50.0f, levelTop, 45.0f, 15.0f}, fonts::number(15.0f, 500), apoio,
                 juce::Justification::centred);
    }

    }

    if (row.selected) {
        g.setColour(token("selecao"));
        g.drawRect(juce::Rectangle<float>{0.0f, top, view_.headerWidth() - 1.0f, height - 1.0f}, 2.0f);
    }
    g.setColour(borda);
    g.fillRect(view_.headerWidth() - 1.0f, top, 1.0f, height);

    for (auto index = hitsBefore; index < hits_.size(); ++index) {
        hits_[index].area.translate(hx, 0.0f);
    }
    g.restoreState();

    // clipes da faixa, ou o resumo do grupo: recortados na área de clipes (o cabeçalho fica limpo)
    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>{0, 0, juce::roundToInt(view_.headerX()), getHeight()});
    if (group) {
        if (!row.shut) {
            g.setColour(row.tint.fio);
            g.fillRect(barX(0.0), top + height * 0.44f, barX(30.0) - barX(0.0), height * 0.12f);
        } else {
            for (const auto& clip : row.summary) {
                const float x0 = barX(clip.startBars);
                const float x1 = barX(clip.startBars + clip.lengthBars);
                g.setColour(clip.tint.bg);
                g.fillRect(x0, top + height * (0.10f + static_cast<float>(clip.lane) * 0.275f), x1 - x0, height * 0.24f);
            }
        }
    }
    for (const auto& clip : row.clips) {
        paintClip(g, clip, row.id, top, height, clip.id == dragClip_ ? static_cast<float>(dragOffsetBars_) : 0.0f, compact);
    }
    if (row.autoTarget && row.type == TimelineView::RowType::track && height >= 40.0f) {
        paintAutomation(g, row, top, height, width);
    }
    g.restoreState();

    g.restoreState();
    // contorno da faixa (cabeçalho e pista), pedido do dono
    g.setColour(borda);
    g.drawRect(juce::Rectangle<float>{0.0f, top, width, height}, 1.0f);
}

// Cabeçalho da faixa normal, mockup Faixas (medidas do design, cab 250 / 355 / 480). Largura em uso: estreito abaixo de
// 300 (sem entrada nem pan, monitor cíclico), padrão, largo a partir de 420 (bloco de 150).
void TimelineBody::paintTrackHeader(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float shift)
{
    static const std::string kAutoIconPath = "<path d=\"M1.5 12.5 5.5 6l4 4 5-7\"/>";
    const float hw = view_.headerWidth();
    const bool narrow = hw < 300.0f;
    const bool wide = hw >= 420.0f;
    const bool muted = row.muted;
    const auto text = token("texto");
    const auto apoio = token("texto-apoio");
    const auto borda = token("borda");
    const float blockW = narrow ? draw::kBlockNarrow : wide ? draw::kBlockWide : draw::kBlockDefault;
    const juce::Colour colourBg = muted ? token("faixa-muda") : row.tint.bg;
    const juce::Colour ink = muted ? token("texto-inverso") : row.tint.ink;
    const juce::Colour fio = muted ? token("faixa-muda") : row.tint.fio;
    const float y1 = top + 10.0f;   // linha 1: entrada, número, S, R
    const float y2 = top + 42.0f;   // linha 2: monitor, dB, pan
    const float y3 = top + 74.0f;   // linha 3: automação
    const int lines = height < 76.0f ? 2 : 3;  // design FolhaTamanhos: 56 a 75 px, duas linhas; 76 ou mais, três

    // bloco de cor: seta e nome em cima, ícone e menu embaixo
    g.setColour(colourBg);
    g.fillRect(shift, top, blockW, height - 1.0f);
    g.setColour(fio);
    g.drawRect(juce::Rectangle<float>{shift, top, blockW, height - 1.0f}, 1.0f);
    hits_.push_back({{shift, top, blockW, height}, Act::colour, row.id, 0});

    drawSvg(g, {shift + 5.0f, top + 14.0f, 11.0f, 11.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.8f), kChevronDown, ink);
    hits_.push_back({{shift + 4.0f, top + 9.0f, 18.0f, 20.0f}, Act::trackChevron, row.id, 0});
    drawText(g, row.name, {shift + 26.0f, top + 9.0f, blockW - 31.0f, 20.0f}, fonts::text(13.0f, 700), ink,
             juce::Justification::centredLeft);
    // ícone e menu: no rodapé do bloco (com duas linhas, sobem para não sair da faixa)
    const float rowB = lines == 3 ? top + 75.0f : top + height - 26.0f;
    if (row.icon) {
        const juce::Rectangle<float> glyph{shift + 9.0f, rowB + 1.0f, 16.0f, 16.0f};
        drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(1.6f), iconArt(row.icon), ink);
        hits_.push_back({glyph, Act::icon, row.id, 0});
    } else {
        drawSvg(g, {shift + 9.0f, rowB + 2.0f, 16.0f, 12.0f}, 16.0f, 12.0f, kStroke + strokeWidth(1.6f),
                row.kind == TrackKind::midi ? kMidiIcon : kAudioIcon, ink);
    }
    const juce::Rectangle<float> menuButton{shift + blockW - 29.0f, rowB, 24.0f, 18.0f};
    drawSvg(g, {menuButton.getX() + 5.0f, rowB + 7.0f, 14.0f, 4.0f}, 14.0f, 4.0f, "fill=\"currentColor\"", kDots, text);
    hits_.push_back({menuButton, Act::menu, row.id, 0});

    // linha 1: número (mudo ao clicar), S, R; à esquerda, entrada (sumida no estreito)
    const float rightEnd = hw - 28.0f;
    const juce::Rectangle<float> arm{rightEnd - 24.0f, y1, 24.0f, 20.0f};
    const juce::Rectangle<float> solo{arm.getX() - 26.0f, y1, 24.0f, 20.0f};
    const float numX0 = shift + blockW + 7.0f;
    const float numRight = solo.getX() - 4.0f;
    const juce::Rectangle<float> number = narrow ? juce::Rectangle<float>{numX0, y1, numRight - numX0, 20.0f}
                                                 : juce::Rectangle<float>{numRight - 44.0f, y1, 44.0f, 20.0f};
    const float colX = number.getX();
    g.setColour(token(row.muted ? "controle" : "ligado"));
    g.fillRoundedRectangle(number, 2.0f);
    g.setColour(token("lampada"));
    g.fillRect(number.withTop(number.getBottom() - 2.0f));
    drawText(g, juce::String(row.number), number.withTrimmedBottom(2.0f), fonts::text(12.0f, 700),
             token(row.muted ? "texto-apoio" : "ligado-texto"), juce::Justification::centred);
    hits_.push_back({number, Act::mute, row.id, 0});

    drawKey(g, solo, token(row.solo ? "solo" : "controle"), row.solo, 2.0f);
    drawText(g, "S", solo, fonts::text(12.0f, 700), token(row.solo ? "solo-texto" : "texto"), juce::Justification::centred);
    hits_.push_back({solo, Act::solo, row.id, 0});

    drawKey(g, arm, token(row.armed ? "gravacao" : "controle"), row.armed, 2.0f);
    drawSvg(g, {arm.getCentreX() - 5.0f, arm.getCentreY() - 5.0f, 10.0f, 10.0f}, 10.0f, 10.0f, "fill=\"currentColor\"",
            "<circle cx=\"5\" cy=\"5\" r=\"4.5\"/>", row.armed ? token("gravacao-texto") : apoio);
    hits_.push_back({arm, Act::arm, row.id, 0});

    if (!narrow) {
        const juce::Rectangle<float> entry{numX0, y1, colX - 9.0f - numX0, 20.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(entry, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(entry.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, row.hasInput ? row.input : juce::String::fromUTF8("Padr\xc3\xa3o"), entry.withTrimmedLeft(6.0f).withTrimmedRight(20.0f),
                 fonts::text(12.0f, 500), row.hasInput ? text : apoio, juce::Justification::centredLeft);
        drawSvg(g, {entry.getRight() - 15.0f, entry.getCentreY() - 4.0f, 10.0f, 10.0f}, 10.0f, 10.0f,
                kStroke + strokeWidth(1.6f), kSmallChevron, apoio);
        hits_.push_back({entry, Act::input, row.id, 0});
    }

    // linha 2: monitor (segmentado; no estreito, um botão que gira Off, Auto, On)
    const float monRight = narrow ? numRight : colX - 9.0f;
    const float monY = narrow ? y3 : y2;  // estreito: monitor na linha 3, com a automação
    const juce::Rectangle<float> monitor{numX0, monY, monRight - numX0, 20.0f};
    const auto speaker = [&](juce::Rectangle<float> box, juce::Colour colour, bool on) {
        drawSvg(g, box, 16.0f, 16.0f, kStroke + strokeWidth(1.6f),
                on ? "<path d=\"M1.5 6H4l3.5-3v10L4 10H1.5z\" fill=\"currentColor\"/><path d=\"M10.3 5.6a3.4 3.4 0 0 1 0 4.8\"/>"
                   : "<path d=\"M1.5 6H4l3.5-3v10L4 10H1.5z\" fill=\"currentColor\"/><path d=\"M10.5 6l4 4M14.5 6l-4 4\"/>",
                colour);
    };
    // estreito com duas linhas: não há lugar para o monitor (sem acerto escondido)
    const bool monitorShown = !narrow || lines == 3;
    if (monitorShown) {
    g.setColour(token("campo"));
    g.fillRoundedRectangle(monitor, 2.0f);
    const bool semEntrada = row.noInput && row.kind != TrackKind::midi;  // design: sem entrada, monitor apagado e Off
    const auto state = semEntrada ? MonitorMode::off : row.monitor;
    g.saveState();
    if (semEntrada) {
        g.setOpacity(0.45f);
    }
    const char* names[3] = {"Off", "Auto", "On"};
    const Act acts[3] = {Act::monitorOff, Act::monitorAuto, Act::monitorOn};
    const MonitorMode modes[3] = {MonitorMode::off, MonitorMode::automatic, MonitorMode::on};
    if (narrow) {
        const auto index = state == MonitorMode::off ? 0 : state == MonitorMode::automatic ? 1 : 2;
        drawKey(g, monitor, token(index == 2 ? "ligado" : "controle"), index != 0, 2.0f);
        speaker({monitor.getX() + 4.0f, monitor.getCentreY() - 8.0f, 16.0f, 16.0f}, index == 0 ? apoio : text, index != 0);
        drawText(g, names[index], monitor.withTrimmedLeft(24.0f), fonts::text(11.0f, 600),
                 index == 2 ? token("ligado-texto") : text, juce::Justification::centredLeft);
        hits_.push_back({monitor, Act::monitorCycle, row.id, 0});
    } else {
        speaker({monitor.getX() + 2.0f, monitor.getCentreY() - 8.0f, 16.0f, 16.0f}, state == MonitorMode::off ? apoio : text,
                state != MonitorMode::off);
        const float segW = (monitor.getWidth() - 20.0f) / 3.0f;
        for (int i = 0; i < 3; ++i) {
            const juce::Rectangle<float> seg{monitor.getX() + 18.0f + segW * static_cast<float>(i), y2 + 2.0f, segW - 2.0f, 16.0f};
            const bool active = state == modes[i];
            juce::Colour bg;  // transparente
            juce::Colour fg = apoio;
            if (active && i == 0) { bg = token("controle-ativo"); fg = text; }
            if (active && i == 1) { bg = token("controle"); fg = text; }
            if (active && i == 2) { bg = token("ligado"); fg = token("ligado-texto"); }
            if (!bg.isTransparent()) {
                g.setColour(bg);
                g.fillRoundedRectangle(seg, 1.0f);
            }
            if (active && i == 1) {
                g.setColour(token("lampada"));
                g.drawRoundedRectangle(seg.reduced(0.5f), 1.0f, 1.0f);
            }
            if (active && i == 2) {
                g.setColour(token("lampada"));
                g.fillRect(seg.withTop(seg.getBottom() - 2.0f));
            }
            drawText(g, names[i], seg, fonts::text(11.0f, 600), fg, juce::Justification::centred);
            hits_.push_back({seg, acts[i], row.id, 0});
        }
    }

    g.restoreState();
    }

    // dB do fader (barra embaixo = nível do fader) e pan (só fora do estreito)
    const juce::Rectangle<float> db = narrow ? juce::Rectangle<float>{colX, y2, number.getWidth(), 20.0f}
                                             : juce::Rectangle<float>{colX, y2, 54.0f, 20.0f};
    g.setColour(token("visor"));
    g.fillRoundedRectangle(db, 2.0f);
    drawText(g, dbLabel(row.gainDb, false), db, fonts::number(16.0f, 500), token("visor-texto"), juce::Justification::centred);
    g.setColour(token("lampada"));
    g.fillRect(db.withTop(db.getBottom() - 2.0f).withWidth(db.getWidth() * static_cast<float>(std::clamp(heightOfDb(row.gainDb) / 100.0, 0.0, 1.0))));
    hits_.push_back({db, Act::fader, row.id, 0});
    if (!narrow) {
        const juce::Rectangle<float> pan{rightEnd - 40.0f, y2, 40.0f, 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pan, 2.0f);
        const double p = row.pan * 100.0;
        drawText(g, p < -0.5 ? juce::String{"E"} + juce::String(juce::roundToInt(-p)) : p > 0.5 ? juce::String{"D"} + juce::String(juce::roundToInt(p)) : juce::String{"C"},
                 pan, fonts::number(16.0f, 500), token("lampada"), juce::Justification::centred);
        hits_.push_back({pan, Act::pan, row.id, 0});
    }

    // linha 3: automação (sem backend ainda: só a aparência) e o valor da curva
    if (narrow) {
        if (lines == 3) {
            drawSvg(g, {solo.getX() + 5.0f, y3 + 4.0f, 14.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.7f), kAutoIconPath, apoio);
        }
        const juce::Rectangle<float> pill{solo.getX(), y2, rightEnd - solo.getX(), 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pill, 10.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(pill.reduced(0.5f), 10.0f, 1.0f);
    } else if (lines == 3) {
        const juce::Rectangle<float> autoButton{numX0, y3, colX - 9.0f - numX0, 20.0f};
        drawSvg(g, {autoButton.getX() + 4.0f, y3 + 4.0f, 14.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.7f), kAutoIconPath, apoio);
        drawText(g, row.autoTarget ? row.autoName : juce::String::fromUTF8("Automa\xc3\xa7\xc3\xa3o"), autoButton.withTrimmedLeft(22.0f), fonts::text(12.0f, 500),
                 row.autoTarget ? text : apoio, juce::Justification::centredLeft);
        hits_.push_back({autoButton, Act::autoTarget, row.id, 0, -1});
        const juce::Rectangle<float> pill{colX, y3, 49.0f, 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pill, 10.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(pill.reduced(0.5f), 10.0f, 1.0f);
    }

    // medidor: duas colunas à direita; clique no topo zera o pico
    const float levelTop = top + 4.0f;
    const float barBottom = top + height - 6.0f;
    const bool clipping = heightOfDb(row.level.peakDb) > 70.8;
    for (const float columnX : {hw - 21.0f, hw - 13.0f}) {
        drawMeter(g, {columnX, levelTop, 6.0f, 4.0f}, {columnX, levelTop + 6.0f, 6.0f, barBottom - levelTop - 6.0f}, row.level.levelDb,
                  row.level.peakDb, clipping, text);
    }
    hits_.push_back({{hw - 21.0f, levelTop, 14.0f, 4.0f}, Act::peak, row.id, 0});
}

float TimelineBody::faderLeft(const TimelineView::RowPaint& row) const
{
    return kFaderX + (row.child ? kSpine : 0.0f);
}

float TimelineBody::faderWidth(const TimelineView::RowPaint& row) const
{
    // o fader termina 10 px antes da caixa de dB (hw - 57 - 77): com cabeçalho estreito, ele encolhe
    const float end = view_.headerWidth() - 57.0f - 77.0f - 10.0f;
    return std::min(kFaderW - (row.child ? kSpine : 0.0f), end - faderLeft(row));
}

void TimelineBody::paintClip(juce::Graphics& g, const TimelineView::ClipPaint& clip, Id track, float top, float height,
                             float offsetBars, bool compact)
{
    const float x0 = barX(clip.startBars + offsetBars);
    const float x1 = barX(clip.startBars + clip.lengthBars + offsetBars) - 2.0f;
    const float boxTop = top + (compact ? 3.0f : 4.0f);
    const float boxH = compact ? height - 6.0f : height - 9.0f;
    const juce::Rectangle<float> box{x0, boxTop, x1 - x0, boxH};
    const auto clipBg = clip.muted ? token("clipe-mudo") : clip.tint.bg;
    const auto clipInk = clip.muted ? token("clipe-mudo-texto") : clip.tint.ink;
    const auto clipEdge = clip.muted ? token("clipe-mudo") : clip.tint.fio;
    g.setColour(clipBg);
    g.fillRoundedRectangle(box, 3.0f);
    g.saveState();
    g.reduceClipRegion(box.toNearestInt());
    g.setColour(clipEdge);
    g.drawRoundedRectangle(box.reduced(1.0f), 3.0f, 2.0f);
    if (compact || boxH > 40.0f) {
        drawText(g, clip.name, {x0 + 9.0f, boxTop + (compact ? (boxH - 13.2f) * 0.5f : 3.0f), box.getWidth() - 18.0f, 13.2f},
                 fonts::text(11.0f, 600), clipInk, juce::Justification::centredLeft);
    }
    if (!compact && boxH > 40.0f) {
        g.setColour(clipInk);
        g.fillRect(x0 + 2.0f, boxTop + 20.2f, box.getWidth() - 4.0f, 1.0f);
        const juce::Rectangle<float> shapeArea{x0 + 2.0f, boxTop + 22.2f, box.getWidth() - 4.0f, boxH - 24.2f};
        const auto transform = juce::AffineTransform::scale(shapeArea.getWidth() / clip.shape.width, shapeArea.getHeight() / 100.0f)
                                   .translated(shapeArea.getX(), shapeArea.getY());
        g.setColour(clipInk);
        g.fillPath(clip.shape.path, transform);
    }
    if (clip.selected) {
        g.setColour(token("selecao"));
        g.drawRect(box, 2.0f);
        g.setColour(token("selecao-interna"));
        g.drawRect(box.reduced(2.0f), 2.0f);
    }
    g.restoreState();
    // o acerto é só a parte visível (fora da área de clipes não há clique de clipe)
    const auto inArea = box.getIntersection(juce::Rectangle<float>{0.0f, 0.0f, view_.headerX(), static_cast<float>(getHeight())});
    if (!inArea.isEmpty()) {
        hits_.push_back({inArea, Act::clip, track, clip.id});
    }
}

// Grupo em que a faixa arrastada entraria (ou nullopt = fora de grupo), pela linha sob o ponteiro.
TimelineBody::Drop TimelineBody::dropAt(float y) const
{
    const auto& rows = view_.rows();
    const auto source = view_.indexOfRow(dragRow_);
    Drop drop;
    if (source < 0 || rows[static_cast<std::size_t>(source)].type == TimelineView::RowType::group) {
        return drop;
    }
    const auto from = rows[static_cast<std::size_t>(source)].group;
    std::optional<Id> over;
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const float top = view_.rowTop(index);
        const auto& row = rows[index];
        if (!row.removing && y >= top && y < top + row.shown) {
            over = row.type == TimelineView::RowType::group ? std::optional<Id>{row.id} : row.group;
            drop.lineY = top + row.shown;
        }
    }
    if (drop.lineY < 0.0f) {
        drop.lineY = view_.bodyHeight();
    }
    if (over == from) {
        return drop;
    }
    drop.valid = true;
    drop.group = over;
    return drop;
}

void TimelineBody::paintRowDrag(juce::Graphics& g, float width)
{
    const auto index = view_.indexOfRow(dragRow_);
    if (index < 0) {
        return;
    }
    const auto& row = view_.rows()[static_cast<std::size_t>(index)];
    const auto drop = dropAt(dragPos_.y);
    if (drop.valid) {
        juce::String label = "Fica fora do grupo";
        for (const auto& other : view_.rows()) {
            if (drop.group && other.id == *drop.group) {
                label = "Entra em " + other.name;
            }
        }
        g.setColour(token("selecao"));
        g.fillRect(drop.group ? kSpine : 0.0f, drop.lineY - 2.0f, width, 4.0f);
        const auto font = fonts::text(12.0f, 600);
        const float w = font.getStringWidthFloat(label) + 22.0f;
        const juce::Rectangle<float> tag{width - w - 12.0f, drop.lineY - 13.0f, w, 26.0f};
        g.fillRoundedRectangle(tag, 3.0f);
        drawText(g, label, tag, font, token("selecao-interna"), juce::Justification::centred);
    }
    const juce::Rectangle<float> card{dragPos_.x - 34.0f, dragPos_.y - 24.0f, 232.0f, 46.0f};
    g.setColour(token("controle-ativo"));
    g.fillRoundedRectangle(card, 3.0f);
    g.setColour(row.tint.bg);
    g.fillRect(card.withWidth(34.0f));
    drawText(g, juce::String(row.number), card.withWidth(34.0f), fonts::text(16.0f, 700), row.tint.ink, juce::Justification::centred);
    drawText(g, row.name, card.withTrimmedLeft(46.0f).withTrimmedRight(8.0f), fonts::text(14.0f, 600), token("texto"),
             juce::Justification::centredLeft);
    g.setColour(token("selecao"));
    g.drawRoundedRectangle(card, 3.0f, 2.0f);
}

const TimelineBody::Hit* TimelineBody::hitAt(juce::Point<float> at) const
{
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->area.contains(at)) {
            return &*it;
        }
    }
    return nullptr;
}

const TimelineView::RowPaint* TimelineBody::rowOf(Id id) const
{
    const auto index = view_.indexOfRow(id);
    return index < 0 ? nullptr : &view_.rows()[static_cast<std::size_t>(index)];
}

void TimelineBody::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // Ctrl/Shift: zoom e rolagem da timeline; sem modificador, a roda rola as faixas (viewport)
    if (!view_.wheelZoomOrScroll(e.getEventRelativeTo(&view_), wheel)) {
        Component::mouseWheelMove(e, wheel);
    }
}

void TimelineBody::mouseMove(const juce::MouseEvent& e)
{
    const auto* hit = hitAt(e.position);
    setMouseCursor(hit != nullptr && hit->act == Act::resize ? juce::MouseCursor::UpDownResizeCursor
                                                             : juce::MouseCursor::NormalCursor);
}

void TimelineBody::mouseDown(const juce::MouseEvent& e)
{
    if (view_.overlayOpen()) {
        view_.closeOverlay();
    }
    dragging_ = false;
    const auto* hit = hitAt(e.position);
    if (hit == nullptr) {
        view_.clearSelection();
        return;
    }
    const Hit found = *hit;  // as ações abaixo repintam e refazem hits_

    switch (found.act) {
        case Act::emptyFaixa: view_.addTrack(TrackKind::audio); return;
        case Act::emptyMidi: view_.addTrack(TrackKind::midi); return;
        case Act::emptyImport: view_.importAudio(); return;
        case Act::clip: {
            // ponto do clique (em compassos) para o Ctrl+E
            view_.noteClipClick(found.clip, view_.barsAtX(e.position.x));
            if (e.mods.isCtrlDown() && !e.mods.isPopupMenu()) {
                view_.toggleClipMark(found.clip);  // Ctrl+clique marca vários clipes, sem arrastar
                return;
            }
            view_.selectClip(found.clip);
            if (e.mods.isPopupMenu()) {
                view_.openOverlay(TimelineView::Overlay::clipMenu, found.clip);
                return;
            }
            for (const auto& candidate : view_.rows()) {
                for (const auto& clip : candidate.clips) {
                    if (clip.id == found.clip) {
                        dragging_ = true;
                        dragAct_ = Act::clip;
                        dragClip_ = found.clip;
                        dragClipTrack_ = candidate.id;
                        dragClipStart_ = clip.startBars;
                        dragStart_ = e.position;
                        dragMoved_ = false;
                        dragOffsetBars_ = 0.0;
                    }
                }
            }
            return;
        }
        default: break;
    }

    const auto* row = rowOf(found.row);
    if (row == nullptr) {
        return;
    }
    const Id id = row->id;
    const auto begin = [&](Act act, double value) {
        dragging_ = true;
        dragAct_ = act;
        dragRow_ = id;
        dragStart_ = e.position;
        dragStartValue_ = value;
        dragMoved_ = false;
    };
    switch (found.act) {
        case Act::mute: view_.setMute(id, !row->muted); break;
        case Act::monitorOff: view_.setMonitor(id, MonitorMode::off); break;
        case Act::monitorAuto: view_.setMonitor(id, MonitorMode::automatic); break;
        case Act::monitorOn: view_.setMonitor(id, MonitorMode::on); break;
        case Act::monitorCycle: view_.setMonitor(id, row->monitor == MonitorMode::off ? MonitorMode::automatic : row->monitor == MonitorMode::automatic ? MonitorMode::on : MonitorMode::off); break;
        case Act::solo: view_.setSolo(id, !row->solo); break;
        case Act::arm: view_.arm(id, !row->armed); break;
        case Act::peak: view_.resetPeak(id); break;
        case Act::trackChevron: view_.toggleTrackCollapsed(id); break;
        case Act::groupChevron: view_.toggleGroupCollapsed(id); break;
        case Act::input: view_.openOverlay(TimelineView::Overlay::inputMenu, id); break;
        case Act::menu: view_.openMenu(id); break;
        case Act::colour: view_.openOverlay(TimelineView::Overlay::colourTrack, id); break;
        case Act::icon: view_.openOverlay(TimelineView::Overlay::iconTrack, id); break;
        case Act::autoTarget: view_.openOverlay(TimelineView::Overlay::autoMenu, id); break;
        case Act::autoPoint:
            view_.selectAutoPoint(id, found.index);
            startAutoDrag(id, found.index);
            break;
        case Act::autoLane: {
            // clique na área: cria o ponto onde clicou e já o arrasta
            const int index = view_.indexOfRow(id);
            const auto* lane = rowOf(id);
            if (index < 0 || lane == nullptr || !lane->autoTarget) {
                break;
            }
            const auto target = *lane->autoTarget;
            const float top = view_.rowTop(static_cast<std::size_t>(index));
            const float span = view_.rows()[static_cast<std::size_t>(index)].shown - 2.0f * kAutoPad;
            const double beats = std::max(0.0, view_.barsAtX(e.position.x) * kBeatsPerBar);
            const double value = std::clamp(1.0 - (static_cast<double>(e.position.y) - top - kAutoPad) / span, 0.0, 1.0);
            if (const int added = view_.addAutoPoint(id, target, beats, value); added >= 0) {
                view_.selectAutoPoint(id, added);
                startAutoDrag(id, added);
            }
            break;
        }
        case Act::name:
            view_.selectRow(id, e.mods);
            if (e.mods.isPopupMenu()) {
                view_.openMenu(id);
            } else {
                begin(Act::name, 0.0);
            }
            break;
        case Act::fader: begin(Act::fader, row->gainDb); break;
        case Act::pan: begin(Act::pan, row->pan); break;
        case Act::resize: begin(Act::resize, row->full); break;
        default: break;
    }
}

void TimelineBody::startAutoDrag(Id track, int index)
{
    dragging_ = true;
    dragAct_ = Act::autoPoint;
    dragRow_ = track;
    dragAutoIndex_ = index;
    dragMoved_ = false;
}

void TimelineBody::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    if (dragAct_ == Act::fader) {
        const auto* row = rowOf(dragRow_);
        if (row == nullptr) {
            return;
        }
        const double position = std::clamp((static_cast<double>(e.position.x) - faderLeft(*row)) / faderWidth(*row), 0.0, 1.0);
        const double db = position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
        if (view_.setGain(dragRow_, db, dragMoved_)) {
            dragMoved_ = true;
        }
    } else if (dragAct_ == Act::pan) {
        const double pan = std::clamp(dragStartValue_ + (static_cast<double>(dragStart_.y) - e.position.y) / 100.0, -1.0, 1.0);
        if (view_.setPan(dragRow_, pan, dragMoved_)) {
            dragMoved_ = true;
        }
    } else if (dragAct_ == Act::resize) {
        view_.resizeTrack(dragRow_, static_cast<float>(dragStartValue_) + e.position.y - dragStart_.y);
    } else if (dragAct_ == Act::name) {
        rowDrag_ = rowDrag_ || e.position.getDistanceFrom(dragStart_) > 6.0f;
        if (rowDrag_) {
            dragPos_ = e.position;
            repaint();
        }
    } else if (dragAct_ == Act::autoPoint) {
        const int index = view_.indexOfRow(dragRow_);
        const auto* lane = rowOf(dragRow_);
        if (index < 0 || dragAutoIndex_ < 0 || lane == nullptr || !lane->autoTarget) {
            return;
        }
        const auto target = *lane->autoTarget;
        const float top = view_.rowTop(static_cast<std::size_t>(index));
        const float span = view_.rows()[static_cast<std::size_t>(index)].shown - 2.0f * kAutoPad;
        const double beats = std::max(0.0, view_.barsAtX(e.position.x) * kBeatsPerBar);
        const double value = std::clamp(1.0 - (static_cast<double>(e.position.y) - top - kAutoPad) / span, 0.0, 1.0);
        dragAutoIndex_ = view_.moveAutoPoint(dragRow_, target, dragAutoIndex_, beats, value, dragMoved_);
        view_.selectAutoPoint(dragRow_, dragAutoIndex_);
        dragMoved_ = true;
    } else if (dragAct_ == Act::clip) {
        const double deltaBars = (static_cast<double>(e.position.x) - dragStart_.x) * view_.barsPerPixel();
        const double target = std::max(0.0, std::round(dragClipStart_ + deltaBars));
        dragOffsetBars_ = target - dragClipStart_;
        // conta como arrasto se mudou de compasso ou saiu da linha
        dragMoved_ = dragMoved_ || std::abs(deltaBars) >= 0.5 || std::abs(e.position.y - dragStart_.y) > view_.linha() * 0.5f;
        repaint();
    }
}

void TimelineBody::mouseUp(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    dragging_ = false;
    if (dragAct_ == Act::clip) {
        const Id clip = dragClip_;
        dragClip_ = 0;
        if (dragMoved_) {
            // destino: a faixa sob o ponteiro; fora de uma faixa, ignora
            const auto& rows = view_.rows();
            for (std::size_t index = 0; index < rows.size(); ++index) {
                const float top = view_.rowTop(index);
                if (e.position.y >= top && e.position.y < top + rows[index].shown && !rows[index].removing &&
                    rows[index].type == TimelineView::RowType::track) {
                    view_.moveClip(clip, rows[index].id, dragClipStart_ + dragOffsetBars_);
                    break;
                }
            }
        }
        dragOffsetBars_ = 0.0;
        repaint();
    } else if (rowDrag_) {
        const auto drop = dropAt(e.position.y);
        rowDrag_ = false;
        if (drop.valid) {
            view_.moveToGroup(dragRow_, drop.group);
        }
        repaint();
    }
}

void TimelineBody::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto* hit = hitAt(e.position);
    if (hit == nullptr) {
        return;
    }
    if (hit->act == Act::name) {
        view_.beginRename(hit->row);
    } else if (hit->act == Act::peak) {
        view_.resetAllPeaks();
    }
}
}  // namespace daw::ui
