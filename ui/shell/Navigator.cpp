#include "ui/shell/Navigator.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <array>

namespace daw::ui {
namespace {
constexpr int kHeaderHeight = 48;
constexpr int kWideRail = 86;
constexpr int kContentHeaderHeight = 43;
constexpr int kMarkHeight = 26;
constexpr int kMessageLines = 19;  // altura de cada linha do texto do estado vazio
constexpr int kInstruments = 2;    // índice da categoria
constexpr int kItemHeight = 24;
constexpr int kFooterHeight = 96;

// Linhas do texto do estado vazio: com pouca largura (navegador de 240 px) o texto ganha linhas.
int messageLinesFor(float textWidth, bool narrow)
{
    return textWidth < 200.0f ? 4 : narrow ? 3 : 2;
}

struct CategorySpec {
    const char* name;
    Icon icon;
};

constexpr std::array<CategorySpec, 8> kCategories{{{"Todos", Icon::all}, {"Plugins VST", Icon::plug},
    {"Instrumentos", Icon::instrument}, {"Efeitos", Icon::effect}, {"Timbres", Icon::timbre}, {"Samples", Icon::sample},
    {"Clipes", Icon::clip}, {"Projetos", Icon::file}}};
}  // namespace

class Navigator::Category : public juce::Button {
public:
    Category(const juce::String& name, Icon icon) : juce::Button(name), icon_(icon) { setWantsKeyboardFocus(false); }

    void setLook(bool selected, bool collapsed, bool labelled)
    {
        selected_ = selected;
        collapsed_ = collapsed;
        labelled_ = labelled;
        setTooltip(labelled ? juce::String{} : getName());
        repaint();
    }

    void paintButton(juce::Graphics& g, bool isMouseOver, bool) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const bool filled = selected_ && !collapsed_;
        if (filled || isMouseOver) {
            g.setColour(token(filled ? "ligado" : "controle-hover"));
            g.fillRoundedRectangle(bounds, 1.0f);
        }
        if (selected_) {
            g.setColour(token("lampada"));
            g.fillRect(bounds.withWidth(3.0f));
        }
        const auto colour = token(filled ? "ligado-texto" : selected_ ? "texto" : "texto-apoio");
        const float iconY = labelled_ ? 6.5f : (bounds.getHeight() - 18.0f) * 0.5f;
        drawIcon(g, icon_, {(bounds.getWidth() - 18.0f) * 0.5f, iconY, 18.0f, 18.0f}, colour);
        if (labelled_) {
            g.setColour(colour);
            g.setFont(fonts::text(11.0f, 600));
            g.drawText(getName(), bounds.withTrimmedTop(29.0f).withHeight(14.0f), juce::Justification::centred, false);
        }
    }

private:
    Icon icon_;
    bool selected_ = false;
    bool collapsed_ = false;
    bool labelled_ = true;
};

// Faixa invisível na borda direita: cursor de redimensionar, arrasto muda a largura, duplo clique volta ao padrão.
class Navigator::Edge : public juce::Component {
public:
    explicit Edge(Navigator& owner) : owner_(owner)
    {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        owner_.beginEdgeDrag(e.getScreenX());
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        owner_.dragEdge(e.getScreenX());
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        owner_.endEdgeDrag();
    }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (owner_.onResetWidth) {
            owner_.onResetWidth();
        }
    }

private:
    Navigator& owner_;
};

Navigator::Navigator() : toggle_("Recolher ou abrir o navegador"), addFolder_("Adicionar pasta"), scan_("Escanear plugins")
{
    for (size_t i = 0; i < kCategories.size(); ++i) {
        auto button = std::make_unique<Category>(kCategories[i].name, kCategories[i].icon);
        button->onClick = [this, index = static_cast<int>(i)] { select(index); };
        addAndMakeVisible(*button);
        categories_.push_back(std::move(button));
    }
    toggle_.onClick = [this] {
        if (onToggle) {
            onToggle();
        }
    };
    addAndMakeVisible(toggle_);
    search_.setTextToShowWhenEmpty("Buscar", token("texto-apoio"));
    search_.setFont(fonts::text(13.0f, 500));
    search_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::textColourId, token("texto"));
    search_.setBorder(juce::BorderSize<int>{0, 0, 0, 0});
    search_.onTextChange = [this] {
        if (selected_ == kInstruments) {  // a mesma busca filtra a lista de instrumentos
            item_ = -1;
            scroll_ = 0;
            loadItems();
            repaint();
        }
        if (onSearch) {
            onSearch(search_.getText());
        }
    };
    addAndMakeVisible(search_);
    edge_ = std::make_unique<Edge>(*this);
    addAndMakeVisible(*edge_);
    for (auto* button : {&addFolder_, &scan_}) {
        button->setParts({KeyButton::Part::ofText(button->getName())});
        button->setPadding(14);
        button->setTextPx(13.0f);
        button->setRole(KeyButton::Role::disabled);
        addAndMakeVisible(*button);
    }
    setLayout(true, false);
}

Navigator::~Navigator() = default;

void Navigator::focusSearch()
{
    if (search_.isVisible()) {
        search_.grabKeyboardFocus();
    }
}

int Navigator::preferredWidth() const
{
    return open_ ? width_ : kRailWidth;
}

void Navigator::setWidth(int width)
{
    const int clamped = std::clamp(width, kMinWidth, kMaxWidth);
    if (clamped != width_) {
        width_ = clamped;
        resized();
        repaint();
    }
}

void Navigator::beginEdgeDrag(int screenX)
{
    dragFromX_ = screenX;
    dragStartWidth_ = width_;
}

void Navigator::dragEdge(int screenX)
{
    if (onResize) {
        onResize(dragStartWidth_ + screenX - dragFromX_);
    }
}

void Navigator::endEdgeDrag()
{
    if (onResizeEnd) {
        onResizeEnd();
    }
}

int Navigator::railWidth() const
{
    return !open_ || narrow_ ? kRailWidth : kWideRail;
}

void Navigator::setLayout(bool open, bool narrow)
{
    open_ = open;
    narrow_ = narrow;
    toggle_.setParts({KeyButton::Part::ofIcon(open ? Icon::collapse : Icon::expand, 12.0f)});
    toggle_.setTooltip(open ? "Recolher navegador (Ctrl+B)" : "Abrir navegador (Ctrl+B)");
    addFolder_.setVisible(open && selected_ != kInstruments);
    scan_.setVisible(open && selected_ != kInstruments);
    for (size_t i = 0; i < categories_.size(); ++i) {
        categories_[i]->setLook(static_cast<int>(i) == selected_, !open, open && !narrow);
    }
    resized();
    repaint();
}

bool Navigator::listing() const
{
    return open_ && selected_ == kInstruments;
}

void Navigator::loadItems()
{
    const auto known = plugins ? plugins() : std::vector<PluginDesc>{};
    items_.clear();
    for (const auto& group : instrumentGroups(known, search_.getText().toStdString())) {
        items_.insert(items_.end(), group.items.begin(), group.items.end());
    }
    std::sort(items_.begin(), items_.end(), [](const auto& a, const auto& b) { return searchKey(a.name) < searchKey(b.name); });
}

void Navigator::showInstruments(int selectedItem)
{
    select(kInstruments);
    item_ = selectedItem < static_cast<int>(items_.size()) ? selectedItem : -1;
    repaint();
}

juce::Rectangle<int> Navigator::listArea() const
{
    const int top = kHeaderHeight + kContentHeaderHeight;
    return {railWidth(), top, getWidth() - railWidth() - 1, getHeight() - top - (item_ >= 0 ? kFooterHeight : 0)};
}

juce::Rectangle<int> Navigator::createArea() const
{
    return {railWidth() + 10, getHeight() - 40, getWidth() - railWidth() - 21, 30};
}

int Navigator::itemAt(juce::Point<int> at) const
{
    if (!listing() || !listArea().contains(at)) {
        return -1;
    }
    const int index = (at.y - listArea().getY() - 4 + scroll_) / kItemHeight;
    return index >= 0 && index < static_cast<int>(items_.size()) ? index : -1;
}

void Navigator::mouseDown(const juce::MouseEvent& e)
{
    dragging_ = false;
    if (const int index = itemAt(e.getPosition()); index >= 0) {
        item_ = index;
        repaint();
    }
}

void Navigator::mouseDrag(const juce::MouseEvent& e)
{
    if (itemAt(e.getMouseDownPosition()) < 0 || item_ < 0 || (!dragging_ && e.getDistanceFromDragStart() < 6)) {
        return;
    }
    dragging_ = true;
    if (onDragInstrument) {
        onDragInstrument(items_[static_cast<size_t>(item_)], e.getScreenPosition(), false);
    }
}

void Navigator::mouseUp(const juce::MouseEvent& e)
{
    if (dragging_ && onDragInstrument) {
        onDragInstrument(items_[static_cast<size_t>(item_)], e.getScreenPosition(), true);
    } else if (listing() && item_ >= 0 && createArea().contains(e.getPosition()) && onCreateTrack) {
        onCreateTrack(items_[static_cast<size_t>(item_)]);
    }
    dragging_ = false;
}

void Navigator::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (const int index = itemAt(e.getPosition()); index >= 0 && onPlaceInstrument) {
        onPlaceInstrument(items_[static_cast<size_t>(index)]);
    }
}

void Navigator::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const int extra = static_cast<int>(items_.size()) * kItemHeight + 8 - listArea().getHeight();
    scroll_ = std::clamp(scroll_ - juce::roundToInt(wheel.deltaY * 120.0f), 0, std::max(0, extra));
    repaint();
}

void Navigator::paintInstruments(juce::Graphics& g)
{
    const auto list = listArea();
    {
        juce::Graphics::ScopedSaveState state{g};
        g.reduceClipRegion(list);
        for (size_t i = 0; i < items_.size(); ++i) {
            const juce::Rectangle<int> row{list.getX() + 4, list.getY() + 4 + static_cast<int>(i) * kItemHeight - scroll_,
                                           list.getWidth() - 4, kItemHeight};
            if (static_cast<int>(i) == item_) {
                g.setColour(token("controle-ativo"));
                g.fillRect(row);
            }
            drawIcon(g, Icon::instrument, {static_cast<float>(row.getX() + 7), static_cast<float>(row.getY() + 6), 12.0f, 12.0f},
                     token("texto"));
            g.setColour(token("texto"));
            g.setFont(fonts::text(12.0f, 500));
            g.drawText(juce::String::fromUTF8(items_[i].name.c_str()), row.withTrimmedLeft(26).withTrimmedRight(6),
                       juce::Justification::centredLeft, true);
        }
    }
    if (item_ < 0) {
        return;
    }
    const auto& chosen = items_[static_cast<size_t>(item_)];
    const juce::Rectangle<int> footer{list.getX(), list.getBottom(), list.getWidth(), kFooterHeight};
    g.setColour(token("superficie"));
    g.fillRect(footer);
    g.setColour(token("borda"));
    g.fillRect(footer.withHeight(1));
    g.setColour(token("texto"));
    g.setFont(fonts::text(13.0f, 700));
    g.drawText(juce::String::fromUTF8(chosen.name.c_str()), footer.reduced(10, 0).withTrimmedTop(10).withHeight(18),
               juce::Justification::centredLeft, true);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    g.drawText(juce::String::fromUTF8(instrumentType(chosen.source).c_str()), footer.reduced(10, 0).withTrimmedTop(30).withHeight(16),
               juce::Justification::centredLeft, true);
    const auto create = createArea().toFloat();
    g.setColour(token("controle"));
    g.fillRoundedRectangle(create, 2.0f);
    g.setColour(token("texto"));
    g.setFont(fonts::text(12.0f, 700));
    g.drawText("Criar faixa com ele", create, juce::Justification::centred, false);
}

void Navigator::setCategoryPanel(int category, juce::Component& panel)
{
    panelCategory_ = category;
    panel_ = &panel;
    addChildComponent(panel);
    resized();
}

void Navigator::setSearchText(const juce::String& text)
{
    search_.setText(text, juce::dontSendNotification);
    if (selected_ == kInstruments) {
        loadItems();
        repaint();
    }
}

bool Navigator::showingPanel() const
{
    return open_ && panel_ != nullptr && selected_ == panelCategory_;
}

void Navigator::showCategory(int index)
{
    select(index);
}

void Navigator::select(int index)
{
    selected_ = index;
    scroll_ = 0;
    item_ = -1;
    if (index == kInstruments) {
        loadItems();
    }
    search_.setTextToShowWhenEmpty(index == kTimbresCategory ? "Buscar timbre" : "Buscar", token("texto-apoio"));
    if (!open_ && onToggle) {
        onToggle();  // categoria no trilho recolhido abre o painel nela
    } else {
        setLayout(open_, narrow_);
    }
}

void Navigator::paint(juce::Graphics& g)
{
    const int w = getWidth();
    const int rail = railWidth();
    g.fillAll(token("superficie"));

    if (open_) {
        const auto field = juce::Rectangle<float>{8.0f, 8.0f, static_cast<float>(w - 8 - 8 - 28 - 6), 32.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(field, 2.0f);
        g.setColour(token("borda"));
        g.drawRoundedRectangle(field.reduced(0.5f), 2.0f, 1.0f);
        drawIcon(g, Icon::search, {field.getX() + 10.0f, field.getY() + 9.0f, 14.0f, 14.0f}, token("texto-apoio"));
    }

    g.setColour(token("borda"));
    g.fillRect(0, kHeaderHeight - 1, w, 1);
    g.fillRect(w - 1, 0, 1, getHeight());

    // Marcadores (ainda sem suporte no motor: só desenhados, como no mockup).
    int y = categories_.back()->getBottom() + 2;
    g.fillRect(8, y + 6, rail - 16, 1);
    y += 15;
    const bool labelled = open_ && !narrow_;
    const std::array<std::pair<const char*, const char*>, 5> marks{
        {{"Favoritos", ""}, {"Peso", "paleta-20"}, {"Clima", "paleta-14"}, {"Vozes", "paleta-16"}, {"Novo", "+"}}};
    for (const auto& [name, mark] : marks) {
        const float x = labelled ? 9.0f : (static_cast<float>(rail) - 11.0f) * 0.5f;
        const auto box = juce::Rectangle<float>{x, static_cast<float>(y) + 7.5f, 11.0f, 11.0f};
        const juce::String kind{mark};
        const bool isNew = kind == "+";
        if (kind.isEmpty()) {
            drawIcon(g, Icon::star, box.expanded(0.5f), token("texto"));
        } else if (isNew) {
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::text(15.0f, 500));
            g.drawText("+", box.expanded(2.0f), juce::Justification::centred, false);
        } else {
            g.setColour(token(kind));
            g.fillRect(box);
        }
        if (labelled) {
            g.setColour(token(isNew ? "texto-apoio" : "texto"));
            g.setFont(fonts::text(11.0f, 500));
            g.drawText(name, juce::Rectangle<int>{26, y, rail - 30, kMarkHeight}, juce::Justification::centredLeft, true);
        }
        y += kMarkHeight + 2;
    }

    if (!open_) {
        return;
    }

    g.setColour(token("borda"));
    g.fillRect(rail - 1, kHeaderHeight, 1, getHeight() - kHeaderHeight);

    auto content = juce::Rectangle<int>{rail, kHeaderHeight, w - rail - 1, getHeight() - kHeaderHeight};
    g.setColour(token("fundo"));
    g.fillRect(content);
    if (showingPanel()) {
        return;  // o conteúdo da categoria desenha o próprio cabeçalho e o corpo
    }
    auto header = content.removeFromTop(kContentHeaderHeight);
    g.setColour(token("superficie"));
    g.fillRect(header);
    g.setColour(token("borda"));
    g.fillRect(header.removeFromBottom(1));
    g.setColour(token("texto"));
    g.setFont(fonts::title(16.0f));
    g.drawText(kCategories[static_cast<size_t>(selected_)].name, header.withTrimmedLeft(10), juce::Justification::centredLeft, true);

    if (listing()) {
        paintInstruments(g);
        return;
    }

    // Estado vazio, acima dos botões que resized() posicionou.
    const auto text = content.reduced(20, 0).toFloat();
    const int messageHeight = kMessageLines * messageLinesFor(text.getWidth(), narrow_);
    const float top = static_cast<float>(addFolder_.getY() - 16 - messageHeight - 10 - 20);
    g.setColour(token("texto"));
    g.setFont(fonts::title(text.getWidth() < 200.0f ? 15.0f : 18.0f));
    g.drawFittedText("Nada por aqui ainda", text.withY(top).withHeight(20.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    juce::AttributedString message;
    message.setJustification(juce::Justification::centredTop);
    const auto font = fonts::text(13.0f, 400);
    message.setLineSpacing(font.getHeightInPoints() * 1.45f - font.getHeight());
    message.append("Adicione uma pasta de samples ou procure seus plugins VST3.", font, token("texto-apoio"));
    message.draw(g, text.withY(top + 30.0f).withHeight(static_cast<float>(messageHeight) + 4.0f));
}

void Navigator::resized()
{
    const int w = getWidth();
    const int rail = railWidth();
    const bool labelled = open_ && !narrow_;
    edge_->setBounds(w - 6, 0, 6, getHeight());
    edge_->setVisible(open_);
    const int fieldWidth = w - 8 - 8 - 28 - 6;
    search_.setBounds(open_ ? juce::Rectangle<int>{40, 11, std::max(0, fieldWidth - 36), 26} : juce::Rectangle<int>{});
    search_.setVisible(open_);
    if (panel_ != nullptr) {
        panel_->setBounds(rail, kHeaderHeight, std::max(0, w - rail - 1), std::max(0, getHeight() - kHeaderHeight));
        panel_->setVisible(showingPanel());
    }
    toggle_.setBounds(open_ ? juce::Rectangle<int>{w - 36, 8, 28, 32} : juce::Rectangle<int>{(w - 32) / 2, 8, 32, 32});
    const int categoryHeight = labelled ? 48 : 38;
    int y = kHeaderHeight + 6;
    for (const auto& category : categories_) {
        category->setBounds(4, y, rail - 9, categoryHeight);
        y += categoryHeight + 2;
    }
    // Bloco centrado: título, texto e dois botões (vãos de 10 px; 6 px a mais antes do primeiro).
    const int contentWidth = w - rail - 1;
    const int messageHeight = kMessageLines * messageLinesFor(static_cast<float>(contentWidth - 40), narrow_);
    const int block = 20 + 10 + messageHeight + 16 + 34 + 10 + 34;
    const int areaTop = kHeaderHeight + kContentHeaderHeight;
    int buttonY = areaTop + (getHeight() - areaTop - block) / 2 + 20 + 10 + messageHeight + 16;
    for (auto* button : {&addFolder_, &scan_}) {
        const int width = std::min(button->preferredWidth(), contentWidth - 16);
        button->setBounds(rail + (contentWidth - width) / 2, buttonY, width, 34);
        buttonY += 44;
    }
}
}  // namespace daw::ui
