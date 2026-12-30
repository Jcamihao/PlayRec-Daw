#include "ui/instrument/InstrumentCard.h"

#include "ui/instrument/SwapIcon.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
namespace {
constexpr float kHeader = 27.0f;

juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }

void button(juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text, bool strong)
{
    g.setColour(token(strong ? "destaque" : "controle"));
    g.fillRoundedRectangle(area, 2.0f);
    draw::drawText(g, text, area, fonts::text(13.0f, 600), token(strong ? "destaque-texto" : "texto"),
                   juce::Justification::centred);
}

void warningTriangle(juce::Graphics& g, juce::Rectangle<float> box)
{
    draw::drawSvg(g, box, 14.0f, 14.0f, draw::kStroke + draw::strokeWidth(1.6f),
                  "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v.1\"/>", token("aviso"));
}
}  // namespace

InstrumentCard::InstrumentCard(Mode mode, TrackInstrument current, InstrumentLoad load, double now)
    : mode_(mode), current_(std::move(current)), load_(std::move(load)), now_(now)
{
}

juce::String InstrumentCard::title() const
{
    return utf8(mode_ == Mode::load ? load_.next.name : current_.name);
}

juce::Rectangle<float> InstrumentCard::openArea() const
{
    return {static_cast<float>(getWidth()) - 52.0f, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentCard::menuArea() const
{
    return {static_cast<float>(getWidth()) - 26.0f, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentCard::swapArea() const
{
    const float right = static_cast<float>(getWidth()) - (mode_ == Mode::vst ? 78.0f : 26.0f);
    return {right, 3.0f, 22.0f, 21.0f};
}

juce::Rectangle<float> InstrumentCard::quickArea(int index) const
{
    const float top = kHeader + (static_cast<float>(getHeight()) - kHeader - 170.0f) * 0.5f + 48.0f;
    return {15.0f, top + static_cast<float>(index) * 44.0f, static_cast<float>(getWidth()) - 30.0f, 34.0f};
}

juce::Rectangle<float> InstrumentCard::loadButton(int index) const
{
    const float full = static_cast<float>(getWidth()) - 30.0f;
    const float y = static_cast<float>(getHeight()) - 52.0f;
    if (!load_.failed) {
        return {15.0f, y, full, 34.0f};
    }
    const float half = (full - 6.0f) * 0.5f;
    return {15.0f + static_cast<float>(index) * (half + 6.0f), y, half, 34.0f};
}

void InstrumentCard::paintKeyboard(juce::Graphics& g) const
{
    const juce::Rectangle<float> visor{4.0f, kHeader + 2.0f, static_cast<float>(getWidth()) - 8.0f,
                                       static_cast<float>(getHeight()) - kHeader - 6.0f};
    g.setColour(token("visor"));
    g.fillRect(visor);
    draw::drawText(g, "Notas tocando", {13.0f, visor.getY() + 7.0f, 160.0f, 14.0f}, fonts::text(11.0f, 400),
                   token("texto-apoio"), juce::Justification::centredLeft);
    // ponytail: o motor não informa as notas de um VST; o teclado fica sem teclas acesas.
    draw::drawText(g, juce::String::fromUTF8("Em sil\xc3\xaancio"), {13.0f, visor.getY() + 50.0f, 220.0f, 32.0f},
                   fonts::display(22.0f), token("texto-apoio"), juce::Justification::centredLeft);
    const juce::Rectangle<float> keys{13.0f, visor.getBottom() - 92.0f, static_cast<float>(getWidth()) - 26.0f, 83.0f};
    constexpr int kWhites = 14;
    const float width = keys.getWidth() / static_cast<float>(kWhites);
    g.setColour(token("tecla-branca"));
    for (int i = 0; i < kWhites; ++i) {
        g.fillRoundedRectangle(keys.getX() + static_cast<float>(i) * width, keys.getY(), width - 1.0f, keys.getHeight(), 1.5f);
    }
    g.setColour(token("tecla-preta"));
    for (int i = 0; i < kWhites - 1; ++i) {
        const int step = i % 7;
        if (step != 2 && step != 6) {
            g.fillRoundedRectangle(keys.getX() + static_cast<float>(i + 1) * width - 5.5f, keys.getY(), 11.0f, 51.0f, 1.5f);
        }
    }
}

void InstrumentCard::paintEmpty(juce::Graphics& g) const
{
    const float top = kHeader + (static_cast<float>(getHeight()) - kHeader - 170.0f) * 0.5f;
    const float width = static_cast<float>(getWidth()) - 30.0f;
    draw::drawText(g, "Sem instrumento", {15.0f, top, width, 17.0f}, fonts::text(14.0f, 700), token("texto"),
                   juce::Justification::centredLeft);
    draw::drawText(g, juce::String::fromUTF8("As notas rodam, mas a faixa n\xc3\xa3o faz som."), {15.0f, top + 21.0f, width, 17.0f},
                   fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    const std::pair<const char*, const char*> quick[] = {{"Sampler SFZ", "Piano e amostras"}, {"Drum rack", "16 pads"}};
    for (int i = 0; i < 2; ++i) {
        const auto area = quickArea(i);
        g.setColour(token("controle"));
        g.fillRoundedRectangle(area, 2.0f);
        draw::drawText(g, quick[i].first, area.reduced(11.0f, 0.0f), fonts::text(13.0f, 600), token("texto"),
                       juce::Justification::centredLeft);
        draw::drawText(g, quick[i].second, area.reduced(11.0f, 0.0f), fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredRight);
    }
    button(g, quickArea(2), "Escolher instrumento", true);
}

void InstrumentCard::paintLoad(juce::Graphics& g) const
{
    const float width = static_cast<float>(getWidth()) - 30.0f;
    float y = kHeader + 20.0f;
    const juce::Rectangle<float> glyph{15.0f, y + 1.0f, load_.failed ? 14.0f : 16.0f, load_.failed ? 14.0f : 16.0f};
    if (load_.failed) {
        warningTriangle(g, glyph);
    } else {
        // parado: a abertura do VST ocupa a thread de interface
        draw::drawSvg(g, glyph, 24.0f, 24.0f, draw::kStroke + draw::strokeWidth(2.6f),
                      "<path d=\"M12 3.5a8.5 8.5 0 1 1-8.5 8.5\"/>", token("texto"));
    }
    draw::drawText(g, utf8(load_.title()), {glyph.getRight() + 9.0f, y, width - 25.0f, 18.0f}, fonts::text(14.0f, 700),
                   token("texto"), juce::Justification::centredLeft);
    y += 29.0f;
    if (!load_.failed) {
        g.setColour(token("campo"));
        g.fillRoundedRectangle(15.0f, y, width, 4.0f, 2.0f);
        g.setColour(token("lampada"));
        g.fillRoundedRectangle(15.0f + width * 0.32f, y, width * 0.3f, 4.0f, 2.0f);
        y += 15.0f;
    }
    g.setColour(token(load_.failed ? "texto" : "texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    g.drawFittedText(utf8(load_.detail(now_)), juce::Rectangle<float>{15.0f, y, width, 52.0f}.toNearestInt(),
                     juce::Justification::topLeft, 3, 1.0f);
    if (load_.failed) {
        button(g, loadButton(0), "Escolher outro", false);
        button(g, loadButton(1), "Tentar de novo", true);
    } else {
        button(g, loadButton(0), "Cancelar", false);
    }
}

void InstrumentCard::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const bool failed = mode_ == Mode::load && load_.failed;
    g.setColour(token(failed ? "aviso-fundo" : mode_ == Mode::vst ? "visor" : "superficie-2"));
    g.fillRect(bounds);
    g.setColour(token("controle-ativo"));
    g.fillRect(bounds.withHeight(kHeader));
    g.setColour(token("lampada"));
    g.fillEllipse(8.0f, 7.5f, 12.0f, 12.0f);
    draw::drawText(g, title(), {30.0f, 0.0f, swapArea().getX() - 34.0f, kHeader}, fonts::text(13.0f, 700), token("texto"),
                   juce::Justification::centredLeft);
    drawSwapIcon(g, swapArea(), token("texto"));
    if (mode_ == Mode::vst) {
        g.setColour(token("texto"));
        const auto icon = openArea().withSizeKeepingCentre(12.0f, 10.0f);
        g.drawRect(icon, 1.3f);
        g.fillRect(icon.withHeight(3.0f));
        draw::drawText(g, juce::String::fromUTF8("\xe2\x8b\xaf"), menuArea(), fonts::text(13.0f, 700), token("texto"),
                       juce::Justification::centred);
        paintKeyboard(g);
    } else if (mode_ == Mode::empty) {
        paintEmpty(g);
    } else {
        paintLoad(g);
    }
    g.setColour(token(failed ? "aviso" : "controle-ativo"));
    g.drawRect(bounds, 1.0f);
}

void InstrumentCard::mouseUp(const juce::MouseEvent& e)
{
    const auto p = e.position;
    const auto swap = [this](juce::Rectangle<float> from) {
        if (onSwap) {
            onSwap(from.getBottomLeft().toInt().translated(0, 3));
        }
    };
    if (swapArea().contains(p)) {
        swap(swapArea());
    } else if (mode_ == Mode::vst && openArea().contains(p) && onOpenWindow) {
        onOpenWindow();
    } else if (mode_ == Mode::vst && menuArea().contains(p)) {
        juce::PopupMenu menu;
        menu.addItem(juce::String{"Remover instrumento"}, [pick = onPick] {
            if (pick) {
                pick(InstrumentChoice{});
            }
        });
        menu.showMenuAsync(juce::PopupMenu::Options{}.withTargetScreenArea(localAreaToGlobal(menuArea().toNearestInt())));
    } else if (mode_ == Mode::empty) {
        for (int i = 0; i < 2; ++i) {
            if (quickArea(i).contains(p) && onPick) {
                onPick(builtInInstrument(i == 0 ? InstrumentSource::sfz : InstrumentSource::drumRack));
                return;
            }
        }
        if (quickArea(2).contains(p)) {
            swap(quickArea(2));
        }
    } else if (mode_ == Mode::load && loadButton(0).contains(p)) {
        if (load_.failed) {
            swap(loadButton(0));
        } else if (onCancel) {
            onCancel();
        }
    } else if (mode_ == Mode::load && load_.failed && loadButton(1).contains(p) && onRetry) {
        onRetry();
    }
}
}  // namespace daw::ui
