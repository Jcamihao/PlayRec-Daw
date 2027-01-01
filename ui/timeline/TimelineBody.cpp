#include "ui/timeline/TimelineBody.h"
#include "ui/timeline/TrackIconArt.h"
#include "ui/shell/timbres/TimbreList.h"
#include "ui/timeline/timbres/TrackTimbreLine.h"
#include "ui/widgets/DropOutline.h"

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
const char* kAudioIcon = "<path d=\"M1.5 6v.01M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v.01\"/>";
const char* kCheckMark = "<path d=\"M2.5 6.3 5 8.8l4.7-5.3\"/>";  // sinal de marcado (design Faixas)
const char* kSmallChevron = "<path d=\"M2 3.5 5 6.5 8 3.5\"/>";
constexpr float kAutoPoints = 56.0f;  // abaixo disto a linha aparece sem pontos nem etiqueta (design)

// Losango de "automatizado" (design FolhaFaixa), no canto do controle.
void paintDiamond(juce::Graphics& g, float x, float y)
{
    juce::Path diamond;
    diamond.addQuadrilateral(x + 4.5f, y, x + 9.0f, y + 4.5f, x + 4.5f, y + 9.0f, x, y + 4.5f);
    g.setColour(daw::ui::token("lampada"));
    g.fillPath(diamond);
    g.setColour(daw::ui::token("fundo"));
    g.strokePath(diamond, juce::PathStrokeType{1.0f});
}

// Valor do ponto como o design escreve no balão.
juce::String autoValueText(daw::AutomationTarget::Kind kind, double value)
{
    if (kind == daw::AutomationTarget::Kind::volume) {
        return daw::ui::draw::dbLabel(daw::ui::lane::volumeDb(value), false) + " dB";
    }
    if (kind == daw::AutomationTarget::Kind::pan) {
        const int pan = juce::roundToInt(std::abs(value - 0.5) * 200.0);
        return pan == 0 ? juce::String{"C"} : juce::String{value < 0.5 ? "E" : "D"} + juce::String{pan};
    }
    return juce::String{juce::roundToInt(value * 100.0)} + "%";
}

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
    lanes_.clear();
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
            if (bar > 0 && (bar % (step < 4 ? 4 : step * 4) == 0) == strong) {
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
    for (std::size_t index = 0; view_.dropTrack_ && index < rows.size(); ++index) {
        if (rows[index].id == *view_.dropTrack_ && !rows[index].removing) {
            paintDropOutline(g, {0.0f, view_.rowTop(index), width, rows[index].shown});
        }
    }
}

juce::String TimelineBody::getTooltip()
{
    const auto at = getMouseXYRelative().toFloat();
    if (at.x < view_.headerX()) {
        return {};
    }
    const auto& rows = view_.rows();
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const auto& row = rows[index];
        const float top = view_.rowTop(index);
        if (row.timbre && !row.removing && at.y >= top && at.y < top + row.shown
            && daw::ui::timbres::lineModeFor(row.shown, true) != daw::ui::timbres::LineMode::full) {
            return juce::String::fromUTF8(daw::ui::timbres::trackTip(row.timbre->name.toStdString(), row.timbre->modified,
                                                                     row.timbre->missing).c_str());
        }
    }
    return {};
}

void TimelineBody::paintEmpty(juce::Graphics& g, float width)
{
    // cartão "Projeto vazio" centrado na área das faixas (mockup EstadoVazio)
    const auto font = fonts::text(13.0f, 600);
    struct Button {
        const char* label;
        const char* shortcut;  // "" = sem selo
        bool primary;
        juce::Rectangle<float>* slot;
        Act act;
    };
    const std::array<Button, 3> buttons{{{"Faixa de \xc3\xa1udio", "Ctrl+T", true, &emptyFaixa_, Act::emptyFaixa},
                                         {"Faixa MIDI", "Ctrl+Shift+T", false, &emptyMidi_, Act::emptyMidi},
                                         {"Importar \xc3\xa1udio", "", false, &emptyImport_, Act::emptyImport}}};
    const auto keyFont = fonts::number(14.0f);
    const auto badgeOf = [&keyFont](const Button& button) {
        return button.shortcut[0] == '\0' ? 0.0f : std::ceil(keyFont.getStringWidthFloat(button.shortcut)) + 12.0f;
    };
    const auto widthOf = [&font, &badgeOf](const Button& button) {
        const float badge = badgeOf(button);
        return std::ceil(font.getStringWidthFloat(juce::String::fromUTF8(button.label))) + 32.0f +
               (badge > 0.0f ? badge + 10.0f : 0.0f);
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
        auto label = area.reduced(16.0f, 0.0f);
        if (const float badge = badgeOf(button); badge > 0.0f) {
            const auto key = label.removeFromRight(badge).withSizeKeepingCentre(badge, 18.0f);
            g.setColour(token("fundo"));
            g.fillRoundedRectangle(key, 2.0f);
            drawText(g, button.shortcut, key, keyFont, token("texto-apoio"), juce::Justification::centred);
        }
        drawText(g, juce::String::fromUTF8(button.label), label, font, button.primary ? token("destaque-texto") : token("texto"),
                 juce::Justification::centredLeft);
        hits_.push_back({area, button.act, 0, 0});
        x += area.getWidth() + 8.0f;
    }
}

// Linha de automação (design Faixas / FolhaFaixa): a pista escurece, a linha reta liga os pontos e o nome do
// alvo fica no canto. Valor 0 embaixo, 1 em cima. Só o clique em cima da linha cria ponto; fora dela os clipes
// continuam recebendo clique e arraste.
void TimelineBody::paintAutomation(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width)
{
    const float margin = lane::pad(height);
    const float span = height - 2.0f * margin;
    const auto yOf = [top, margin, span](double value) {
        return top + margin + span * static_cast<float>(1.0 - std::clamp(value, 0.0, 1.0));
    };
    const float left = barX(0.0);
    const float right = view_.headerX();  // o cabeçalho fica fora: nem desenho nem clique
    const bool full = height >= kAutoPoints;
    const auto kind = row.autoTarget->kind;

    g.setColour(token("fundo").withAlpha(0.62f));
    g.fillRect(0.0f, top, right, height - 1.0f);

    if (row.mode == 2) {
        std::vector<std::pair<juce::String, double>> guides;
        if (kind == AutomationTarget::Kind::volume) {
            for (const int db : {0, -12, -30}) {
                guides.push_back({db == 0 ? juce::String{"0 dB"} : kMinus + juce::String{-db}, lane::volumePosition(db)});
            }
        } else {
            guides.push_back({kind == AutomationTarget::Kind::pan ? "C" : "50%", 0.5});
        }
        for (const auto& [name, value] : guides) {
            g.setColour(token("controle-ativo"));
            g.fillRect(left, yOf(value), right - left, 1.0f);
            drawText(g, name, {5.0f, yOf(value) - 16.0f, 60.0f, 15.0f}, fonts::number(15.0f, 500), token("texto-apoio"),
                     juce::Justification::centredLeft);
        }
    }

    const auto& points = row.autoPoints;
    std::vector<lane::Pixel> pixels;
    pixels.push_back({left, yOf(points.empty() ? row.autoBase : points.front().value)});
    for (const auto& point : points) {
        pixels.push_back({barX(point.at.value / kBeatsPerBar), yOf(point.value)});
    }
    pixels.push_back({std::max(static_cast<double>(width), pixels.back().x), pixels.back().y});

    juce::Path line;
    line.startNewSubPath(static_cast<float>(pixels.front().x), static_cast<float>(pixels.front().y));
    for (const auto& pixel : pixels) {
        line.lineTo(static_cast<float>(pixel.x), static_cast<float>(pixel.y));
    }
    g.setColour(token("fundo"));
    g.strokePath(line, juce::PathStrokeType{6.0f, juce::PathStrokeType::curved});
    g.setColour(token("texto"));
    g.strokePath(line, juce::PathStrokeType{2.0f, juce::PathStrokeType::curved});

    const juce::Rectangle<float> area{0.0f, top, right, height};
    hits_.push_back({area, Act::autoLane, row.id, 0, static_cast<int>(lanes_.size())});
    lanes_.push_back(std::move(pixels));
    if (!full) {
        return;
    }

    const int selected = view_.selectedAutoPoint(row.id);
    for (int index = 0; index < static_cast<int>(points.size()); ++index) {
        const auto& point = points[static_cast<std::size_t>(index)];
        const float x = barX(point.at.value / kBeatsPerBar);
        const float y = yOf(point.value);
        const float size = index == selected ? 14.0f : 10.0f;
        const juce::Rectangle<float> dot{x - size * 0.5f, y - size * 0.5f, size, size};
        g.setColour(token(index == selected ? "lampada" : "texto"));
        g.fillEllipse(dot);
        g.setColour(token("fundo"));
        g.drawEllipse(dot.reduced(1.0f), 2.0f);
        const auto hit = juce::Rectangle<float>{x - 11.0f, y - 11.0f, 22.0f, 22.0f}.getIntersection(area);
        if (!hit.isEmpty()) {
            hits_.push_back({hit, Act::autoPoint, row.id, 0, index});
        }
    }

    // etiqueta com o nome do alvo, no canto direito da pista
    const auto font = fonts::text(11.0f, 600);
    const float tagW = std::min(right - 16.0f, font.getStringWidthFloat(row.autoName) + 26.0f);
    const juce::Rectangle<float> tag{right - 8.0f - tagW, top + 3.0f, tagW, 18.0f};
    g.setColour(token("fundo"));
    g.fillRoundedRectangle(tag, 2.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(tag.reduced(0.5f), 2.0f, 1.0f);
    paintDiamond(g, tag.getX() + 6.0f, tag.getCentreY() - 4.5f);
    drawText(g, row.autoName, tag.withTrimmedLeft(20.0f).withTrimmedRight(4.0f), font, token("texto"),
             juce::Justification::centredLeft);

    // balão do ponto arrastado: compasso.tempo e valor
    if (dragging_ && dragAct_ == Act::autoPoint && dragRow_ == row.id && selected >= 0
        && selected < static_cast<int>(points.size())) {
        const auto& point = points[static_cast<std::size_t>(selected)];
        const int beat = juce::roundToInt(point.at.value);
        const int perBar = static_cast<int>(kBeatsPerBar);
        const auto text = juce::String{beat / perBar + 1} + "." + juce::String{beat % perBar + 1} + ".1   "
                          + autoValueText(kind, point.value);
        const auto bold = fonts::text(12.0f, 700);
        const float w = bold.getStringWidthFloat(text) + 18.0f;
        const float x = barX(point.at.value / kBeatsPerBar);
        const juce::Rectangle<float> balloon{x + 18.0f + w < right ? x + 18.0f : x - 18.0f - w,
                                             std::clamp(yOf(point.value) - 12.0f, top + 1.0f, top + height - 25.0f), w, 24.0f};
        g.setColour(token("destaque"));
        g.fillRoundedRectangle(balloon, 2.0f);
        drawText(g, text, balloon, bold, token("destaque-texto"), juce::Justification::centred);
    }
}

void TimelineBody::paintRow(juce::Graphics& g, const TimelineView::RowPaint& row, float top, float height, float width)
{
    const bool group = row.type == TimelineView::RowType::group;
    // altura pelo conteúdo (design FolhaTamanhos): até 55 px, uma linha; 56 a 75, duas; 76 ou mais, três
    const bool compact = row.mode == 0 || (!group && row.mode == 1 && height < 56.0f);  // recolhida: tudo numa linha
    const bool expanded = row.mode == 2;  // expandida: entrada e automação em linhas próprias
    const bool modern = !group && !compact;  // faixa normal e expandida: cabeçalho do design Faixas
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
    const juce::Colour ink = muted ? token("faixa-muda-texto") : row.tint.ink;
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
        const juce::Rectangle<float> pan{dbX - 34.0f, y1, 30.0f, 22.0f};
        float x = pan.getX() - (group ? 26.0f : 52.0f);
        // recolhida: ícone de 16 px antes do nome (design FolhaIcoFaixa)
        float nameStart = nameX;
        if (row.icon && !group) {
            const juce::Rectangle<float> glyph{nameX, y1 + 3.0f, 16.0f, 16.0f};
            drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(1.6f), iconArt(row.icon), text);
            hits_.push_back({glyph, Act::icon, row.id, 0});
            nameStart += 22.0f;
        }
        drawText(g, row.name, {nameStart, y1, x - 30.0f - nameStart, 22.0f}, nameFont, text, juce::Justification::centredLeft);
        toggle({x - 26.0f, y1 + 1.0f, 22.0f, 20.0f}, "M", muted, "mute", "mute-texto", Act::mute);
        toggle({x, y1 + 1.0f, 22.0f, 20.0f}, "S", row.solo, "ligado", "ligado-texto", Act::solo);
        if (!group) {
            armButton({x + 26.0f, y1 + 1.0f, 22.0f, 20.0f});
        }
        // pan e volume: arrastar na vertical muda, duplo clique zera
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pan, 2.0f);
        const int p = juce::roundToInt(row.pan * 100.0);
        drawText(g, p < 0 ? "E" + juce::String(-p) : p > 0 ? "D" + juce::String(p) : juce::String{"C"}, pan,
                 fonts::number(14.0f, 500), token("lampada"), juce::Justification::centred);
        hits_.push_back({pan, Act::pan, row.id, 0});
        dbBox({dbX, y1, 45.0f, 22.0f});
        hits_.push_back({{dbX, y1, 45.0f, 22.0f}, Act::gain, row.id, 0});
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
            // design Faixas: a faixa expandida também mostra a linha do timbre (aqui, como mais um campo)
            if (row.timbre && height >= 160.0f) {
                caption(top + 134.0f, "Timbre");
                const juce::Rectangle<float> timbre{x0 + 66.0f, top + 134.0f, right - x0 - 66.0f, 22.0f};
                const auto& mark = *row.timbre;
                field(timbre, mark.name + (mark.modified ? " *" : "") + (mark.missing ? juce::String::fromUTF8(" (falta plugin)") : juce::String{}), text);
                hits_.push_back({timbre, Act::timbre, row.id, 0});
            }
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
    if (row.autoTarget && row.type == TimelineView::RowType::track && !row.removing && height >= 24.0f) {
        paintAutomation(g, row, top, height, width);
    }
    if (const auto mark = view_.mark(); mark && mark->track == row.id && !group) {
        paintMark(g, mark->bars, top, height);
    }
    g.restoreState();

    g.restoreState();
    // contorno da faixa (cabeçalho e pista), pedido do dono
    g.setColour(borda);
    g.drawRect(juce::Rectangle<float>{0.0f, top, width, height}, 1.0f);
}

// Marca de corte (design Faixas): filete de fundo, tracejado e a posição escrita embaixo.
void TimelineBody::paintMark(juce::Graphics& g, double bars, float top, float height)
{
    const float x = barX(bars);
    g.setColour(token("fundo"));
    g.fillRect(x - 3.0f, top, 6.0f, height);
    g.setColour(token("texto"));
    for (float y = top; y < top + height; y += 9.0f) {
        g.fillRect(x - 1.0f, y, 2.0f, std::min(6.0f, top + height - y));
    }
    if (height < 28.0f) {
        return;
    }
    const juce::String where{edit::positionLabel(bars * 4.0)};
    const auto font = fonts::number(16.0f, 500);
    const float w = 5.0f + 12.0f + 5.0f + font.getStringWidthFloat(where) + 7.0f;
    // perto da borda esquerda a etiqueta vai para a direita da linha
    const bool right = x - 9.0f - w < 0.0f || bars < view_.scrollBars() + view_.visibleBars() * 0.1;
    const juce::Rectangle<float> tag{right ? x + 6.0f : x - 6.0f - w, top + height - 24.0f, w, 20.0f};
    g.setColour(token("fundo"));
    g.fillRoundedRectangle(tag, 1.0f);
    g.setColour(token("texto"));
    g.drawRoundedRectangle(tag.reduced(0.5f), 1.0f, 1.0f);
    drawSvg(g, {tag.getX() + 5.0f, tag.getY() + 4.0f, 12.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.6f),
            "<circle cx=\"4\" cy=\"4\" r=\"2\"/><circle cx=\"4\" cy=\"12\" r=\"2\"/><path d=\"M5.5 5.5 14 12M5.5 10.5 14 4\"/>",
            token("texto"));
    drawText(g, where, tag.withTrimmedLeft(22.0f), font, token("texto"), juce::Justification::centredLeft);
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
    const juce::Colour ink = muted ? token("faixa-muda-texto") : row.tint.ink;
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
    // selo "Nova" (design Faixas): ao lado do nome, 15 px, só nas faixas coladas ou duplicadas agora
    const auto nameFont = fonts::text(13.0f, 700);
    const float novaW = view_.pastedTrack(row.id) ? fonts::text(11.0f, 700).getStringWidthFloat(juce::String{"Nova"}) + 8.0f : 0.0f;
    const bool novaShown = novaW > 0.0f && blockW - 31.0f - (view_.trackSelection().size() >= 2 ? 22.0f : 0.0f) >= novaW + 6.0f;
    // sinal de marcado (design Faixas t.marcada): 16 px no fim do bloco, com 2 ou mais faixas marcadas
    const auto marked = view_.trackSelection();
    const bool severalTracks = marked.size() >= 2 && std::find(marked.begin(), marked.end(), row.id) != marked.end();
    const float signSpace = severalTracks ? 22.0f : 0.0f;  // 16 px do sinal e 6 px de espaço
    const float nameMax = std::max(0.0f, blockW - 31.0f - signSpace - (novaShown ? novaW + 6.0f : 0.0f));
    drawText(g, row.name, {shift + 26.0f, top + 9.0f, nameMax, 20.0f}, nameFont, ink, juce::Justification::centredLeft);
    if (severalTracks) {
        const juce::Rectangle<float> sign{shift + blockW - 21.0f, top + 11.0f, 16.0f, 16.0f};
        g.setColour(ink);
        g.fillEllipse(sign);
        drawSvg(g, sign.reduced(2.0f), 12.0f, 12.0f, kStroke + strokeWidth(2.0f), kCheckMark, colourBg);
    }
    if (novaShown) {
        const float textW = std::min(nameFont.getStringWidthFloat(row.name), nameMax);
        const juce::Rectangle<float> badge{shift + 26.0f + textW + 6.0f, top + 11.5f, novaW, 15.0f};
        g.setColour(ink);
        g.fillRoundedRectangle(badge, 1.0f);
        drawText(g, juce::String{"Nova"}, badge, fonts::text(11.0f, 700), colourBg, juce::Justification::centred);
    }
    // ícone e menu: no rodapé do bloco (com duas linhas, sobem para não sair da faixa)
    const bool expanded = row.mode == 2;
    const float rowB = expanded ? top + height - 27.0f : lines == 3 ? top + 75.0f : top + height - 26.0f;
    // instrumento abrindo ou que não abriu: linha sob o nome; na faixa baixa, só o ícone, no lugar do tipo
    const bool loadLine = row.load != 0 && height >= 88.0f;
    if (row.load != 0) {
        const juce::Rectangle<float> glyph{shift + 10.0f, loadLine ? top + 33.0f : rowB + 3.0f, 12.0f, 12.0f};
        if (row.load == 2) {
            drawSvg(g, glyph, 14.0f, 14.0f, kStroke + strokeWidth(1.6f), "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v.1\"/>", ink);
        } else {
            drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(2.6f), "<path d=\"M12 3.5a8.5 8.5 0 1 1-8.5 8.5\"/>", ink);
        }
        if (loadLine) {
            drawText(g, juce::String::fromUTF8(row.load == 2 ? "N\xc3\xa3o abriu" : "Carregando"),
                     {shift + 26.0f, top + 31.0f, blockW - 31.0f, 16.0f}, fonts::text(11.0f, 600), ink,
                     juce::Justification::centredLeft);
        }
        hits_.push_back({loadLine ? juce::Rectangle<float>{shift + 6.0f, top + 31.0f, blockW - 12.0f, 16.0f}
                                  : glyph.expanded(3.0f), Act::loading, row.id, 0});
    }
    if (row.load != 0 && !loadLine) {
    } else if (row.icon && expanded) {
        // expandida: ícone de 40 px no meio do bloco (design FolhaIcoFaixa)
        const float free = loadLine ? top + 49.0f : top + 29.0f;
        const juce::Rectangle<float> glyph{shift + 9.0f, std::floor((free + rowB - 40.0f) * 0.5f), 40.0f, 40.0f};
        drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(1.6f), iconArt(row.icon), ink);
        hits_.push_back({glyph, Act::icon, row.id, 0});
    } else if (row.icon) {
        // compacta e normal: ícone de 20 px embaixo do nome (design FolhaIcoFaixa)
        const juce::Rectangle<float> glyph{shift + 9.0f, rowB - 1.0f, 20.0f, 20.0f};
        drawSvg(g, glyph, 24.0f, 24.0f, kStroke + strokeWidth(1.6f), iconArt(row.icon), ink);
        hits_.push_back({glyph, Act::icon, row.id, 0});
    } else {
        drawSvg(g, {shift + 9.0f, rowB + 2.0f, 16.0f, 12.0f}, 16.0f, 12.0f, kStroke + strokeWidth(1.6f),
                row.kind == TrackKind::midi ? kMidiIcon : kAudioIcon, ink);
    }
    const juce::Rectangle<float> menuButton{shift + blockW - 29.0f, rowB, 24.0f, 18.0f};
    drawSvg(g, {menuButton.getX() + 5.0f, rowB + 7.0f, 14.0f, 4.0f}, 14.0f, 4.0f, "fill=\"currentColor\"", kDots, ink);
    hits_.push_back({menuButton, Act::menu, row.id, 0});

    // timbre da faixa: linha com o nome (altura 88 ou mais) ou botão pequeno (56 a 87); clique abre o menu "Timbre"
    // com o aviso de carga do instrumento, a linha do timbre desce; sem altura para as duas, espera a carga
    if (row.timbre && !(loadLine && height < 110.0f)) {
        static const std::string kTimbreBody = "<path d=\"M1.5 8h5v8h-5zM9.5 8h5v8h-5zM17.5 8h5v8h-5zM6.5 12h3M14.5 12h3\"/>";
        static const std::string kMissingBody = "<path d=\"M12 3.5 21.5 20.5H2.5zM12 10v4.5M12 17.3v.01\"/>";
        const auto& mark = *row.timbre;
        const auto mode = daw::ui::timbres::lineModeFor(height, true);
        const std::string& body = mark.missing ? kMissingBody : kTimbreBody;
        if (mode == daw::ui::timbres::LineMode::full) {
            const juce::Rectangle<float> line{shift + 4.0f, top + (loadLine ? 50.0f : 34.0f), blockW - 8.0f, 22.0f};
            drawSvg(g, {line.getX() + 2.0f, line.getY() + 4.0f, 14.0f, 14.0f}, 24.0f, 24.0f, kStroke + strokeWidth(2.0f), body, ink);
            const float starW = mark.modified ? 10.0f : 0.0f;
            drawText(g, mark.name, {line.getX() + 20.0f, line.getY(), line.getWidth() - 20.0f - starW, line.getHeight()},
                     fonts::text(11.0f, 600), ink, juce::Justification::centredLeft);
            if (mark.modified) {
                drawText(g, "*", {line.getRight() - 12.0f, line.getY(), 12.0f, line.getHeight()}, fonts::text(14.0f, 700), ink,
                         juce::Justification::centred);
            }
            hits_.push_back({line, Act::timbre, row.id, 0});
        } else if (mode == daw::ui::timbres::LineMode::compact) {
            const juce::Rectangle<float> compactBox{menuButton.getX() - 30.0f, rowB, 26.0f, 22.0f};
            drawSvg(g, {compactBox.getX() + 4.0f, compactBox.getY() + 3.5f, 15.0f, 15.0f}, 24.0f, 24.0f, kStroke + strokeWidth(2.0f), body,
                    ink);
            if (mark.modified) {
                drawText(g, "*", {compactBox.getX() + 18.0f, compactBox.getY(), 8.0f, compactBox.getHeight()}, fonts::text(13.0f, 700), ink,
                         juce::Justification::centred);
            }
            hits_.push_back({compactBox, Act::timbre, row.id, 0});
        }
    }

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
    hits_.push_back({db, Act::gain, row.id, 0});
    if (row.autoVol) {
        paintDiamond(g, db.getX() - 1.0f, db.getY() - 3.0f);
    }
    if (!narrow) {
        const juce::Rectangle<float> pan{rightEnd - 40.0f, y2, 40.0f, 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pan, 2.0f);
        const double p = row.pan * 100.0;
        drawText(g, p < -0.5 ? juce::String{"E"} + juce::String(juce::roundToInt(-p)) : p > 0.5 ? juce::String{"D"} + juce::String(juce::roundToInt(p)) : juce::String{"C"},
                 pan, fonts::number(16.0f, 500), token("lampada"), juce::Justification::centred);
        if (row.autoPan) {
            paintDiamond(g, pan.getRight() - 7.0f, pan.getY() - 3.0f);
        }
        hits_.push_back({pan, Act::pan, row.id, 0});
    }

    // linha 3: automação (sem backend ainda: só a aparência) e o valor da curva
    if (narrow) {
        if (lines == 3) {
            const juce::Rectangle<float> autoButton{solo.getX(), y3, 24.0f, 20.0f};
            if (row.autoTarget) {
                g.setColour(token("ligado"));
                g.fillRoundedRectangle(autoButton, 2.0f);
            }
            drawSvg(g, {solo.getX() + 5.0f, y3 + 4.0f, 14.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.7f), kAutoIconPath,
                    row.autoTarget ? token("ligado-texto") : apoio);
            if (row.autoVol || row.autoPan || !row.autoPoints.empty()) {
                paintDiamond(g, autoButton.getX() + 15.0f, y3);
            }
            hits_.push_back({autoButton, Act::autoTarget, row.id, 0});
        }
        const juce::Rectangle<float> pill{solo.getX(), y2, rightEnd - solo.getX(), 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pill, 10.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(pill.reduced(0.5f), 10.0f, 1.0f);
        drawText(g, dbLabel(row.level.peakDb), pill, fonts::number(15.0f, 500), token("visor-texto"), juce::Justification::centred);
    } else if (lines == 3) {
        const juce::Rectangle<float> autoButton{numX0, y3, colX - 9.0f - numX0, 20.0f};
        const auto autoInk = row.autoTarget ? token("ligado-texto") : apoio;
        if (row.autoTarget) {
            g.setColour(token("ligado"));
            g.fillRoundedRectangle(autoButton, 2.0f);
        }
        drawSvg(g, {autoButton.getX() + 4.0f, y3 + 4.0f, 14.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(1.7f), kAutoIconPath, autoInk);
        drawText(g, row.autoTarget ? row.autoName : juce::String::fromUTF8("Automa\xc3\xa7\xc3\xa3o"), autoButton.withTrimmedLeft(22.0f), fonts::text(12.0f, 500),
                 autoInk, juce::Justification::centredLeft);
        if (row.autoVol || row.autoPan || !row.autoPoints.empty()) {
            paintDiamond(g, autoButton.getX() + 15.0f, y3);
        }
        hits_.push_back({autoButton, Act::autoTarget, row.id, 0});
        const juce::Rectangle<float> pill{colX, y3, 49.0f, 20.0f};
        g.setColour(token("visor"));
        g.fillRoundedRectangle(pill, 10.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(pill.reduced(0.5f), 10.0f, 1.0f);
        drawText(g, dbLabel(row.level.peakDb), pill, fonts::number(15.0f, 500), token("visor-texto"), juce::Justification::centred);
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

// Onda real, só as colunas visíveis: o custo depende da tela, não da duração do arquivo.
void TimelineBody::paintWave(juce::Graphics& g, Id clip, juce::Rectangle<float> area)
{
    const auto visible = area.getSmallestIntegerContainer().getIntersection(g.getClipBounds());
    if (visible.isEmpty() || area.getWidth() <= 0.0f) {
        return;
    }
    const double from = std::max(0.0, (visible.getX() - area.getX()) / static_cast<double>(area.getWidth()));
    const double to = std::min(1.0, (visible.getRight() - area.getX()) / static_cast<double>(area.getWidth()));
    const auto peaks = view_.backend().waveforms().peaks(clip, from, to, visible.getWidth());
    if (!peaks) {
        return;
    }
    const float mid = area.getCentreY();
    const float half = area.getHeight() * 0.47f;  // o mesmo teto da onda do design
    juce::RectangleList<float> columns;
    float x = static_cast<float>(visible.getX());
    for (const auto& peak : *peaks) {
        const float top = mid - std::min(1.0f, peak.max) * half;
        const float bottom = mid - std::max(-1.0f, peak.min) * half;
        columns.addWithoutMerging({x, top, 1.0f, std::max(1.0f, bottom - top)});
        x += 1.0f;
    }
    // tema claro: a onda ganha contorno (transparente nos temas escuros)
    if (const auto edge = token("contorno-onda"); !edge.isTransparent()) {
        juce::RectangleList<float> outline;
        for (const auto& column : columns) {
            outline.addWithoutMerging(column.expanded(0.0f, 1.0f));
        }
        g.saveState();
        g.setColour(edge);
        g.fillRectList(outline);
        g.restoreState();
    }
    g.fillRectList(columns);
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
        // selo "Colado" (design EdClipeColado): à direita do nome, 14 px, 11 px negrito
        const float nameY = boxTop + (compact ? (boxH - 13.2f) * 0.5f : 3.0f);
        // sinal de marcado (design Faixas c.varios): 15 px no fim do cabeçalho, com 2 ou mais clipes marcados
        const auto marks = view_.clipSelection();
        const bool several = marks.size() >= 2 && std::find(marks.begin(), marks.end(), clip.id) != marks.end();
        const float rightX = box.getRight() - 9.0f;
        const float signSpace = several ? 21.0f : 0.0f;  // 15 px do sinal e 6 px de espaço
        const bool pasted = view_.pastedClip(clip.id);
        const float badgeW = pasted ? fonts::text(11.0f, 700).getStringWidthFloat(juce::String{"Colado"}) + 10.0f : 0.0f;
        const bool badgeShown = pasted && box.getWidth() > badgeW + 40.0f + signSpace;
        const float nameW = std::max(0.0f, box.getWidth() - 18.0f - (badgeShown ? badgeW + 6.0f : 0.0f) - signSpace);
        drawText(g, clip.name, {x0 + 9.0f, nameY, nameW, 13.2f}, fonts::text(11.0f, 600), clipInk,
                 juce::Justification::centredLeft);
        if (several) {
            const juce::Rectangle<float> sign{rightX - 15.0f, nameY + (13.2f - 15.0f) * 0.5f, 15.0f, 15.0f};
            g.setColour(clipInk);
            g.fillEllipse(sign);
            drawSvg(g, sign.reduced(1.5f), 12.0f, 12.0f, kStroke + strokeWidth(2.0f), kCheckMark, clipBg);
        }
        if (badgeShown) {
            const juce::Rectangle<float> badge{rightX - (several ? 21.0f : 0.0f) - badgeW, nameY + (13.2f - 14.0f) * 0.5f, badgeW, 14.0f};
            g.setColour(clipInk);
            g.fillRoundedRectangle(badge, 1.0f);
            drawText(g, juce::String{"Colado"}, badge, fonts::text(11.0f, 700), clipBg, juce::Justification::centred);
        }
    }
    if (!compact && boxH > 40.0f) {
        g.setColour(clipInk);
        g.fillRect(x0 + 2.0f, boxTop + 20.2f, box.getWidth() - 4.0f, 1.0f);
        const juce::Rectangle<float> shapeArea{x0 + 2.0f, boxTop + 22.2f, box.getWidth() - 4.0f, boxH - 24.2f};
        g.setColour(clipInk);
        if (clip.audio) {
            paintWave(g, clip.id, shapeArea);
        } else if (clip.shape.width > 0.0f) {
            const auto transform = juce::AffineTransform::scale(shapeArea.getWidth() / clip.shape.width, shapeArea.getHeight() / 100.0f)
                                       .translated(shapeArea.getX(), shapeArea.getY());
            g.fillPath(clip.shape.path, transform);
        }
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

const TimelineBody::Hit* TimelineBody::hitAt(juce::Point<float> at, bool popup) const
{
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (it->act == Act::autoLane
            && (popup || lane::distanceToLine(lanes_[static_cast<std::size_t>(it->index)], {at.x, at.y}) > 8.0)) {
            continue;  // fora da linha o clique é do que está embaixo (clipe)
        }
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
    const auto act = hit != nullptr ? hit->act : Act::name;
    setMouseCursor(act == Act::resize || act == Act::gain ? juce::MouseCursor::UpDownResizeCursor
                   : act == Act::autoLane  ? juce::MouseCursor::CopyingCursor
                   : act == Act::autoPoint ? juce::MouseCursor::DraggingHandCursor
                                           : juce::MouseCursor::NormalCursor);
}

void TimelineBody::mouseDown(const juce::MouseEvent& e)
{
    if (view_.overlayOpen()) {
        view_.closeOverlay();
    }
    dragging_ = false;
    if (e.getNumberOfClicks() < 2) {
        pointCreated_ = false;
    }
    view_.dropAutoPoint();  // o Delete só apaga o ponto enquanto ele for o último clicado
    // botão direito em qualquer ponto do cabeçalho (faixa ou grupo) abre o menu dela
    if (e.mods.isPopupMenu() && e.position.x >= view_.headerX()) {
        for (std::size_t index = 0; index < view_.rows().size(); ++index) {
            const auto& row = view_.rows()[index];
            const float top = view_.rowTop(index);
            if (!row.removing && e.position.y >= top && e.position.y < top + row.shown) {
                view_.openMenu(row.id);
                return;
            }
        }
    }
    const auto* hit = hitAt(e.position, e.mods.isPopupMenu());
    if (hit == nullptr) {
        // vazio de uma faixa: marca o ponto
        for (std::size_t index = 0; index < view_.rows().size(); ++index) {
            const auto& lane = view_.rows()[index];
            const float top = view_.rowTop(index);
            if (lane.type == TimelineView::RowType::track && !lane.removing && e.position.x < view_.headerX()
                && e.position.y >= top && e.position.y < top + lane.shown) {
                view_.clickLane(lane.id, view_.barsAtX(e.position.x), e.mods.isPopupMenu());
                return;
            }
        }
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
            // botão direito num dos marcados mantém a marcação
            const auto marked = view_.clipSelection();
            if (!e.mods.isPopupMenu() || std::find(marked.begin(), marked.end(), found.clip) == marked.end()) {
                view_.selectClip(found.clip);
            }
            if (e.mods.isPopupMenu()) {
                view_.openContextMenu(view_.clipSelection().size() > 1 ? edit::MenuCase::clips : edit::MenuCase::clip, found.clip,
                                      view_.getMouseXYRelative());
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
        case Act::loading:
            view_.selectRow(id, {});
            if (view_.onShowChain) {
                view_.onShowChain(id);
            }
            break;
        case Act::colour: view_.openOverlay(TimelineView::Overlay::colourTrack, id); break;
        case Act::icon: view_.openOverlay(TimelineView::Overlay::iconTrack, id); break;
        case Act::timbre: view_.openOverlay(TimelineView::Overlay::timbreMenu, id); break;
        case Act::autoTarget: view_.openOverlay(TimelineView::Overlay::autoMenu, id); break;
        case Act::autoPoint:
            view_.selectAutoPoint(id, found.index);
            startAutoDrag(id, found.index, e.position, false);
            break;
        case Act::autoLane: {
            // clique na linha: cria o ponto onde clicou e já o arrasta
            const int index = view_.indexOfRow(id);
            if (index < 0 || !row->autoTarget) {
                break;
            }
            const auto target = *row->autoTarget;
            const double beats = lane::snapBeats(view_.barsAtX(e.position.x) * kBeatsPerBar);
            const double value = lane::valueAt(e.position.y, view_.rowTop(static_cast<std::size_t>(index)), row->shown);
            if (const int added = view_.addAutoPoint(id, target, beats, value); added >= 0) {
                pointCreated_ = true;
                view_.selectAutoPoint(id, added);
                startAutoDrag(id, added, e.position, true);
            }
            break;
        }
        case Act::name:
            view_.selectRow(id, e.mods);
            begin(Act::name, 0.0);
            break;
        case Act::fader: begin(Act::fader, row->gainDb); break;
        case Act::gain: begin(Act::gain, row->gainDb); break;
        case Act::pan: begin(Act::pan, row->pan); break;
        case Act::resize: begin(Act::resize, row->full); break;
        default: break;
    }
}

void TimelineBody::startAutoDrag(Id track, int index, juce::Point<float> at, bool created)
{
    dragging_ = true;
    dragAct_ = Act::autoPoint;
    dragRow_ = track;
    dragStart_ = at;
    dragAutoIndex_ = index;
    dragMoved_ = created;  // criar e arrastar é um desfazer só
    autoDragging_ = false;
    repaint();
}

void TimelineBody::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_) {
        return;
    }
    // O tremido do clique (e do duplo clique) não muda fader, dB nem pan.
    if (!dragMoved_ && (dragAct_ == Act::fader || dragAct_ == Act::gain || dragAct_ == Act::pan) && e.getDistanceFromDragStart() < 3) {
        return;
    }
    if (dragAct_ == Act::fader) {
        const auto* row = rowOf(dragRow_);
        if (row == nullptr) {
            return;
        }
        const double position = std::clamp((static_cast<double>(e.position.x) - view_.headerX() - faderLeft(*row)) / faderWidth(*row), 0.0, 1.0);
        const double db = position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
        if (view_.setGain(dragRow_, db, dragMoved_)) {
            dragMoved_ = true;
        }
    } else if (dragAct_ == Act::gain) {
        // caixa de dB: arrasto relativo (cima/direita sobe), na curva do fader
        const double delta = (e.position.x - dragStart_.x) + (dragStart_.y - e.position.y);
        const double position = std::clamp(std::pow(10.0, (dragStartValue_ - 6.0) / 40.0) + delta / 150.0, 0.0, 1.0);
        const double db = position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
        if (delta != 0.0 && view_.setGain(dragRow_, db, dragMoved_)) {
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
        // o tremido do clique não move o ponto
        autoDragging_ = autoDragging_ || e.position.getDistanceFrom(dragStart_) > 3.0f;
        if (!autoDragging_ || index < 0 || dragAutoIndex_ < 0 || lane == nullptr || !lane->autoTarget
            || dragAutoIndex_ >= static_cast<int>(lane->autoPoints.size())) {
            return;
        }
        const auto target = *lane->autoTarget;
        const auto& points = lane->autoPoints;
        const auto at = static_cast<std::size_t>(dragAutoIndex_);
        const double previous = at > 0 ? points[at - 1].at.value : 0.0;
        const double next = at + 1 < points.size() ? points[at + 1].at.value : std::numeric_limits<double>::max();
        const double beats = lane::snapBeats(view_.barsAtX(e.position.x) * kBeatsPerBar, previous, next);
        const double value = lane::valueAt(e.position.y, view_.rowTop(static_cast<std::size_t>(index)), lane->shown);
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
    if (dragAct_ == Act::autoPoint) {
        repaint();  // some o balão
        return;
    }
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
    if (hit->act == Act::clip && view_.onOpenEditor) {
        dragging_ = false;
        view_.onOpenEditor(hit->clip);
    } else if (hit->act == Act::autoPoint && !pointCreated_) {  // duplo clique apaga (não o ponto que acabou de nascer)
        dragging_ = false;
        view_.removeSelectedAutoPoint();
    } else if (hit->act == Act::name) {
        view_.beginRename(hit->row);
    } else if (hit->act == Act::fader || hit->act == Act::gain) {
        view_.setGain(hit->row, 0.0, false);
    } else if (hit->act == Act::pan) {
        view_.setPan(hit->row, 0.0, false);
    } else if (hit->act == Act::peak) {
        view_.resetAllPeaks();
    }
}
}  // namespace daw::ui
