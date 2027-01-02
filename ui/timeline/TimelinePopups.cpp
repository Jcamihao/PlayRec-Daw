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

// Selo do ícone atual (design: 13 px no canto, com certo).
void paintBadge(juce::Graphics& g, juce::Rectangle<float> badge)
{
    g.setColour(token("texto"));
    g.fillEllipse(badge);
    juce::Path check;
    check.startNewSubPath(2.5f, 6.3f);
    check.lineTo(5.0f, 8.8f);
    check.lineTo(9.7f, 3.5f);
    check.applyTransform(juce::AffineTransform::scale(0.75f).translated(badge.getX() + 2.0f, badge.getY() + 2.0f));
    g.setColour(token("texto-inverso"));
    g.strokePath(check, juce::PathStrokeType{1.8f});
}

// Célula de ícone (design SeletorCor): 30 x 28, raio 1, traço 1,8. Marcada = fundo controle-ativo,
// anel de seleção e selo no canto.
void paintIconCell(juce::Graphics& g, juce::Rectangle<float> area, const std::string& id, bool marked)
{
    g.setColour(token(marked ? "controle-ativo" : "controle"));
    g.fillRoundedRectangle(area, 1.0f);
    if (marked) {
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(area.reduced(1.0f), 1.0f, 2.0f);
    }
    drawSvg(g, {area.getX() + 5.0f, area.getY() + 4.0f, 20.0f, 20.0f}, 24.0f, 24.0f, kStroke + strokeWidth(1.8f),
            std::string{daw::ui::trackIconBody(id)}, token("texto"));
    if (marked) {
        paintBadge(g, {area.getRight() - 10.0f, area.getBottom() - 10.0f, 13.0f, 13.0f});
    }
}

// Nome do ícone para o texto ("Violão"); o id se o catálogo não tem.
juce::String iconLabel(const std::string& id)
{
    const auto* icon = daw::findTrackIcon(id);
    return icon != nullptr ? juce::String::fromUTF8(std::string{icon->name}.c_str()) : juce::String(id);
}

// Categorias na ordem do design (SeletorCor, ICAT).
constexpr std::string_view kCategoryOrder[] = {"Teclas",   "Cordas",           "Bateria",          "Percussão",
                                                "Metais",   "Sopros de madeira", "Voz e estúdio",    "Produção e notação"};

// Minúsculas e sem acento: a busca acha "violao" e "Violão".
juce::String foldText(const juce::String& text)
{
    static const char* from[] = {"á", "à", "â", "ã", "ä", "é", "è", "ê", "í", "ì", "î", "ó", "ò", "ô", "õ", "ö", "ú", "ù", "û", "ü", "ç"};
    static const char* to[] = {"a", "a", "a", "a", "a", "e", "e", "e", "i", "i", "i", "o", "o", "o", "o", "o", "u", "u", "u", "u", "c"};
    auto out = text.toLowerCase();
    for (std::size_t i = 0; i < std::size(from); ++i) {
        out = out.replace(juce::String::fromUTF8(from[i]), juce::String(to[i]));
    }
    return out;
}

struct PickCategory {
    juce::String title;
    std::vector<const daw::TrackIcon*> icons;
};

std::vector<PickCategory> pickCategories(const juce::String& query)
{
    const auto needle = foldText(query.trim());
    std::vector<PickCategory> out;
    for (const auto title : kCategoryOrder) {
        PickCategory category{juce::String::fromUTF8(std::string{title}.c_str()), {}};
        for (const auto& icon : daw::kTrackIcons) {
            if (icon.category != title) {
                continue;
            }
            const auto name = foldText(juce::String::fromUTF8(std::string{icon.name}.c_str()));
            if (needle.isEmpty() || name.contains(needle)) {
                category.icons.push_back(&icon);
            }
        }
        if (!category.icons.empty()) {
            out.push_back(std::move(category));
        }
    }
    return out;
}

// Altura de uma categoria: cabeçalho, 8 colunas por linha de 32 px (célula de 28).
float categoryHeight(std::size_t count)
{
    return 25.0f + static_cast<float>((count + 7) / 8) * 32.0f;
}

// Monta a janela de ícones em coordenadas do painel. Com busca, os recentes somem e a lista cresce.
PickLayout buildIconLayout(const juce::String& query, float scroll)
{
    PickLayout out;
    const bool searching = query.trim().isNotEmpty();
    const float listTop = searching ? 124.0f : 182.0f;
    const float listView = searching ? 247.0f : 188.0f;
    out.recentsShown = !searching;
    out.list = {12.0f, listTop, 276.0f, listView};
    out.none = {12.0f, listTop + listView + 10.0f, 134.0f, 30.0f};
    out.preview = {154.0f, listTop + listView + 10.0f, 134.0f, 30.0f};
    out.search = {12.0f, 84.0f, 276.0f, 30.0f};
    out.clear = {261.0f, 88.0f, 22.0f, 22.0f};
    out.emptyButton = {90.0f, listTop + 86.0f, 120.0f, 26.0f};
    if (!searching) {
        int index = 0;
        for (const auto& id : gRecentIcons) {
            out.recents.push_back({id, {12.0f + static_cast<float>(index) * 34.25f, 144.0f, 30.25f, 28.0f}});
            ++index;
        }
    }
    const auto cats = pickCategories(query);
    float content = 0.0f;
    for (const auto& category : cats) {
        content += categoryHeight(category.icons.size());
    }
    out.total = content + 6.0f;
    out.empty = searching && cats.empty();
    out.scroll = std::clamp(scroll, 0.0f, std::max(0.0f, out.total - listView));
    float y = 0.0f;
    for (const auto& category : cats) {
        const float top = listTop + y - out.scroll;
        out.heads.push_back({category.title, top + 9.0f});
        for (std::size_t i = 0; i < category.icons.size(); ++i) {
            const auto column = static_cast<float>(i % 8);
            const auto row = static_cast<float>(i / 8);
            out.cells.push_back({std::string{category.icons[i]->id}, {12.0f + column * 34.25f, top + 29.0f + row * 32.0f, 30.25f, 28.0f}});
        }
        y += categoryHeight(category.icons.size());
    }
    return out;
}
}  // namespace

MenuPanel::MenuPanel(std::vector<Item> items, float width) : items_(std::move(items)), width_(width)
{
    setSize(static_cast<int>(width_), static_cast<int>(12.0f + static_cast<float>(items_.size()) * 34.0f - 2.0f));
}

void MenuPanel::fit(int maxHeight)
{
    if (getHeight() > maxHeight) {
        setSize(getWidth(), maxHeight);
    }
}

void MenuPanel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float max = std::max(0.0f, 10.0f + static_cast<float>(items_.size()) * 34.0f - static_cast<float>(getHeight()));
    scroll_ = juce::jlimit(0.0f, max, scroll_ - wheel.deltaY * 220.0f);
    hover_ = itemAt(e.position);
    repaint();
}

void MenuPanel::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    const float total = 10.0f + static_cast<float>(items_.size()) * 34.0f;
    if (total > box.getHeight()) {  // barra de rolagem
        g.fillRoundedRectangle(box.getRight() - 5.0f, scroll_ / total * box.getHeight(), 3.0f,
                               box.getHeight() / total * box.getHeight(), 1.5f);
    }
    g.reduceClipRegion(getLocalBounds().reduced(0, 6));
    for (std::size_t index = 0; index < items_.size(); ++index) {
        const auto& item = items_[index];
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f - scroll_, width_ - 12.0f, 32.0f};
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
        const juce::Rectangle<float> area{6.0f, 6.0f + static_cast<float>(index) * 34.0f - scroll_, width_ - 12.0f, 32.0f};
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
    hex_->setBounds(hex_->getBounds().translated(0, 37));
    setSize(kWidth, 424);

    search_ = std::make_unique<juce::TextEditor>();
    search_->setFont(fonts::text(13.0f, 400));
    search_->setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search_->setColour(juce::TextEditor::textColourId, token("texto"));
    search_->setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search_->setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search_->setTextToShowWhenEmpty(juce::String::fromUTF8("Buscar \xc3\xad" "cone"), token("texto-apoio"));
    search_->setIndents(0, 0);
    search_->setBounds(33, 88, 220, 22);
    search_->onTextChange = [this] { onSearchChanged(); };
    addChildComponent(*search_);
    scroll_ = initialScroll();
    setIconPage(startOnIcon);
}

float ColourPicker::dy() const
{
    return iconsOn_ ? 37.0f : 0.0f;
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
    repaint();
}

void ColourPicker::onSearchChanged()
{
    scroll_ = initialScroll();
    repaint();
}

void ColourPicker::setIconPage(bool on)
{
    onIcon_ = on;
    hex_->setVisible(!on);
    search_->setVisible(on);
    repaint();
}

// Com ícone atual: a lista abre com ele à vista (sem busca). Perto do topo, fica no topo.
float ColourPicker::initialScroll() const
{
    if (search_ == nullptr || search_->getText().trim().isNotEmpty()) {
        return 0.0f;
    }
    float y = 0.0f;
    float onde = -1.0f;
    for (const auto& category : pickCategories({})) {
        for (std::size_t i = 0; i < category.icons.size(); ++i) {
            if (onde < 0.0f && icon_ && std::string_view{*icon_} == category.icons[i]->id) {
                onde = y + 29.0f + static_cast<float>(i / 8) * 32.0f;
            }
        }
        y += categoryHeight(category.icons.size());
    }
    const float maxScroll = std::max(0.0f, y + 6.0f - 188.0f);
    if (onde < 130.0f) {
        return 0.0f;
    }
    return std::clamp(onde - 60.0f, 0.0f, maxScroll);
}

PickLayout ColourPicker::iconLayout() const
{
    return buildIconLayout(search_ != nullptr ? search_->getText() : juce::String{}, scroll_);
}

void ColourPicker::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (!onIcon_) {
        juce::Component::mouseWheelMove(e, wheel);
        return;
    }
    const auto layout = iconLayout();
    if (!layout.list.contains(e.position)) {
        return;
    }
    scroll_ = std::clamp(layout.scroll - wheel.deltaY * 160.0f, 0.0f, std::max(0.0f, layout.total - layout.list.getHeight()));
    repaint();
}

void ColourPicker::paintTabs(juce::Graphics& g) const
{
    if (!iconsOn_) {
        return;
    }
    g.setColour(token("campo"));
    g.fillRoundedRectangle({12.0f, 46.0f, 276.0f, 28.0f}, 2.0f);
    const juce::String labels[] = {"Cor", juce::String::fromUTF8("\xc3\x8d" "cone")};
    for (int index = 0; index < 2; ++index) {
        const bool active = (index == 1) == onIcon_;
        const auto area = tab(index);
        if (active) {
            g.setColour(token("controle-ativo"));
            g.fillRoundedRectangle(area, 1.0f);
            g.setColour(token("lampada"));
            g.fillRect(area.getX(), area.getBottom() - 2.0f, area.getWidth(), 2.0f);
        }
        drawText(g, labels[index], area, fonts::text(12.0f, 600), token(active ? "texto" : "texto-apoio"), juce::Justification::centred);
    }
}

void ColourPicker::paintIcons(juce::Graphics& g) const
{
    const auto layout = iconLayout();

    // caixa de busca: o texto fica no editor por cima; lupa e limpar à direita
    g.setColour(token("campo"));
    g.fillRoundedRectangle(layout.search, 2.0f);
    g.setColour(token("borda"));
    g.drawRoundedRectangle(layout.search.reduced(0.5f), 2.0f, 1.0f);
    drawSvg(g, {21.0f, 92.0f, 14.0f, 14.0f}, 14.0f, 14.0f, kStroke + strokeWidth(1.6f),
            std::string{"<path d=\"M1.5 6a4.5 4.5 0 1 0 9 0a4.5 4.5 0 1 0-9 0M9.5 9.5l3 3\"></path>"}, token("texto-apoio"));
    const bool typed = search_ != nullptr && search_->getText().isNotEmpty();
    if (typed) {
        g.setColour(token("controle"));
        g.fillRoundedRectangle(layout.clear, 1.0f);
        const auto c = layout.clear.getCentre();
        juce::Path cross;
        cross.startNewSubPath(c.x - 3.0f, c.y - 3.0f);
        cross.lineTo(c.x + 3.0f, c.y + 3.0f);
        cross.startNewSubPath(c.x + 3.0f, c.y - 3.0f);
        cross.lineTo(c.x - 3.0f, c.y + 3.0f);
        g.setColour(token("texto"));
        g.strokePath(cross, juce::PathStrokeType{1.6f});
    }

    // recentes e nome do ícone atual (sem busca)
    if (layout.recentsShown) {
        const auto now = icon_ ? iconLabel(*icon_) : juce::String::fromUTF8("Sem \xc3\xad" "cone");
        drawText(g, "Recentes", {12.0f, 124.0f, 160.0f, 14.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
        drawText(g, now, {152.0f, 124.0f, 136.0f, 14.0f}, fonts::text(12.0f, 600), token("texto"), juce::Justification::centredRight);
        for (const auto& cell : layout.recents) {
            paintIconCell(g, cell.area, cell.id, icon_ && *icon_ == cell.id);
        }
    }

    // lista por categoria, com rolagem; a faixa de cima separa da linha de cima
    g.setColour(token("borda"));
    g.fillRect(layout.list.getX(), layout.list.getY(), layout.list.getWidth(), 1.0f);
    g.saveState();
    g.reduceClipRegion(layout.list.getSmallestIntegerContainer());
    for (const auto& head : layout.heads) {
        drawText(g, head.text, {12.0f, head.y, 276.0f, 14.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    }
    for (const auto& cell : layout.cells) {
        paintIconCell(g, cell.area, cell.id, icon_ && *icon_ == cell.id);
    }
    g.restoreState();

    if (layout.empty) {
        const auto query = search_->getText();
        drawText(g, juce::String::fromUTF8("Nenhum \xc3\xad" "cone com"), {12.0f, layout.list.getY() + 38.0f, 276.0f, 18.0f},
                 fonts::text(13.0f, 400), token("texto-apoio"), juce::Justification::centred);
        drawText(g, "\"" + query + "\"", {12.0f, layout.list.getY() + 56.0f, 276.0f, 18.0f}, fonts::text(13.0f, 400),
                 token("texto-apoio"), juce::Justification::centred);
        g.setColour(token("controle"));
        g.fillRoundedRectangle(layout.emptyButton, 1.0f);
        drawText(g, "Limpar busca", layout.emptyButton, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
    }

    if (layout.total > layout.list.getHeight()) {
        const juce::Rectangle<float> track{291.0f, layout.list.getY() + 3.0f, 6.0f, layout.list.getHeight() - 3.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(track, 1.0f);
        const float thumbH = track.getHeight() * layout.list.getHeight() / layout.total;
        const float travel = layout.total - layout.list.getHeight();
        const float thumbY = track.getY() + (track.getHeight() - thumbH) * (layout.scroll / travel);
        g.setColour(token("controle-ativo"));
        g.fillRoundedRectangle({track.getX(), thumbY, 6.0f, thumbH}, 1.0f);
    }

    // "Sem ícone" e a amostra (nome da faixa na cor dela)
    const bool none = !icon_;
    g.setColour(token(none ? "controle-ativo" : "controle"));
    g.fillRoundedRectangle(layout.none, 1.0f);
    if (none) {
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(layout.none.reduced(1.0f), 1.0f, 2.0f);
        juce::Path check;
        check.startNewSubPath(2.5f, 6.3f);
        check.lineTo(5.0f, 8.8f);
        check.lineTo(9.7f, 3.5f);
        const auto at = layout.none.getCentre();
        check.applyTransform(juce::AffineTransform{}.translated(layout.none.getX() + 10.0f, at.y - 6.0f));
        g.setColour(token("texto"));
        g.strokePath(check, juce::PathStrokeType{2.0f});
    }
    drawText(g, juce::String::fromUTF8("Sem \xc3\xad" "cone"), layout.none, fonts::text(13.0f, 600), token("texto"), juce::Justification::centred);

    const auto base = current_ ? *current_ : token("superficie");
    const auto ink = token(base.getPerceivedBrightness() > 0.5f ? "cor-texto-escuro" : "cor-texto-claro");
    g.setColour(base);
    g.fillRoundedRectangle(layout.preview, 1.0f);
    if (icon_) {
        drawSvg(g, {layout.preview.getX() + 8.0f, layout.preview.getY() + 6.0f, 18.0f, 18.0f}, 24.0f, 24.0f, kStroke + strokeWidth(1.8f),
                std::string{daw::ui::trackIconBody(*icon_)}, ink);
        drawText(g, subject_, {layout.preview.getX() + 30.0f, layout.preview.getY(), layout.preview.getWidth() - 38.0f, layout.preview.getHeight()},
                 fonts::text(12.0f, 700), ink, juce::Justification::centredLeft);
    } else {
        drawText(g, subject_, layout.preview, fonts::text(12.0f, 700), ink, juce::Justification::centred);
    }
}

void ColourPicker::paint(juce::Graphics& g)
{
    const auto box = getLocalBounds().toFloat();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 5.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(box.reduced(0.5f), 5.0f, 1.0f);
    const juce::String heading = onIcon_ ? juce::String::fromUTF8("\xc3\x8d" "cone de ") + subject_ : title_;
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
        const auto layout = iconLayout();
        const auto at = e.position;
        if (layout.none.contains(at)) {
            pickIcon(std::nullopt);
            return;
        }
        const bool typed = search_->getText().isNotEmpty();
        if ((layout.emptyButton.contains(at) && layout.empty) || (layout.clear.contains(at) && typed)) {
            search_->setText(juce::String{}, true);
            return;
        }
        for (const auto& cell : layout.recents) {
            if (cell.area.contains(at)) {
                pickIcon(cell.id);
                return;
            }
        }
        if (layout.list.contains(at)) {
            for (const auto& cell : layout.cells) {
                if (cell.area.contains(at)) {
                    pickIcon(cell.id);
                    return;
                }
            }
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
