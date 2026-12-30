#include "ui/timeline/TimelinePopups.h"

#include "core/TrackIcon.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TrackIconArt.h"

#include <algorithm>
#include <deque>
#include <iterator>
#include <string>

namespace daw::ui {
using namespace draw;

namespace {
std::deque<juce::Colour> gRecents;  // cores aplicadas nesta sessão (mais recente primeiro)

void remember(juce::Colour colour)
{
    gRecents.erase(std::remove_if(gRecents.begin(), gRecents.end(), [colour](const juce::Colour& c) { return c.getARGB() == colour.getARGB(); }),
                   gRecents.end());
    gRecents.push_front(colour);
    while (gRecents.size() > 6) {
        gRecents.pop_back();
    }
}
std::deque<std::string> gRecentIcons;  // ícones usados nesta sessão (mais recente primeiro)

void rememberIcon(const std::string& id)
{
    gRecentIcons.erase(std::remove(gRecentIcons.begin(), gRecentIcons.end(), id), gRecentIcons.end());
    gRecentIcons.push_front(id);
    while (gRecentIcons.size() > 8) {
        gRecentIcons.pop_back();
    }
}

// Célula de ícone: fundo e moldura quando marcada (ícone atual).
void paintIconCell(juce::Graphics& g, juce::Rectangle<float> area, const std::string& id, bool marked)
{
    if (marked) {
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle(area, 3.0f);
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(area.reduced(1.0f), 3.0f, 2.0f);
    }
    drawSvg(g, area.reduced(5.0f), 24.0f, 24.0f, kStroke + strokeWidth(1.6f), std::string{daw::ui::trackIconBody(id)}, token("texto"));
}

// Grade de ícones por categoria: 8 por linha, cabeçalho por categoria. Busca pelo nome ou pelo id
// (o id é ASCII: "violao" acha "Violão" sem acento).
class IconGrid : public juce::Component {
public:
    static constexpr float kStep = 33.0f;
    static constexpr float kCell = 29.0f;
    std::function<void(std::string)> onPick;

    void setFilter(const juce::String& query, const std::optional<std::string>& current)
    {
        current_ = current;
        const auto needle = query.trim().toLowerCase();
        headers_.clear();
        cells_.clear();
        float y = 0.0f;
        int column = 0;
        std::string_view category;
        for (const auto& icon : daw::kTrackIcons) {
            const auto name = juce::String::fromUTF8(std::string{icon.name}.c_str());
            if (needle.isNotEmpty() && !name.toLowerCase().contains(needle) && !juce::String(std::string{icon.id}).contains(needle)) {
                continue;
            }
            if (icon.category != category) {
                if (column != 0) {
                    column = 0;
                    y += kStep;
                }
                if (!headers_.empty()) {
                    y += 6.0f;
                }
                headers_.push_back({juce::String::fromUTF8(std::string{icon.category}.c_str()), y});
                y += 20.0f;
                category = icon.category;
            }
            cells_.push_back({std::string{icon.id}, {static_cast<float>(column) * kStep, y, kCell, kCell}});
            if (++column == 8) {
                column = 0;
                y += kStep;
            }
        }
        if (column != 0) {
            y += kStep;
        }
        setSize(static_cast<int>(8.0f * kStep), std::max(1, static_cast<int>(y)));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        for (const auto& header : headers_) {
            drawText(g, header.text, {0.0f, header.y, static_cast<float>(getWidth()), 18.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
                     juce::Justification::centredLeft);
        }
        for (const auto& cell : cells_) {
            paintIconCell(g, cell.area, cell.id, current_ && *current_ == cell.id);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        std::optional<std::string> chosen;
        for (const auto& cell : cells_) {
            if (cell.area.contains(e.position)) {
                chosen = cell.id;
                break;
            }
        }
        if (chosen && onPick) {
            onPick(*chosen);  // pode refazer a grade: não usar cells_ depois
        }
    }

private:
    struct Header {
        juce::String text;
        float y;
    };
    struct Cell {
        std::string id;
        juce::Rectangle<float> area;
    };
    std::vector<Header> headers_;
    std::vector<Cell> cells_;
    std::optional<std::string> current_;
};
}  // namespace

MenuPanel::MenuPanel(std::vector<Item> items, float width) : items_(std::move(items)), width_(width)
{
    setSize(static_cast<int>(width_), static_cast<int>(12.0f + static_cast<float>(items_.size()) * 34.0f - 2.0f));
}

void MenuPanel::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const auto& item = items_[index];
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        if (static_cast<int>(index) == hover_ && item.enabled) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area, 3.0f);
        }
        const auto ink = item.enabled ? token("texto") : token("texto-desabilitado");
        drawText(g, item.label, area.reduced(10.0f, 0.0f), fonts::text(14.0f, 500), ink, juce::Justification::centredLeft);
        if (item.note.isNotEmpty()) {
            drawText(g, item.note, area.reduced(10.0f, 0.0f), fonts::number(16.0f, 500), token("texto-apoio"),
                     juce::Justification::centredRight);
        }
    }
}

int MenuPanel::itemAt(juce::Point<float> at) const
{
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f, width_ - 12.0f, 32.0f};
        if (area.contains(at)) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

void MenuPanel::mouseMove(const juce::MouseEvent& e)
{
    const int hover = itemAt(e.position);
    if (hover != hover_) {
        hover_ = hover;
        repaint();
    }
}

void MenuPanel::mouseExit(const juce::MouseEvent&)
{
    hover_ = -1;
    repaint();
}

void MenuPanel::mouseUp(const juce::MouseEvent& e)
{
    const int index = itemAt(e.position);
    if (index < 0 || !items_[static_cast<std::size_t>(index)].enabled) {
        return;
    }
    const auto item = items_[static_cast<std::size_t>(index)];
    if (onDone && !item.keepOpen) {
        onDone();  // assíncrono: o painel só sai depois deste clique
    }
    if (item.action) {
        item.action();
    }
}

ColourPicker::ColourPicker(juce::String title, std::optional<juce::Colour> current, bool clip,
                           std::function<void(std::optional<juce::Colour>)> onPick)
    : title_(std::move(title)), current_(current), clip_(clip), onPick_(std::move(onPick))
{
    if (current_) {
        current_->getHSB(hue_, sat_, val_);
    }
    setSize(kWidth, clip_ ? 428 : 386);
    hex_ = std::make_unique<juce::TextEditor>();
    hex_->setFont(fonts::number(14.0f, 500));
    hex_->setColour(juce::TextEditor::backgroundColourId, token("visor"));
    hex_->setColour(juce::TextEditor::textColourId, token("visor-texto"));
    hex_->setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    hex_->setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    hex_->setBounds(12, 344, 146, 30);
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    hex_->onReturnKey = [this] { setFromHex(hex_->getText()); };
    hex_->onFocusLost = [this] { setFromHex(hex_->getText()); };
    addAndMakeVisible(*hex_);
}

void ColourPicker::enableIcons(juce::String subject, std::optional<std::string> current,
                               std::function<void(std::optional<std::string>)> onPickIcon, bool startOnIcon)
{
    iconsOn_ = true;
    subject_ = std::move(subject);
    icon_ = std::move(current);
    onPickIcon_ = std::move(onPickIcon);
    hex_->setBounds(hex_->getBounds().translated(0, 36));
    setSize(kWidth, 422);

    search_ = std::make_unique<juce::TextEditor>();
    search_->setFont(fonts::text(13.0f, 400));
    search_->setColour(juce::TextEditor::backgroundColourId, token("visor"));
    search_->setColour(juce::TextEditor::textColourId, token("visor-texto"));
    search_->setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search_->setColour(juce::TextEditor::focusedOutlineColourId, token("selecao"));
    search_->setTextToShowWhenEmpty(juce::String::fromUTF8("Buscar \xc3\xad" "cone"), token("texto-apoio"));
    search_->setBounds(12, 80, 276, 28);
    search_->onTextChange = [this] { refreshIcons(); };
    addChildComponent(*search_);

    auto grid = std::make_unique<IconGrid>();
    grid->onPick = [this](std::string id) { pickIcon(std::optional<std::string>{std::move(id)}); };
    grid->setFilter(juce::String(), icon_);
    grid_ = grid.get();
    view_ = std::make_unique<juce::Viewport>();
    view_->setScrollBarsShown(true, false);
    view_->setViewedComponent(grid.release(), true);
    view_->setBounds(12, 176, 276, 200);
    addChildComponent(*view_);

    setIconPage(startOnIcon);
}

float ColourPicker::dy() const
{
    return iconsOn_ ? 36.0f : 0.0f;
}

juce::Colour ColourPicker::free() const
{
    return juce::Colour::fromHSV(hue_, sat_, val_, 1.0f);
}

void ColourPicker::setFromHex(const juce::String& text)
{
    auto clean = text.trim();
    if (clean.startsWithChar('#')) {
        clean = clean.substring(1);
    }
    if (clean.length() != 6 || !clean.containsOnly("0123456789abcdefABCDEF")) {
        hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
        return;
    }
    const auto colour = juce::Colour::fromString("ff" + clean);
    colour.getHSB(hue_, sat_, val_);
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    repaint();
}

juce::Rectangle<float> ColourPicker::swatch(int index) const
{
    const float column = static_cast<float>(index % 8);
    const float row = static_cast<float>(index / 8);
    return {12.0f + column * 34.0f, 47.0f + dy() + row * 32.0f, 30.0f, 28.0f};
}

juce::Rectangle<float> ColourPicker::recentSwatch(int index) const
{
    return {12.0f + static_cast<float>(index) * 34.0f, 169.0f + dy(), 30.0f, 28.0f};
}

juce::Rectangle<float> ColourPicker::saturation() const
{
    return {12.0f, 230.0f + dy(), 274.0f, 84.0f};
}

juce::Rectangle<float> ColourPicker::hue() const
{
    return {12.0f, 322.0f + dy(), 274.0f, 14.0f};
}

juce::Rectangle<float> ColourPicker::applyButton() const
{
    return {166.0f, 344.0f + dy(), 121.0f, 30.0f};
}

juce::Rectangle<float> ColourPicker::backButton() const
{
    return {12.0f, 385.0f + dy(), 276.0f, 30.0f};
}

juce::Rectangle<float> ColourPicker::closeButton() const
{
    return {264.0f, 12.0f, 24.0f, 24.0f};
}

juce::Rectangle<float> ColourPicker::tab(int index) const
{
    return {12.0f + static_cast<float>(index) * 142.0f, 44.0f, 134.0f, 26.0f};
}

juce::Rectangle<float> ColourPicker::recentIcon(int index) const
{
    return {12.0f + static_cast<float>(index) * 34.0f, 134.0f, 30.0f, 30.0f};
}

juce::Rectangle<float> ColourPicker::noIconButton() const
{
    return {12.0f, 384.0f, 276.0f, 30.0f};
}

void ColourPicker::pick(std::optional<juce::Colour> colour)
{
    if (colour) {
        remember(*colour);
        current_ = colour;
    } else {
        current_.reset();
    }
    if (onPick_) {
        onPick_(colour);
    }
}

void ColourPicker::pickIcon(std::optional<std::string> icon)
{
    if (icon) {
        rememberIcon(*icon);
    }
    icon_ = icon;
    if (onPickIcon_) {
        onPickIcon_(icon);
    }
    refreshIcons();
}

void ColourPicker::refreshIcons()
{
    if (grid_ != nullptr) {
        static_cast<IconGrid*>(grid_)->setFilter(search_->getText(), icon_);
    }
    repaint();
}

void ColourPicker::setIconPage(bool on)
{
    onIcon_ = on;
    hex_->setVisible(!on);
    search_->setVisible(on);
    view_->setVisible(on);
    repaint();
}

void ColourPicker::paintTabs(juce::Graphics& g) const
{
    if (!iconsOn_) {
        return;
    }
    const juce::String labels[] = {"Cor", juce::String::fromUTF8("\xc3\xad" "cone")};
    for (int index = 0; index < 2; ++index) {
        const bool active = (index == 1) == onIcon_;
        g.setColour(token(active ? "destaque" : "controle"));
        g.fillRoundedRectangle(tab(index), 3.0f);
        drawText(g, labels[index], tab(index), fonts::text(12.0f, 700), token(active ? "texto-inverso" : "texto"),
                 juce::Justification::centred);
    }
}

void ColourPicker::paintIcons(juce::Graphics& g) const
{
    drawText(g, "Recentes", {12.0f, 116.0f, 200.0f, 16.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    int shown = 0;
    for (const auto& id : gRecentIcons) {
        paintIconCell(g, recentIcon(shown), id, icon_ && *icon_ == id);
        ++shown;
    }
    const auto none = noIconButton();
    g.setColour(token(icon_ ? "controle" : "controle-ativo"));
    g.fillRoundedRectangle(none, 3.0f);
    if (!icon_) {
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(none.reduced(1.0f), 3.0f, 2.0f);
    }
    drawText(g, juce::String::fromUTF8("Sem \xc3\xad" "cone"), none, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
}

void ColourPicker::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    const juce::String heading = onIcon_ ? juce::String::fromUTF8("\xc3\xad" "cone de ") + subject_ : title_;
    drawText(g, heading, {12.0f, 12.0f, 240.0f, 24.0f}, fonts::title(15.0f), token("texto"), juce::Justification::centredLeft);

    // fechar (X)
    const auto close = closeButton();
    juce::Path cross;
    cross.startNewSubPath(close.getCentreX() - 3.0f, close.getCentreY() - 3.0f);
    cross.lineTo(close.getCentreX() + 3.0f, close.getCentreY() + 3.0f);
    cross.startNewSubPath(close.getCentreX() + 3.0f, close.getCentreY() - 3.0f);
    cross.lineTo(close.getCentreX() - 3.0f, close.getCentreY() + 3.0f);
    drawKey(g, close, token("controle"));
    g.setColour(token("texto"));
    g.strokePath(cross, juce::PathStrokeType{1.6f});

    paintTabs(g);
    if (onIcon_) {
        paintIcons(g);
        return;
    }

    // paleta do tema, com marca na cor atual
    for (int index = 0; index < 24; ++index) {
        const auto area = swatch(index);
        const auto colour = token("paleta-" + juce::String(index + 1));
        g.setColour(colour);
        g.fillRoundedRectangle(area, 2.0f);
        if (current_ && current_->getARGB() == colour.getARGB()) {
            g.setColour(token("selecao"));
            g.drawRoundedRectangle(area.reduced(1.0f), 2.0f, 2.0f);
            juce::Path check;
            check.startNewSubPath(area.getCentreX() - 3.5f, area.getCentreY() + 0.3f);
            check.lineTo(area.getCentreX() - 1.0f, area.getCentreY() + 2.8f);
            check.lineTo(area.getCentreX() + 3.7f, area.getCentreY() - 2.5f);
            g.setColour(token("paleta-" + juce::String(index + 1) + "-texto"));
            g.strokePath(check, juce::PathStrokeType{2.0f});
        }
    }

    // recentes
    drawText(g, "Recentes", {12.0f, 150.0f + dy(), 200.0f, 16.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    int shown = 0;
    for (const auto& colour : gRecents) {
        g.setColour(colour);
        g.fillRoundedRectangle(recentSwatch(shown), 2.0f);
        ++shown;
    }

    // cor livre
    drawText(g, "Cor livre, igual em todos os temas", {12.0f, 208.0f + dy(), 274.0f, 16.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
             juce::Justification::centredLeft);
    const auto sv = saturation();
    g.setColour(juce::Colour::fromHSV(hue_, 1.0f, 1.0f, 1.0f));
    g.fillRect(sv);
    g.setGradientFill(juce::ColourGradient{juce::Colours::white, sv.getX(), sv.getY(), juce::Colours::transparentWhite, sv.getRight(), sv.getY(), false});
    g.fillRect(sv);
    g.setGradientFill(juce::ColourGradient{juce::Colours::transparentBlack, sv.getX(), sv.getY(), juce::Colours::black, sv.getX(), sv.getBottom(), false});
    g.fillRect(sv);
    const float knobX = sv.getX() + sat_ * sv.getWidth();
    const float knobY = sv.getY() + (1.0f - val_) * sv.getHeight();
    g.setColour(token("selecao"));
    g.drawEllipse(knobX - 6.0f, knobY - 6.0f, 12.0f, 12.0f, 2.0f);

    const auto bar = hue();
    juce::ColourGradient rainbow{juce::Colours::red, bar.getX(), bar.getY(), juce::Colours::red, bar.getRight(), bar.getY(), false};
    for (int stop = 1; stop < 6; ++stop) {
        rainbow.addColour(stop / 6.0, juce::Colour::fromHSV(static_cast<float>(stop) / 6.0f, 1.0f, 1.0f, 1.0f));
    }
    g.setGradientFill(rainbow);
    g.fillRect(bar);
    g.setColour(token("selecao"));
    g.fillRect(bar.getX() + hue_ * bar.getWidth() - 1.5f, bar.getY() - 2.0f, 3.0f, bar.getHeight() + 4.0f);

    // cor livre aplicada pelo botão, com a moldura do valor digitado
    const auto apply = applyButton();
    const auto applied = free();
    g.setColour(applied);
    g.fillRoundedRectangle(apply, 3.0f);
    drawText(g, "Texto e onda", apply, fonts::text(12.0f, 700), token(applied.getPerceivedBrightness() > 0.5f ? "cor-texto-escuro" : "cor-texto-claro"),
             juce::Justification::centred);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(hex_->getBounds().toFloat(), 2.0f, 1.0f);

    if (clip_) {
        const auto back = backButton();
        g.setColour(token("controle"));
        g.fillRoundedRectangle(back, 3.0f);
        drawText(g, juce::String::fromUTF8("Voltar \xc3\xa0 cor da faixa"), back, fonts::text(12.0f, 600), token("texto"),
                 juce::Justification::centred);
    }
}

void ColourPicker::mouseDown(const juce::MouseEvent& e)
{
    if (closeButton().expanded(4.0f).contains(e.position)) {
        if (onDone) {
            juce::MessageManager::callAsync([done = onDone] { done(); });
        }
        return;
    }
    if (iconsOn_) {
        if (tab(0).contains(e.position)) {
            setIconPage(false);
            return;
        }
        if (tab(1).contains(e.position)) {
            setIconPage(true);
            return;
        }
    }
    if (onIcon_) {
        // a grade de ícones trata os próprios cliques
        if (noIconButton().contains(e.position)) {
            pickIcon(std::nullopt);
            return;
        }
        std::optional<std::string> chosen;
        int index = 0;
        for (const auto& id : gRecentIcons) {
            if (recentIcon(index).contains(e.position)) {
                chosen = id;
                break;
            }
            ++index;
        }
        if (chosen) {
            pickIcon(chosen);
        }
        return;
    }
    if (clip_ && backButton().contains(e.position)) {
        pick(std::nullopt);
        return;
    }
    if (applyButton().contains(e.position)) {
        pick(free());
        return;
    }
    for (int index = 0; index < 24; ++index) {
        if (swatch(index).contains(e.position)) {
            pick(token("paleta-" + juce::String(index + 1)));
            return;
        }
    }
    for (int index = 0; index < static_cast<int>(gRecents.size()); ++index) {
        if (recentSwatch(index).contains(e.position)) {
            pick(*std::next(gRecents.begin(), index));
            return;
        }
    }
    if (saturation().contains(e.position)) {
        drag_ = 1;
    } else if (hue().expanded(0.0f, 4.0f).contains(e.position)) {
        drag_ = 2;
    }
    mouseDrag(e);
}

void ColourPicker::mouseDrag(const juce::MouseEvent& e)
{
    if (drag_ == 1) {
        const auto sv = saturation();
        sat_ = std::clamp((e.position.x - sv.getX()) / sv.getWidth(), 0.0f, 1.0f);
        val_ = std::clamp(1.0f - (e.position.y - sv.getY()) / sv.getHeight(), 0.0f, 1.0f);
    } else if (drag_ == 2) {
        hue_ = std::clamp((e.position.x - hue().getX()) / hue().getWidth(), 0.0f, 1.0f);
    } else {
        return;
    }
    hex_->setText(juce::String{hexOf(free())}.toUpperCase(), false);
    repaint();
}
}  // namespace daw::ui
