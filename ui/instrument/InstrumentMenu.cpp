#include "ui/instrument/InstrumentMenu.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kWidth = 282;
constexpr int kMaxHeight = 424;
constexpr int kPad = 5;
constexpr int kHeaderH = 28;
constexpr int kSearchH = 37;  // margem 4, caixa 30, margem 3
constexpr int kGroupH = 25;
constexpr int kRowH = 28;
constexpr int kActionH = 30;
constexpr int kSeparatorH = 9;
constexpr int kEmptyH = 144;

juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }

void cross(juce::Graphics& g, juce::Rectangle<float> box)
{
    g.setColour(token("texto"));
    g.drawLine({box.getTopLeft(), box.getBottomRight()}, 1.6f);
    g.drawLine({box.getTopRight(), box.getBottomLeft()}, 1.6f);
}
}  // namespace

InstrumentMenu::InstrumentMenu(juce::String track, std::vector<PluginDesc> plugins, TrackInstrument current,
                               const juce::String& query)
    : track_(std::move(track)), plugins_(std::move(plugins)), current_(std::move(current))
{
    search_.setFont(fonts::text(13.0f, 500));
    search_.setTextToShowWhenEmpty("Buscar instrumento", token("texto-apoio"));
    search_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::textColourId, token("texto"));
    search_.setText(query, false);
    search_.addListener(this);
    addAndMakeVisible(search_);
    rebuild();
}

void InstrumentMenu::showOver(juce::Component& parent, juce::Point<int> anchor)
{
    anchor_ = anchor;
    setBounds(parent.getLocalBounds());
    parent.addAndMakeVisible(this);
    toFront(true);
    resized();
    if (search_.isShowing()) {
        search_.grabKeyboardFocus();
    }
}

void InstrumentMenu::rebuild()
{
    rows_.clear();
    actions_.clear();
    scroll_ = 0;
    hover_ = -1;
    const auto query = search_.getText().toStdString();
    for (const auto& group : instrumentGroups(plugins_, query)) {
        rows_.push_back({Kind::group, utf8(group.title), {}});
        for (const auto& item : group.items) {
            rows_.push_back({Kind::item, utf8(item.name), item});
        }
    }
    if (current_.source != InstrumentSource::none && search_.getText().trim().isEmpty()) {
        if (current_.source == InstrumentSource::vst && !current_.missing) {
            actions_.push_back({Kind::window, "Abrir a janela de " + utf8(current_.name), {}});
        }
        actions_.push_back({Kind::remove, "Tirar o instrumento", {}});
    }
    resized();
    repaint();
}

juce::Rectangle<int> InstrumentMenu::panelBounds() const
{
    int content = 0;
    for (const auto& row : rows_) {
        content += row.kind == Kind::group ? kGroupH : kRowH;
    }
    content = rows_.empty() ? kEmptyH : content;
    const int footer = actions_.empty() ? 0 : kSeparatorH + kActionH * static_cast<int>(actions_.size());
    const int height = std::min(kMaxHeight, kPad * 2 + 2 + kHeaderH + kSearchH + content + footer);
    // como no desenho: 290 px livres à direita, abaixo do título e sem passar do fim
    const int x = std::max(4, std::min(anchor_.x, getWidth() - 290));
    const int y = std::max(58, std::min(anchor_.y, getHeight() - kMaxHeight - 32));
    return {x, std::max(4, std::min(y, getHeight() - height - 4)), kWidth, height};
}

juce::Rectangle<int> InstrumentMenu::closeBounds() const
{
    const auto panel = panelBounds();
    return {panel.getRight() - kPad - 1 - 27, panel.getY() + kPad + 1 + 2, 24, 24};
}

juce::Rectangle<int> InstrumentMenu::listBounds() const
{
    auto area = panelBounds().reduced(kPad + 1);
    area.removeFromTop(kHeaderH + kSearchH);
    if (!actions_.empty()) {
        area.removeFromBottom(kSeparatorH + kActionH * static_cast<int>(actions_.size()));
    }
    return area;
}

juce::Rectangle<int> InstrumentMenu::rowBounds(int index) const
{
    const auto list = listBounds();
    if (index >= static_cast<int>(rows_.size())) {
        const int action = index - static_cast<int>(rows_.size());
        return {list.getX(), list.getBottom() + kSeparatorH + action * kActionH, list.getWidth(), kActionH};
    }
    int y = list.getY() - scroll_;
    for (int i = 0; i < index; ++i) {
        y += rows_[static_cast<std::size_t>(i)].kind == Kind::group ? kGroupH : kRowH;
    }
    return {list.getX(), y, list.getWidth(), rows_[static_cast<std::size_t>(index)].kind == Kind::group ? kGroupH : kRowH};
}

int InstrumentMenu::rowAt(juce::Point<int> at) const
{
    const int total = static_cast<int>(rows_.size() + actions_.size());
    for (int i = 0; i < total; ++i) {
        const bool inList = i < static_cast<int>(rows_.size());
        if (rowBounds(i).contains(at) && (!inList || listBounds().contains(at)) &&
            (!inList || rows_[static_cast<std::size_t>(i)].kind != Kind::group)) {
            return i;
        }
    }
    return -1;
}

juce::Rectangle<int> InstrumentMenu::clearBounds() const
{
    const auto list = listBounds();
    return {list.getCentreX() - 34, list.getY() + 70, 68, 28};
}

void InstrumentMenu::resized()
{
    const auto panel = panelBounds().reduced(kPad + 1);
    search_.setBounds(panel.getX() + 3 + 27, panel.getY() + kHeaderH + 4 + 3, panel.getWidth() - 6 - 27 - 26, 24);
}

void InstrumentMenu::paint(juce::Graphics& g)
{
    const auto panel = panelBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(panel, 3.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(panel.reduced(0.5f), 3.0f, 1.0f);
    const auto inner = panel.reduced(static_cast<float>(kPad + 1));

    draw::drawText(g, "Instrumento de " + track_, inner.withHeight(kHeaderH).withTrimmedLeft(8.0f).withTrimmedRight(32.0f),
                   fonts::text(13.0f, 700), token("texto"), juce::Justification::centredLeft);
    cross(g, closeBounds().toFloat().withSizeKeepingCentre(7.0f, 7.0f));

    const juce::Rectangle<float> box{inner.getX() + 3.0f, inner.getY() + kHeaderH + 4.0f, inner.getWidth() - 6.0f, 30.0f};
    g.setColour(token("campo"));
    g.fillRect(box);
    g.setColour(token("controle-ativo"));
    g.drawRect(box, 1.0f);
    draw::drawSvg(g, {box.getX() + 9.0f, box.getCentreY() - 6.5f, 13.0f, 13.0f}, 16.0f, 16.0f,
                  draw::kStroke + draw::strokeWidth(1.7f),
                  "<path d=\"M7 2.5a4.5 4.5 0 1 0 0 9 4.5 4.5 0 1 0 0-9M10.5 10.5 14 14\"/>", token("texto-apoio"));
    if (search_.getText().isNotEmpty()) {
        cross(g, {box.getRight() - 17.0f, box.getCentreY() - 3.5f, 7.0f, 7.0f});
    }

    const auto list = listBounds();
    if (rows_.empty()) {
        g.setColour(token("texto"));
        g.setFont(fonts::text(14.0f, 600));
        g.drawFittedText(juce::String::fromUTF8("Nenhum instrumento com \xe2\x80\x9c") + search_.getText() +
                             juce::String::fromUTF8("\xe2\x80\x9d"),
                         list.withTrimmedTop(40).withHeight(20).reduced(14, 0), juce::Justification::centred, 1, 0.8f);
        g.setColour(token("controle"));
        g.fillRect(clearBounds());
        draw::drawText(g, "Limpar", clearBounds().toFloat(), fonts::text(12.0f, 600), token("texto"),
                       juce::Justification::centred);
    }

    const bool searching = search_.getText().trim().isNotEmpty();
    const bool anyOn = std::any_of(rows_.begin(), rows_.end(), [this](const Row& row) {
        return row.kind == Kind::item && sameInstrument(row.choice, current_);
    });
    bool first = true;
    {
        juce::Graphics::ScopedSaveState state{g};
        g.reduceClipRegion(list);
        for (int i = 0; i < static_cast<int>(rows_.size()); ++i) {
            const auto& row = rows_[static_cast<std::size_t>(i)];
            const auto area = rowBounds(i).toFloat();
            if (row.kind == Kind::group) {
                draw::drawText(g, row.title, area.withTrimmedLeft(8.0f), fonts::text(12.0f, 600), token("texto-apoio"),
                               juce::Justification::centredLeft);
                continue;
            }
            const bool on = sameInstrument(row.choice, current_);
            if (on || i == hover_ || (searching && first && !anyOn)) {
                g.setColour(token("controle-ativo"));
                g.fillRoundedRectangle(area, 2.0f);
            }
            first = false;
            if (on) {
                draw::drawSvg(g, {area.getX() + 9.5f, area.getCentreY() - 5.0f, 12.0f, 10.0f}, 12.0f, 10.0f,
                              draw::kStroke + draw::strokeWidth(2.0f), "<path d=\"M1.5 5.5 4.5 8.5 10.5 1.5\"/>",
                              token("texto"));
            }
            draw::drawText(g, row.title, area.withTrimmedLeft(31.0f).withTrimmedRight(110.0f),
                           fonts::text(13.0f, on ? 600 : 500), token("texto"), juce::Justification::centredLeft);
            draw::drawText(g, utf8(instrumentType(row.choice.source)), area.withTrimmedRight(9.0f), fonts::text(12.0f, 400),
                           token(on ? "texto" : "texto-apoio"), juce::Justification::centredRight);
        }
    }

    if (!actions_.empty()) {
        g.setColour(token("borda"));
        g.fillRect(list.getX() + 6, list.getBottom() + 4, list.getWidth() - 12, 1);
        for (int i = 0; i < static_cast<int>(actions_.size()); ++i) {
            const int index = static_cast<int>(rows_.size()) + i;
            const auto area = rowBounds(index).toFloat();
            if (index == hover_) {
                g.setColour(token("controle-ativo"));
                g.fillRoundedRectangle(area, 2.0f);
            }
            draw::drawText(g, actions_[static_cast<std::size_t>(i)].title, area.withTrimmedLeft(31.0f).withTrimmedRight(9.0f),
                           fonts::text(13.0f, 500), token("texto"), juce::Justification::centredLeft);
        }
    }
}

void InstrumentMenu::pick(const Row& row)
{
    if (row.kind == Kind::window) {
        if (onOpenWindow) {
            onOpenWindow();
        }
    } else if (row.kind == Kind::item && sameInstrument(row.choice, current_)) {
        if (onDismiss) {
            onDismiss();
        }
    } else if (onPick) {
        onPick(row.kind == Kind::remove ? InstrumentChoice{} : row.choice);
    }
}

void InstrumentMenu::textEditorReturnKeyPressed(juce::TextEditor&)
{
    if (search_.getText().trim().isEmpty()) {
        return;
    }
    const auto first = std::find_if(rows_.begin(), rows_.end(), [](const Row& row) { return row.kind == Kind::item; });
    if (first != rows_.end()) {
        pick(Row{*first});
    }
}

void InstrumentMenu::textEditorEscapeKeyPressed(juce::TextEditor&)
{
    if (onDismiss) {
        onDismiss();
    }
}

void InstrumentMenu::mouseMove(const juce::MouseEvent& e)
{
    if (const int hover = rowAt(e.getPosition()); hover != hover_) {
        hover_ = hover;
        repaint();
    }
}

void InstrumentMenu::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void InstrumentMenu::mouseDown(const juce::MouseEvent& e)
{
    const bool outside = !panelBounds().contains(e.getPosition());
    if ((outside || closeBounds().contains(e.getPosition())) && onDismiss) {
        onDismiss();
    }
}

void InstrumentMenu::mouseUp(const juce::MouseEvent& e)
{
    const auto at = e.getPosition();
    const juce::Rectangle<int> clearSearch{search_.getRight(), search_.getY(), 26, search_.getHeight()};
    if (search_.getText().isNotEmpty() && (clearSearch.contains(at) || (rows_.empty() && clearBounds().contains(at)))) {
        search_.setText({}, false);
        rebuild();
        return;
    }
    const int index = rowAt(at);
    if (index < 0) {
        return;
    }
    const int listed = static_cast<int>(rows_.size());
    pick(index < listed ? rows_[static_cast<std::size_t>(index)] : actions_[static_cast<std::size_t>(index - listed)]);
}

void InstrumentMenu::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    int content = 0;
    for (const auto& row : rows_) {
        content += row.kind == Kind::group ? kGroupH : kRowH;
    }
    scroll_ = std::clamp(scroll_ - juce::roundToInt(wheel.deltaY * 120.0f), 0, std::max(0, content - listBounds().getHeight()));
    repaint();
}

bool InstrumentMenu::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && onDismiss) {
        onDismiss();
        return true;
    }
    return false;
}
}  // namespace daw::ui
