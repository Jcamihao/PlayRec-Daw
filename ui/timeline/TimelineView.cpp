#include "ui/timeline/TimelineView.h"

#include "core/Beats.h"
#include "core/GainDb.h"
#include "core/Pan.h"
#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include "core/ClipInfo.h"
#include "core/LevelInfo.h"
#include "core/TrackInfo.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace daw::ui {
namespace {
// Medidas do mockup (px lógicos, tema espaco; escala de texto 1).
constexpr float kBarH = 32.0f;        // régua
constexpr float kHeaderW = 340.0f;    // cabeçalhos das faixas e bloco dos botões
constexpr float kRowH = 95.0f;        // altura normal da faixa (linha)
constexpr float kRowInner = 94.0f;    // sem a borda de baixo
constexpr float kBars = 32.0f;        // compassos visíveis no mockup
constexpr float kColourW = 34.0f;
constexpr float kMeterColX = 290.0f;  // coluna do medidor: 50 px no fim do cabeçalho
constexpr float kMeterColW = 50.0f;
constexpr float kBeatsPerBar = 4.0f;

const juce::String kMinus = juce::String::fromUTF8("\xe2\x88\x92");
const juce::String kInfinity = juce::String::fromUTF8("\xe2\x88\x9e");
const juce::String kEllipsis = juce::String::fromUTF8("\xe2\x80\xa6");

juce::String fitEllipsis(const juce::String& text, const juce::Font& font, float maxWidth)
{
    if (font.getStringWidthFloat(text) <= maxWidth) {
        return text;
    }
    juce::String shown = text;
    while (shown.isNotEmpty() && font.getStringWidthFloat(shown + kEllipsis) > maxWidth) {
        shown = shown.dropLastCharacters(1);
    }
    return shown + kEllipsis;
}

void drawText(juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, const juce::Font& font,
              juce::Colour colour, juce::Justification justification)
{
    g.setFont(font);
    g.setColour(colour);
    g.drawText(fitEllipsis(text, font, area.getWidth()), area, justification, false);
}

// Número no formato do design: uma casa, vírgula, sinal de menos "−" e "−∞" para silêncio.
juce::String dbLabel(double db, bool plusSign = false)
{
    if (std::isinf(db) || db <= -100.0) {
        return kMinus + kInfinity;
    }
    const double rounded = std::round(db * 10.0) / 10.0;
    juce::String text = juce::String(std::fabs(rounded), 1).replace(".", ",");
    if (rounded < 0.0) {
        return kMinus + text;
    }
    return (plusSign && rounded > 0.0 ? juce::String{"+"} : juce::String{}) + text;
}

// Altura do medidor e do fader (em %) para um nível em dB: 0 dB fica em 70,8%, como no design.
double heightOfDb(double db)
{
    return db <= -100.0 ? 0.0 : std::pow(10.0, (db - 6.0) / 40.0) * 100.0;
}

double dbOfHeight(double percent)
{
    return percent <= 0.0 ? -100.0 : 40.0 * std::log10(percent / 100.0) + 6.0;
}

// Desenha um SVG do mockup (mesmo conteúdo de <path>) em uma caixa, esticado como no design.
void drawSvg(juce::Graphics& g, juce::Rectangle<float> box, float viewW, float viewH, const std::string& root,
             const std::string& inner, juce::Colour colour)
{
    const std::string hex = "#" + colour.toDisplayString(false).toStdString();
    std::string body = "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " + std::to_string(viewW) + " " +
                       std::to_string(viewH) + "\" " + root + ">" + inner + "</svg>";
    for (auto at = body.find("currentColor"); at != std::string::npos; at = body.find("currentColor", at)) {
        body.replace(at, 12, hex);
    }
    const auto xml = juce::XmlDocument::parse(juce::String{body});
    if (xml == nullptr) {
        return;
    }
    if (const auto drawable = juce::Drawable::createFromSVG(*xml)) {
        drawable->drawWithin(g, box, juce::RectanglePlacement::fillDestination, 1.0f);
    }
}

const char* kStroke = "fill=\"none\" stroke=\"currentColor\" stroke-linecap=\"round\" stroke-linejoin=\"round\"";

std::string strokeWidth(float width)
{
    return " stroke-width=\"" + juce::String(width, 2).toStdString() + "\"";
}

juce::Colour hexColour(const std::string& hex)
{
    const auto part = [&hex](std::size_t at) { return static_cast<juce::uint8>(std::stoi(hex.substr(at, 2), nullptr, 16)); };
    return juce::Colour{part(1), part(3), part(5)};
}

double relativeLuminance(juce::Colour colour)
{
    const auto linear = [](double value) { return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

TimelineView::Tint tintOfToken(const juce::String& prefix, int number)
{
    const auto name = prefix + "-" + juce::String(number);
    return TimelineView::Tint{token(name), token(name + "-texto"), token(name)};
}

// Cor escolhida pelo usuário: o texto escuro ou claro pela luminância, e contorno quando a cor é quase preta.
TimelineView::Tint tintOfHex(const std::string& hex)
{
    const auto colour = hexColour(hex);
    const bool dark = relativeLuminance(colour) < 0.12;
    return TimelineView::Tint{colour,
                              relativeLuminance(colour) > 0.179 ? token("cor-texto-escuro") : token("cor-texto-claro"),
                              dark ? token("cor-contorno") : colour};
}

ShapeKind shapeKindFor(const juce::String& trackName, bool midi)
{
    const auto name = trackName.toLowerCase();
    if (name.contains("bateria") || name.contains("drum")) {
        return ShapeKind::drum;
    }
    if (name.contains("voz") || name.contains("coro") || name.contains("vocal")) {
        return ShapeKind::voice;
    }
    if (midi) {
        if (name.contains("baixo") || name.contains("bass")) {
            return ShapeKind::bass;
        }
        if (name.contains("teclado") || name.contains("piano") || name.contains("keys")) {
            return ShapeKind::keys;
        }
        return ShapeKind::pad;
    }
    return ShapeKind::tone;
}

// Ícones de tipo da faixa (mesmos caminhos do mockup).
const char* kAudioIcon = "<path d=\"M1.5 6v0M4.7 3v6M8 1v10M11.3 3.5v5M14.5 6v0\"/>";
const char* kMidiIcon = "<path d=\"M2 2h5M8 6h6M3 10h6\"/>";
}  // namespace

// Corpo com faixas e clipes: rola na vertical dentro do painel. Desenha a grade, as faixas e o cursor.
class TimelineView::Body : public juce::Component {
public:
    using RowPaint = TimelineView::RowPaint;
    explicit Body(TimelineView& owner) : owner_(owner) {}

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    enum class Act { mute, solo, arm, fader, pan, peak };
    struct Hit {
        juce::Rectangle<float> area;
        Act act;
        std::size_t row;
    };

private:
    float areaWidth() const { return static_cast<float>(getWidth()) - kHeaderW; }
    float barX(double bars) const { return kHeaderW + static_cast<float>(bars) / kBars * areaWidth(); }
    void paintRow(juce::Graphics& g, const RowPaint& row, float y0, std::size_t index);
    const Hit* hitAt(juce::Point<float> at) const;

    TimelineView& owner_;
    std::vector<Hit> hits_;
    bool dragging_ = false;
    Act dragAct_ = Act::fader;
    std::size_t dragRow_ = 0;
    float dragStartY_ = 0.0f;
    double dragStartPan_ = 0.0;
};

TimelineView::TimelineView(Backend& backend) : backend_(backend), body_(std::make_unique<Body>(*this))
{
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);
}

TimelineView::~TimelineView()
{
    viewport_.setViewedComponent(nullptr, false);
}

void TimelineView::refresh()
{
    rows_.clear();
    const auto tracks = backend_.tracks().list();
    const auto clips = backend_.clips().list();
    const auto levels = backend_.levels().levels();
    if (tracks.ok()) {
        int number = 0;
        for (const auto& track : tracks.value()) {
            if (track.kind == TrackKind::group) {
                continue;  // grupos entram na fase seguinte do plano
            }
            RowPaint row;
            row.id = track.id;
            row.kind = track.kind;
            row.name = juce::String::fromUTF8(track.name.c_str());
            row.number = ++number;
            const int defaultIndex = (row.number - 1) % 8 + 1;
            if (track.colour) {
                row.tint = tintOfHex(track.colour->hex());
            } else {
                row.tint = tintOfToken("faixa", defaultIndex);
            }
            row.muted = track.mute;
            row.solo = track.solo;
            row.armed = track.armed;
            row.hasInput = track.input.has_value();
            if (track.input) {
                row.input = juce::String::fromUTF8(track.input->c_str());
            }
            row.gainDb = track.gain.value();
            row.pan = track.pan.value();
            for (const auto& level : levels) {
                if (level.track == track.id) {
                    row.level.levelDb = level.level.value();
                    row.level.peakDb = level.peak.value();
                }
            }
            if (clips.ok()) {
                std::vector<ClipInfo> mine;
                for (const auto& clip : clips.value()) {
                    if (clip.track == track.id) {
                        mine.push_back(clip);
                    }
                }
                std::sort(mine.begin(), mine.end(), [](const ClipInfo& a, const ClipInfo& b) { return a.start.value < b.start.value; });
                int index = 0;
                for (const auto& clip : mine) {
                    ClipPaint paint;
                    paint.startBars = clip.start.value / kBeatsPerBar;
                    paint.lengthBars = clip.length.value / kBeatsPerBar;
                    paint.name = juce::String::fromUTF8(clip.name.c_str());
                    paint.tint = clip.colour ? tintOfHex(clip.colour->hex()) : tintOfToken("clipe", defaultIndex);
                    paint.muted = track.mute;
                    const auto kind = shapeKindFor(row.name, track.kind == TrackKind::midi);
                    const auto seed = row.number * 10 + index;
                    if (track.kind == TrackKind::midi) {
                        const auto midiKind = kind == ShapeKind::bass ? ShapeKind::bass : kind == ShapeKind::keys ? ShapeKind::keys : ShapeKind::pad;
                        paint.shape = midiShape(midiKind, paint.lengthBars);
                    } else {
                        paint.shape = waveShape(kind, paint.lengthBars, seed);
                    }
                    row.clips.push_back(std::move(paint));
                    ++index;
                }
            }
            rows_.push_back(std::move(row));
        }
    }
    cursorBars_ = 0.0f;
    if (const auto beats = backend_.transport().beats(); beats.ok()) {
        cursorBars_ = static_cast<float>(std::max(0.0, beats.value().value) / kBeatsPerBar);
    }
    loopOn_ = false;
    if (const auto loop = backend_.transport().loop(); loop.ok()) {
        loopOn_ = loop.value().enabled;
        loopFrom_ = static_cast<float>(loop.value().from.value / kBeatsPerBar);
        loopTo_ = static_cast<float>(loop.value().to.value / kBeatsPerBar);
    }
    resized();
    repaint();
}

void TimelineView::addTrack()
{
    backend_.tracks().add(TrackKind::audio, {});
    refresh();
}

void TimelineView::paint(juce::Graphics& g)
{
    const float width = static_cast<float>(getWidth());
    const float areaWidth = width - kHeaderW;
    g.fillAll(token("fundo"));

    // barra da régua: fundo, botões e marcas
    g.setColour(token("superficie"));
    g.fillRect(0.0f, 0.0f, width, kBarH);
    g.setColour(token("borda"));
    g.fillRect(0.0f, kBarH - 1.0f, width, 1.0f);
    g.fillRect(kHeaderW - 1.0f, 0.0f, 1.0f, kBarH);

    const auto buttonFont = fonts::text(12.0f, 500);
    float x = 8.0f;
    for (const auto* label : {"+ Faixa", "Importar \xc3\xa1udio"}) {
        const auto text = juce::String::fromUTF8(label);
        const float w = buttonFont.getStringWidthFloat(text) + 18.0f;
        const auto area = juce::Rectangle<float>{x, 4.0f, w, 24.0f};
        if (addButton_.isEmpty()) {
            addButton_ = area;
        }
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(area, 3.0f);
        drawText(g, text, area, buttonFont, token("texto"), juce::Justification::centred);
        x += w + 6.0f;
    }

    // loop (barra branca no topo) e marcas
    if (loopOn_) {
        const float x0 = kHeaderW + loopFrom_ / kBars * areaWidth;
        const float x1 = kHeaderW + loopTo_ / kBars * areaWidth;
        g.setColour(token("destaque"));
        g.fillRoundedRectangle(juce::Rectangle<float>{x0, 0.0f, x1 - x0, 9.0f}, 2.0f);
    }
    g.setColour(token("texto-desabilitado"));
    for (int bar = 0; bar < 32; ++bar) {
        const float tick = kHeaderW + static_cast<float>(bar) / kBars * areaWidth;
        g.fillRect(tick, kBarH - 6.0f, 1.0f, 6.0f);
    }
    const auto rulerFont = fonts::number(15.0f, 500);
    for (int bar = 1; bar <= 31; bar += 2) {
        const float left = kHeaderW + static_cast<float>(bar - 1) / kBars * areaWidth + 5.0f;
        drawText(g, juce::String(bar), juce::Rectangle<float>{left, kBarH - 18.0f, 40.0f, 14.0f}, rulerFont,
                 token("texto-apoio"), juce::Justification::centredLeft);
    }
    const float cursorX = kHeaderW + cursorBars_ / kBars * areaWidth;
    juce::Path cursor;
    cursor.startNewSubPath(3.0f, 0.0f);
    cursor.lineTo(11.0f, 0.0f);
    cursor.quadraticTo(14.0f, 0.0f, 14.0f, 3.0f);
    cursor.lineTo(14.0f, 7.0f);
    cursor.lineTo(7.0f, 15.0f);
    cursor.lineTo(0.0f, 7.0f);
    cursor.lineTo(0.0f, 3.0f);
    cursor.quadraticTo(0.0f, 0.0f, 3.0f, 0.0f);
    cursor.closeSubPath();
    g.setColour(token("cursor"));
    g.fillPath(cursor, juce::AffineTransform::translation(cursorX - 7.0f, kBarH - 15.0f));
}

void TimelineView::resized()
{
    const auto area = getLocalBounds().withTrimmedTop(static_cast<int>(kBarH));
    viewport_.setBounds(area);
    const int rowsHeight = static_cast<int>(rows_.size() * kRowH);
    body_->setSize(viewport_.getMaximumVisibleWidth(), std::max(viewport_.getHeight(), rowsHeight));
}

void TimelineView::mouseDown(const juce::MouseEvent& e)
{
    // "+ Faixa" é o primeiro botão da barra; "Importar áudio" ainda não tem ação nesta fase.
    if (addButton_.contains(e.position)) {
        addTrack();
    }
}

void TimelineView::Body::paint(juce::Graphics& g)
{
    hits_.clear();
    const float width = static_cast<float>(getWidth());
    const float height = static_cast<float>(getHeight());
    g.fillAll(token("fundo"));

    if (owner_.loopOn()) {
        g.setColour(token("loop-fundo"));
        g.fillRect(barX(owner_.loopFromBars()), 0.0f, barX(owner_.loopToBars()) - barX(owner_.loopFromBars()), height);
    }
    g.setColour(token("grade"));
    for (int bar = 1; bar <= 31; ++bar) {
        if (bar % 4 != 0) {
            g.fillRect(barX(bar), 0.0f, 1.0f, height);
        }
    }
    g.setColour(token("grade-forte"));
    for (int bar = 4; bar <= 28; bar += 4) {
        g.fillRect(barX(bar), 0.0f, 1.0f, height);
    }

    const auto& rows = owner_.rows();
    for (std::size_t index = 0; index < rows.size(); ++index) {
        const float y0 = static_cast<float>(index) * kRowH;
        paintRow(g, rows[index], y0, index);
        g.setColour(token("borda-fina"));
        g.fillRect(0.0f, y0 + kRowInner, width, 1.0f);
    }

    g.setColour(token("cursor"));
    g.fillRect(barX(owner_.cursorBars()) - 1.0f, 0.0f, 2.0f, height);
}

void TimelineView::Body::paintRow(juce::Graphics& g, const RowPaint& row, float y0, std::size_t index)
{
    const auto colourFill = row.muted ? token("faixa-muda") : row.tint.bg;
    const auto ink = row.muted ? token("texto-inverso") : row.tint.ink;
    const auto fio = row.muted ? token("faixa-muda") : row.tint.fio;
    const auto medColour = row.muted ? token("faixa-muda") : row.tint.fio;
    const auto text = token("texto");
    const auto apoio = token("texto-apoio");
    const auto borda = token("borda");

    // cabeçalho: fundo, borda direita, coluna da cor com número e ícone
    g.setColour(row.armed ? token("gravacao-fundo") : token("superficie"));
    g.fillRect(0.0f, y0, kHeaderW, kRowInner);
    g.setColour(borda);
    g.fillRect(kHeaderW - 1.0f, y0, 1.0f, kRowInner);
    g.setColour(colourFill);
    g.fillRect(0.0f, y0, kColourW, kRowInner);
    g.setColour(fio);
    g.drawRect(juce::Rectangle<float>{0.0f, y0, kColourW, kRowInner}, 1.0f);
    drawText(g, juce::String(row.number), {0.0f, y0 + 28.4f, kColourW, 19.2f}, fonts::text(16.0f, 700), ink,
             juce::Justification::centred);
    const char* icon = row.kind == TrackKind::midi ? kMidiIcon : kAudioIcon;
    drawSvg(g, {9.0f, y0 + 53.6f, 16.0f, 12.0f}, 16.0f, 12.0f, kStroke + strokeWidth(1.6f), icon, ink);

    // linha 1: recolher, nome, entrada, menu
    drawSvg(g, {42.0f, y0 + 9.0f, 12.0f, 12.0f}, 16.0f, 16.0f, kStroke + strokeWidth(2.4f),
            "<path d=\"M13 5.5 8 10.5 3 5.5\"/>", apoio);
    drawText(g, row.name, {62.0f, y0 + 4.0f, 110.0f, 22.0f}, fonts::text(14.0f, 600), text,
             juce::Justification::centredLeft);
    const juce::Rectangle<float> entryArea{176.0f, y0 + 4.0f, 80.0f, 22.0f};
    g.setColour(token("campo"));
    g.fillRoundedRectangle(entryArea, 1.0f);
    g.setColour(borda);
    g.drawRoundedRectangle(entryArea.reduced(0.5f), 1.0f, 1.0f);
    drawText(g, row.hasInput ? row.input : juce::String::fromUTF8("Sem ent."), {183.0f, y0 + 4.0f, 52.0f, 22.0f},
             fonts::text(12.0f, 500), row.hasInput ? text : apoio, juce::Justification::centredLeft);
    drawSvg(g, {240.0f, y0 + 10.0f, 10.0f, 10.0f}, 10.0f, 10.0f, kStroke + strokeWidth(1.6f),
            "<path d=\"M2 3.5 5 6.5 8 3.5\"/>", apoio);
    g.setColour(token("controle"));
    g.fillRoundedRectangle(juce::Rectangle<float>{260.0f, y0 + 4.0f, 24.0f, 22.0f}, 2.0f);
    drawSvg(g, {265.0f, y0 + 13.0f, 14.0f, 4.0f}, 14.0f, 4.0f, "fill=\"currentColor\"",
            "<circle cx=\"2\" cy=\"2\" r=\"1.6\"/><circle cx=\"7\" cy=\"2\" r=\"1.6\"/><circle cx=\"12\" cy=\"2\" r=\"1.6\"/>", text);

    // linha 2: M, S, R, fader, dB, pan
    const float y2 = y0 + 30.0f;
    const auto mute = row.muted;
    g.setColour(mute ? token("mute") : token("controle"));
    g.fillRoundedRectangle(juce::Rectangle<float>{38.0f, y2, 24.0f, 22.0f}, 3.0f);
    drawText(g, "M", {38.0f, y2, 24.0f, 22.0f}, fonts::text(12.0f, 700), mute ? token("mute-texto") : text,
             juce::Justification::centred);
    hits_.push_back({{38.0f, y2, 24.0f, 22.0f}, Act::mute, index});

    g.setColour(row.solo ? token("ligado") : token("controle"));
    g.fillRoundedRectangle(juce::Rectangle<float>{66.0f, y2, 24.0f, 22.0f}, 3.0f);
    drawText(g, "S", {66.0f, y2, 24.0f, 22.0f}, fonts::text(12.0f, 700), row.solo ? token("ligado-texto") : text,
             juce::Justification::centred);
    hits_.push_back({{66.0f, y2, 24.0f, 22.0f}, Act::solo, index});

    g.setColour(row.armed ? token("gravacao") : token("controle"));
    g.fillRoundedRectangle(juce::Rectangle<float>{94.0f, y2, 24.0f, 22.0f}, 3.0f);
    drawSvg(g, {101.0f, y2 + 6.0f, 10.0f, 10.0f}, 10.0f, 10.0f, "fill=\"currentColor\"",
            "<circle cx=\"5\" cy=\"5\" r=\"4.5\"/>", row.armed ? token("gravacao-texto") : apoio);
    hits_.push_back({{94.0f, y2, 24.0f, 22.0f}, Act::arm, index});

    // fader: trilha, marca de 0 dB (70,8%), polegar sólido com linha de gravação
    const juce::Rectangle<float> slider{131.0f, y2, 65.0f, 22.0f};
    g.setColour(token("campo"));
    g.fillRect(131.0f, y2 + 9.0f, 65.0f, 4.0f);
    g.setColour(token("texto-desabilitado"));
    g.fillRect(131.0f + 0.708f * 65.0f - 0.5f, y2 + 4.0f, 1.0f, 14.0f);
    const float position = static_cast<float>(std::clamp(std::pow(10.0, (row.gainDb - 6.0) / 40.0), 0.0, 1.0));
    const float thumbX = 131.0f + position * 65.0f;
    g.setColour(token("fader"));
    g.fillRoundedRectangle(juce::Rectangle<float>{thumbX - 6.0f, y2 + 2.0f, 12.0f, 18.0f}, 1.0f);
    g.setColour(token("gravacao"));
    g.fillRect(thumbX - 6.0f + 5.0f, y2 + 2.0f, 2.0f, 18.0f);
    hits_.push_back({slider.expanded(0.0f, 0.0f), Act::fader, index});

    g.setColour(token("visor"));
    g.fillRoundedRectangle(juce::Rectangle<float>{206.0f, y2, 45.0f, 22.0f}, 2.0f);
    drawText(g, dbLabel(row.gainDb, true), {206.0f, y2, 45.0f, 22.0f}, fonts::number(16.0f, 500), token("visor-texto"),
             juce::Justification::centred);

    // pan: arco do centro até o valor, bolinha e ponteiro (mesma geometria do design, em 34 unidades)
    const double p = row.pan * 100.0;
    const float knobX = 258.0f;
    const float knobY = y2 - 2.0f;
    const float scale = 26.0f / 34.0f;
    const double angle = (p * 1.35 - 90.0) * juce::MathConstants<double>::pi / 180.0;
    g.saveState();
    g.addTransform(juce::AffineTransform::scale(scale).translated(knobX, knobY));
    if (p != 0.0) {
        const auto from = p > 0.0 ? -juce::MathConstants<float>::halfPi : static_cast<float>(angle);
        const auto to = p > 0.0 ? static_cast<float>(angle) : -juce::MathConstants<float>::halfPi;
        juce::Path arc;
        arc.addCentredArc(17.0f, 17.0f, 14.0f, 14.0f, 0.0f, from, to, true);
        g.setColour(medColour);
        g.strokePath(arc, juce::PathStrokeType{3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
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
    hits_.push_back({{knobX, knobY, 26.0f, 26.0f}, Act::pan, index});

    // linha 3: dispositivo e parâmetro de automação (sem backend: só aparência)
    const float y3 = y0 + 56.0f;
    for (const auto& [left, label] : {std::pair<float, const char*>{38.0f, "Mixer"}, {163.0f, "Sem automa\xc3\xa7\xc3\xa3o"}}) {
        const juce::Rectangle<float> box{left, y3, 121.0f, 22.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(box, 1.0f);
        g.setColour(borda);
        g.drawRoundedRectangle(box.reduced(0.5f), 1.0f, 1.0f);
        drawText(g, juce::String::fromUTF8(label), {left + 7.0f, y3, 93.0f, 22.0f}, fonts::text(12.0f, 500),
                 left < 100.0f ? text : apoio, juce::Justification::centredLeft);
        drawSvg(g, {left + 121.0f - 16.0f, y3 + 6.0f, 10.0f, 10.0f}, 10.0f, 10.0f, kStroke + strokeWidth(1.6f),
                "<path d=\"M2 3.5 5 6.5 8 3.5\"/>", apoio);
    }

    // medidor: pico (botão), duas colunas e nível atual
    const double peakHeight = heightOfDb(row.level.peakDb);
    const double levelHeight = heightOfDb(row.level.levelDb);
    const bool clip = peakHeight > 70.8;
    const juce::Rectangle<float> peakArea{kMeterColX, y0 + 4.0f, 45.0f, 20.0f};
    g.setColour(clip ? token("gravacao") : token("visor"));
    g.fillRoundedRectangle(peakArea, 1.0f);
    g.setColour(clip ? token("gravacao-texto") : borda);
    g.drawRoundedRectangle(peakArea.reduced(0.5f), 1.0f, 1.0f);
    drawText(g, dbLabel(row.level.peakDb), peakArea, fonts::number(15.0f, 500),
             clip ? token("gravacao-texto") : token("visor-texto"), juce::Justification::centred);
    hits_.push_back({peakArea, Act::peak, index});

    const float barTop = y0 + 33.0f;
    const float barHeight = 40.0f;
    const float barBottom = barTop + barHeight;
    for (const float columnX : {303.5f, 313.5f}) {
        g.setColour(clip ? token("medidor-pico") : token("medidor-fundo"));
        g.fillRoundedRectangle(juce::Rectangle<float>{columnX, y0 + 27.0f, 8.0f, 4.0f}, 1.0f);
        g.setColour(token("medidor-fundo"));
        g.fillRoundedRectangle(juce::Rectangle<float>{columnX, barTop, 8.0f, barHeight}, 1.0f);
        g.setColour(token("medidor"));
        g.fillRect(columnX, barBottom - 0.501f * barHeight, 8.0f, 0.501f * barHeight);
        g.setColour(token("medidor-alto"));
        g.fillRect(columnX, barBottom - 0.708f * barHeight, 8.0f, 0.207f * barHeight);
        g.setColour(token("medidor-pico"));
        g.fillRect(columnX, barTop, 8.0f, barBottom - 0.708f * barHeight - barTop);
        const float covered = barHeight * static_cast<float>(1.0 - std::clamp(levelHeight, 0.0, 100.0) / 100.0);
        g.setColour(token("medidor-fundo"));
        g.fillRect(columnX, barTop, 8.0f, covered);
        const float peakY = barBottom - static_cast<float>(std::min(97.0, peakHeight) / 100.0) * barHeight;
        if (peakHeight > 0.0) {
            g.setColour(text);
            g.fillRect(columnX, peakY - 3.0f, 8.0f, 3.0f);
        }
        g.setColour(token("medidor-fundo"));
        for (float d = 3.0f; d < barHeight; d += 5.0f) {
            g.fillRect(columnX, barBottom - d - 2.0f, 8.0f, 2.0f);
        }
    }
    drawText(g, dbLabel(row.level.levelDb), {kMeterColX, y0 + 76.0f, kMeterColW - 5.0f, 15.0f}, fonts::number(15.0f, 500),
             apoio, juce::Justification::centred);

    // clipes: caixa com borda, nome, linha e forma de onda ou de notas
    for (const auto& clipPaint : row.clips) {
        const float x0 = barX(clipPaint.startBars);
        const float x1 = barX(clipPaint.startBars + clipPaint.lengthBars) - 2.0f;
        const juce::Rectangle<float> box{x0, y0 + 4.0f, x1 - x0, 86.0f};
        const auto clipBg = clipPaint.muted ? token("clipe-mudo") : clipPaint.tint.bg;
        const auto clipInk = clipPaint.muted ? token("clipe-mudo-texto") : clipPaint.tint.ink;
        const auto clipEdge = clipPaint.muted ? token("clipe-mudo") : clipPaint.tint.fio;
        g.setColour(clipBg);
        g.fillRoundedRectangle(box, 3.0f);
        g.saveState();
        g.reduceClipRegion(box.toNearestInt());
        g.setColour(clipEdge);
        g.drawRoundedRectangle(box.reduced(1.0f), 3.0f, 2.0f);
        drawText(g, clipPaint.name, {x0 + 9.0f, y0 + 7.0f, box.getWidth() - 18.0f, 13.2f}, fonts::text(11.0f, 600),
                 clipInk, juce::Justification::centredLeft);
        g.fillRect(x0 + 2.0f, y0 + 20.2f, box.getWidth() - 4.0f, 1.0f);
        const juce::Rectangle<float> shapeArea{x0 + 2.0f, y0 + 22.2f, box.getWidth() - 4.0f, 61.8f};
        const auto transform = juce::AffineTransform::scale(shapeArea.getWidth() / clipPaint.shape.width,
                                                             shapeArea.getHeight() / 100.0f)
                                   .translated(shapeArea.getX(), shapeArea.getY());
        g.fillPath(clipPaint.shape.path, transform);
        g.restoreState();
    }
}

const TimelineView::Body::Hit* TimelineView::Body::hitAt(juce::Point<float> at) const
{
    for (const auto& hit : hits_) {
        if (hit.area.contains(at)) {
            return &hit;
        }
    }
    return nullptr;
}

void TimelineView::Body::mouseDown(const juce::MouseEvent& e)
{
    const auto* hit = hitAt(e.position);
    if (hit == nullptr) {
        return;
    }
    const auto& row = owner_.rows()[hit->row];
    auto& backend = owner_.backend();
    switch (hit->act) {
        case Act::mute: backend.mixer().setMute(row.id, !row.muted); break;
        case Act::solo: backend.mixer().setSolo(row.id, !row.solo); break;
        case Act::arm: backend.tracks().arm(row.id, !row.armed); break;
        case Act::peak: backend.levels().resetPeak(row.id); break;
        case Act::fader:
        case Act::pan:
            dragging_ = true;
            dragAct_ = hit->act;
            dragRow_ = hit->row;
            dragStartY_ = e.position.y;
            dragStartPan_ = row.pan;
            mouseDrag(e);
            return;
    }
    owner_.refresh();
}

void TimelineView::Body::mouseDrag(const juce::MouseEvent& e)
{
    if (!dragging_ || dragRow_ >= owner_.rows().size()) {
        return;
    }
    const auto& row = owner_.rows()[dragRow_];
    auto& backend = owner_.backend();
    if (dragAct_ == Act::fader) {
        const double position = std::clamp((e.position.x - 131.0f) / 65.0f, 0.0f, 1.0f);
        const double db = position <= 0.0 ? -100.0 : std::clamp(40.0 * std::log10(position) + 6.0, -100.0, 6.0);
        if (const auto gain = GainDb::from(db)) {
            backend.mixer().setGain(row.id, *gain);
        }
    } else {
        const double pan = std::clamp(dragStartPan_ + (dragStartY_ - e.position.y) / 100.0, -1.0, 1.0);
        if (const auto value = Pan::from(pan)) {
            backend.mixer().setPan(row.id, *value);
        }
    }
    owner_.refresh();
}

void TimelineView::Body::mouseUp(const juce::MouseEvent&)
{
    dragging_ = false;
}

void TimelineView::Body::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto* hit = hitAt(e.position);
    if (hit != nullptr && hit->act == Act::peak) {
        for (const auto& row : owner_.rows()) {
            owner_.backend().levels().resetPeak(row.id);
        }
        owner_.refresh();
    }
}
}  // namespace daw::ui
