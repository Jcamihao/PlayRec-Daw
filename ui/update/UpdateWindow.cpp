#include "ui/update/UpdateWindow.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Disc.h"
#include "ui/widgets/Icons.h"
#include "ui/widgets/Text.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
using update_window::Bar;
using update_window::Ring;

constexpr int kHeader = 32;
constexpr int kBanner = 176;
constexpr int kStripes = 18;
constexpr int kFooter = 57;
constexpr int kPad = 24;

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

float widthOf(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth(font, text);
}

float wrappedHeight(const juce::String& text, const juce::Font& font, float width)
{
    juce::AttributedString string;
    string.setLineSpacing(3.0f);
    string.append(text, font, juce::Colours::black);
    juce::TextLayout layout;
    layout.createLayout(string, width);
    return std::ceil(layout.getHeight());
}

Groove grooveOf(Ring ring)
{
    switch (ring) {
    case Ring::full: return Groove::full;
    case Ring::part: return Groove::part;
    case Ring::spin: return Groove::spin;
    case Ring::fail: return Groove::fail;
    case Ring::empty: break;
    }
    return Groove::empty;
}
}  // namespace

class UpdateWindow::Button : public juce::Button {
public:
    enum class Style { key, primary, locked, close };

    Button(Style style, const juce::String& text) : juce::Button(text), style_(style)
    {
        setWantsKeyboardFocus(false);
        if (style != Style::locked) {
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }
    }

    int preferredWidth() const
    {
        return juce::roundToInt(widthOf(fonts::text(13.0f, 600), getName())) + (style_ == Style::key ? 28 : 36);
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto bounds = getLocalBounds().toFloat();
        if (style_ == Style::close) {
            if (over) {
                g.setColour(token("controle-hover"));
                g.fillRoundedRectangle(bounds, 2.0f);
            }
            drawIcon(g, Icon::close, bounds.withSizeKeepingCentre(10.0f, 10.0f), token("texto"));
            return;
        }
        if (style_ == Style::locked) {
            juce::Path edge, dashed;
            edge.addRoundedRectangle(bounds.reduced(0.5f), 2.0f);
            const float dashes[2]{4.0f, 3.0f};
            juce::PathStrokeType{1.0f}.createDashedStroke(dashed, edge, dashes, 2);
            g.setColour(token("texto-desabilitado"));
            g.fillPath(dashed);
        } else {
            const bool primary = style_ == Style::primary;
            g.setColour(token(primary ? (over ? "destaque-hover" : "destaque")
                                      : (down ? "controle-pressionado" : over ? "controle-hover" : "controle")));
            g.fillRoundedRectangle(bounds, 2.0f);
        }
        g.setColour(token(style_ == Style::primary ? "destaque-texto"
                          : style_ == Style::locked ? "texto-apoio"
                                                    : "texto"));
        g.setFont(fonts::text(13.0f, 600));
        g.drawText(getName(), bounds, juce::Justification::centred, false);
    }

private:
    Style style_;
};

// A lista de novidades, que rola.
class UpdateWindow::Notes : public juce::Component {
public:
    explicit Notes(std::vector<update_window::Note> notes) : notes_(std::move(notes)) {}

    void layout(int width)
    {
        heights_.clear();
        int y = 4;
        for (const auto& note : notes_) {
            const float space = static_cast<float>(width - 24 - (note.tag.empty() ? 0 : 74));
            heights_.push_back(static_cast<int>(wrappedHeight(utf(note.text), fonts::text(13.0f, 400), space)) + 14);
            y += heights_.back();
        }
        setSize(width, y + 4);
    }

    void paint(juce::Graphics& g) override
    {
        int y = 4;
        for (std::size_t i = 0; i < notes_.size() && i < heights_.size(); ++i) {
            const auto& note = notes_[i];
            const float x = note.tag.empty() ? 12.0f : 86.0f;
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::text(12.0f, 600));
            g.drawText(utf(note.tag), 12, y + 7, 62, 16, juce::Justification::topLeft, false);
            drawWrapped(g, utf(note.text), fonts::text(13.0f, 400), token("texto"),
                        {x, static_cast<float>(y + 7), static_cast<float>(getWidth()) - x - 12.0f, 400.0f}, 1.45f);
            y += heights_[i];
            if (i + 1 < notes_.size()) {
                g.setColour(token("borda-fina"));
                g.fillRect(12, y - 1, getWidth() - 24, 1);
            }
        }
    }

private:
    std::vector<update_window::Note> notes_;
    std::vector<int> heights_;
};

UpdateWindow::UpdateWindow()
{
    setWantsKeyboardFocus(true);
    close_ = std::make_unique<Button>(Button::Style::close, juce::String::fromUTF8("Fechar atualização"));
    close_->setTooltip("Fechar (Esc)");
    close_->onClick = [this] {
        if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(*close_);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(8);
    addChildComponent(viewport_);
}

UpdateWindow::~UpdateWindow()
{
    viewport_.setViewedComponent(nullptr, false);
}

void UpdateWindow::show(const std::string& installed, update_window::Screen screen)
{
    installed_ = installed;
    screen_ = std::move(screen);
    // Refeito a cada estado; o clique que chega aqui já terminou (a ação vem por callAsync).
    buttons_.clear();
    const auto add = [this](Button::Style style, const std::string& text) {
        if (text.empty()) {
            return;
        }
        auto button = std::make_unique<Button>(style, utf(text));
        if (style != Button::Style::locked) {
            button->onClick = [safe = juce::Component::SafePointer<UpdateWindow>{this}, text] {
                juce::MessageManager::callAsync([safe, text] {
                    if (safe != nullptr && safe->onPress) {
                        safe->onPress(text);
                    }
                });
            };
        }
        addAndMakeVisible(*button);
        buttons_.push_back(std::move(button));
    };
    add(Button::Style::key, screen_.left);
    add(Button::Style::key, screen_.middle);
    add(Button::Style::primary, screen_.primary);
    add(Button::Style::locked, screen_.locked);

    const int scroll = viewport_.getViewPositionY();
    viewport_.setViewedComponent(nullptr, false);
    notes_ = screen_.notes.empty() ? nullptr : std::make_unique<Notes>(screen_.notes);
    if (notes_ != nullptr) {
        viewport_.setViewedComponent(notes_.get(), false);
    }
    resized();
    viewport_.setViewPosition(0, scroll);

    const bool moving = screen_.bar == Bar::moving || screen_.ring == Ring::spin;
    if (moving && ThemeStore::instance().animationsEnabled()) {
        startTimerHz(30);
    } else {
        stopTimer();
        turn_ = 0.0f;
    }
    repaint();
}

void UpdateWindow::timerCallback()
{
    turn_ = std::fmod(turn_ + 1.0f / (30.0f * 1.8f), 1.0f);
    repaint();
}

bool UpdateWindow::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey) {
        return false;
    }
    if (onClose) {
        onClose();
    }
    return true;
}

void UpdateWindow::resized()
{
    close_->setBounds(getWidth() - 33, 3, 30, 26);
    int right = getWidth() - kPad;
    for (auto it = buttons_.rbegin(); it != buttons_.rend(); ++it) {
        const int width = (*it)->preferredWidth();
        (*it)->setBounds(right - width, getHeight() - kFooter + 12, width, 32);
        right -= width + 8;
    }

    // Corpo: título, texto, barra e motivo ocupam o que precisam; a lista fica com o resto.
    const float space = static_cast<float>(getWidth() - 2 * kPad);
    int y = kHeader + kBanner + kStripes + 18 + 30;
    y += static_cast<int>(wrappedHeight(utf(screen_.text), fonts::text(13.0f, 400), space)) + 14;
    if (screen_.bar != Bar::none) {
        y += 10 + 8 + 15 + 14;
    }
    if (!screen_.reason.empty()) {
        y += 40 + 14;
    }
    notesHead_ = {kPad, y, getWidth() - 2 * kPad, 16};
    const auto list = juce::Rectangle<int>{kPad, y + 24, getWidth() - 2 * kPad, getHeight() - kFooter - 16 - y - 24};
    viewport_.setVisible(notes_ != nullptr && list.getHeight() > 20);
    viewport_.setBounds(list.reduced(1));
    if (notes_ != nullptr) {
        notes_->layout(list.getWidth() - 10);
    }
}

void UpdateWindow::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const int w = getWidth();
    g.setColour(token("superficie"));
    g.fillRoundedRectangle(bounds, 4.0f);

    g.setColour(token("controle"));
    g.fillRect(0, 0, w, kHeader);
    g.setColour(token("texto"));
    g.setFont(fonts::title(15.0f));
    g.drawText(juce::String::fromUTF8("Atualização"), 12, 0, w - 60, kHeader, juce::Justification::centredLeft, false);

    g.setColour(token("fundo"));
    g.fillRect(0, kHeader, w, kBanner);
    paintMark(g, {24.0f, kHeader + 20.0f, 26.0f, 26.0f});
    const auto brand = fonts::title(18.0f);
    g.setFont(brand);
    g.setColour(token("marca"));
    g.drawText("PlayRec", 60, kHeader + 20, 200, 26, juce::Justification::centredLeft, false);
    g.setColour(token("texto-apoio"));
    g.drawText("DAW", 60 + juce::roundToInt(widthOf(brand, "PlayRec ")), kHeader + 20, 100, 26,
               juce::Justification::centredLeft, false);

    // Versões: a instalada pequena, a nova grande.
    const int bottom = kHeader + kBanner - 20;
    float x = 24.0f;
    const auto version = [&](const juce::String& label, const juce::String& number, float px, const char* labelInk,
                             const char* ink) {
        const auto font = fonts::display(px / 1.2f);
        const float width = std::max(widthOf(font, number), widthOf(fonts::text(12.0f, 600), label)) + 2.0f;
        g.setFont(fonts::text(12.0f, 600));
        g.setColour(token(labelInk));
        g.drawText(label, juce::Rectangle<float>{x, bottom - px - 22.0f, width, 15.0f}, juce::Justification::centredLeft, false);
        g.setFont(font);
        g.setColour(token(ink));
        g.drawText(number, juce::Rectangle<float>{x, bottom - px, width, px}, juce::Justification::centredLeft, false);
        x += width;
    };
    if (screen_.hasNew) {
        version("Instalada", utf(installed_), 30.0f, "texto-apoio", "texto-apoio");
        x += 16.0f;
        juce::Path arrow;
        arrow.startNewSubPath(x + 1.5f, bottom - 15.0f);
        arrow.lineTo(x + 23.5f, bottom - 15.0f);
        arrow.startNewSubPath(x + 17.0f, bottom - 21.0f);
        arrow.lineTo(x + 23.5f, bottom - 15.0f);
        arrow.lineTo(x + 17.0f, bottom - 9.0f);
        g.setColour(token("texto-apoio"));
        g.strokePath(arrow, juce::PathStrokeType{2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
        x += 42.0f;
    }
    version(screen_.hasNew ? "Nova" : "Instalada", utf(screen_.shownVersion), screen_.hasNew ? 66.0f : 58.0f, "texto",
            "visor-texto");
    const std::array<GrooveState, 4> grooves{{{grooveOf(screen_.ring), static_cast<float>(screen_.fraction)},
                                              {Groove::full}, {Groove::full}, {Groove::full}}};
    paintDisc(g, {w - 30.0f - 136.0f, kHeader + 20.0f, 136.0f, 136.0f}, grooves, turn_);

    const char* stripes[]{"faixa-1", "faixa-2", "gravacao", "faixa-5"};
    for (int i = 0; i < 4; ++i) {
        g.setColour(token(stripes[i]));
        g.fillRect(0, kHeader + kBanner + i * 5, w, 3);
    }

    const float space = static_cast<float>(w - 2 * kPad);
    float y = kHeader + kBanner + kStripes + 18.0f;
    g.setColour(token("texto"));
    g.setFont(fonts::title(20.0f));
    g.drawText(utf(screen_.title), juce::Rectangle<float>{static_cast<float>(kPad), y, space, 24.0f},
               juce::Justification::centredLeft, true);
    y += 30.0f;
    const auto body = fonts::text(13.0f, 400);
    drawWrapped(g, utf(screen_.text), body, token("texto-apoio"), {static_cast<float>(kPad), y, space, 200.0f}, 1.45f);
    y += wrappedHeight(utf(screen_.text), body, space) + 14.0f;

    if (screen_.bar != Bar::none) {
        const juce::Rectangle<float> groove{static_cast<float>(kPad), y, space, 10.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(groove, 2.0f);
        const auto inner = groove.reduced(1.0f);
        g.setColour(token("lampada"));
        if (screen_.bar == Bar::fraction) {
            g.fillRect(inner.withWidth(inner.getWidth() * static_cast<float>(screen_.fraction)));
        } else {
            // vai e vem de 30% da barra; parado com as animações desligadas
            const float at = 0.5f - 0.5f * std::cos(turn_ * juce::MathConstants<float>::twoPi);
            g.fillRect(inner.withWidth(inner.getWidth() * 0.3f).translated(inner.getWidth() * 0.7f * at, 0.0f));
        }
        g.setColour(token("borda"));
        g.drawRoundedRectangle(groove.reduced(0.5f), 2.0f, 1.0f);
        y += 18.0f;
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        const juce::Rectangle<float> labels{static_cast<float>(kPad), y, space, 15.0f};
        g.drawText(utf(screen_.barLeft), labels, juce::Justification::centredLeft, false);
        g.drawText(utf(screen_.barRight), labels, juce::Justification::centredRight, false);
        y += 29.0f;
    }
    if (!screen_.reason.empty()) {
        const juce::Rectangle<float> box{static_cast<float>(kPad), y, space, 40.0f};
        g.setColour(token("aviso-fundo"));
        g.fillRoundedRectangle(box, 2.0f);
        drawIcon(g, Icon::warning, {box.getX() + 12.0f, box.getCentreY() - 7.0f, 14.0f, 14.0f}, token("aviso"));
        g.setColour(token("texto"));
        g.setFont(fonts::text(13.0f, 500));
        g.drawText(utf(screen_.reason), box.withTrimmedLeft(36.0f), juce::Justification::centredLeft, true);
    }
    if (viewport_.isVisible()) {
        const auto head = notesHead_.toFloat();
        const auto title = utf(screen_.notesTitle);
        const auto count = juce::String(static_cast<int>(screen_.notes.size()))
                           + (screen_.notes.size() == 1 ? " item" : " itens");
        g.setFont(fonts::text(13.0f, 700));
        g.setColour(token("texto"));
        g.drawText(title, head, juce::Justification::centredLeft, false);
        const float from = head.getX() + widthOf(fonts::text(13.0f, 700), title) + 10.0f;
        g.setFont(fonts::text(12.0f, 400));
        g.setColour(token("texto-apoio"));
        g.drawText(count, head, juce::Justification::centredRight, false);
        g.setColour(token("borda"));
        g.fillRect(juce::Rectangle<float>{from, head.getCentreY(),
                                          head.getRight() - widthOf(fonts::text(12.0f, 400), count) - 10.0f - from, 1.0f});
        const auto list = viewport_.getBounds().expanded(1).toFloat();
        g.setColour(token("campo"));
        g.fillRoundedRectangle(list, 2.0f);
        g.setColour(token("borda"));
        g.drawRoundedRectangle(list.reduced(0.5f), 2.0f, 1.0f);
    }

    const int foot = getHeight() - kFooter;
    g.setColour(token("superficie-2"));
    g.fillRect(0, foot, w, kFooter);
    g.setColour(token("borda"));
    g.fillRect(0, foot, w, 1);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    g.drawText(utf(screen_.footer), kPad, foot, 200, kFooter, juce::Justification::centredLeft, true);
    g.setColour(token("texto-apoio"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);
}
}  // namespace daw::ui
