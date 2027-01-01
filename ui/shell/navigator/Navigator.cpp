#include "ui/shell/navigator/Navigator.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kHeaderHeight = 48;

juce::String utf(const char* value)
{
    return juce::String::fromUTF8(value);
}
}  // namespace

// Faixa na borda direita: cursor de redimensionar, arrasto muda a largura, duplo clique volta ao padrão.
class Navigator::Edge : public juce::Component {
public:
    explicit Edge(Navigator& owner) : owner_(owner) { setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); }

    void mouseDown(const juce::MouseEvent& e) override { owner_.beginEdgeDrag(e.getScreenX()); }
    void mouseDrag(const juce::MouseEvent& e) override { owner_.dragEdge(e.getScreenX()); }
    void mouseUp(const juce::MouseEvent&) override { owner_.endEdgeDrag(); }

    void mouseDoubleClick(const juce::MouseEvent&) override
    {
        if (owner_.onResetWidth) {
            owner_.onResetWidth();
        }
    }

private:
    Navigator& owner_;
};

// Menu de botão direito (mockup NavMenu): 216 px, linhas de 32, marcadores com cor. Cobre o navegador; clique fora fecha.
class Navigator::Menu : public juce::Component {
public:
    struct Item {
        juce::String label;
        int height = 32;
        int colour = 0;  // quadrado da cor
        bool checked = false;
        std::function<void()> action;  // vazio: título
    };

    Menu(std::vector<Item> items, juce::Point<int> at, std::function<void()> done)
        : items_(std::move(items)), at_(at), done_(std::move(done))
    {
    }

    juce::Rectangle<int> panel() const
    {
        int height = 14;
        for (const auto& item : items_) {
            height += item.height + 2;
        }
        return {std::clamp(at_.x, 4, std::max(4, getWidth() - 216 - 4)),
                std::clamp(at_.y, 4, std::max(4, getHeight() - height - 4)), 216, height - 2};
    }

    void paint(juce::Graphics& g) override
    {
        const auto area = panel();
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(area.toFloat(), 4.0f);
        g.setColour(token("borda"));
        g.drawRoundedRectangle(area.toFloat().reduced(0.5f), 4.0f, 1.0f);
        int y = area.getY() + 6;
        for (const auto& item : items_) {
            juce::Rectangle<int> row{area.getX() + 6, y, area.getWidth() - 12, item.height};
            const bool title = !item.action;
            auto inner = row.reduced(10, 0);
            if (item.colour != 0) {
                g.setColour(token("paleta-" + juce::String{item.colour}));
                g.fillRect(inner.getX(), row.getCentreY() - 5, 11, 11);
                inner.removeFromLeft(20);
            }
            nav::text(g, item.label, inner, title ? 12.0f : 13.0f, title ? 600 : 400,
                      token(title ? "texto-apoio" : "texto"));
            if (item.checked) {
                drawIcon(g, Icon::check, {static_cast<float>(row.getRight() - 22), static_cast<float>(row.getCentreY() - 6), 12.0f, 12.0f},
                         token("texto"));
            }
            y += item.height + 2;
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        int y = panel().getY() + 6;
        for (const auto& item : items_) {
            if (item.action && juce::Rectangle<int>{panel().getX(), y, panel().getWidth(), item.height}.contains(e.getPosition())) {
                const auto action = item.action;
                action();
                break;
            }
            y += item.height + 2;
        }
        done_();
    }

private:
    std::vector<Item> items_;
    juce::Point<int> at_;
    std::function<void()> done_;
};

Navigator::Navigator() : toggle_("Recolher ou abrir o navegador")
{
    toggle_.setWantsKeyboardFocus(false);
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
    search_.setIndents(0, 0);
    search_.setJustification(juce::Justification::centredLeft);
    search_.onTextChange = [this] {
        view_.query = search_.getText().toStdString();
        rebuild();
        if (onSearch) {
            onSearch(search_.getText());
        }
    };
    addAndMakeVisible(search_);

    rail_.onCategory = [this](int category) { select(category); };
    rail_.onCollection = [this](int colour) {
        view_.colour = colour;
        select(nav::collection);
    };
    rail_.onPlace = [this](int index) { showPlace(index); };
    rail_.onRemovePlace = [this](int index) {
        if (view_.category == nav::place) {
            view_.category = nav::samples;
        }
        data_.removePlace(index);
        rebuild();
    };
    rail_.onAddPlace = [this] { chooseFolder(); };
    content_.onPick = [this](int index) { pick(index); };
    content_.onDouble = [this](int index) { activate(index); };
    content_.onMenu = [this](int index, juce::Point<int> at) { openMenu(index, getLocalPoint(&content_, at)); };
    content_.onDrag = [this](int index, juce::Point<int> screen, bool released) {
        const auto& row = content_.rows()[static_cast<std::size_t>(index)];
        if (onDragInstrument && (row.kind == nav::Row::Kind::instrument || row.choice.source == InstrumentSource::vst)) {
            onDragInstrument(row.choice, screen, released);
        } else if (onDragEffect && !row.expandable
                   && (row.kind == nav::Row::Kind::effect || row.kind == nav::Row::Kind::plugin)) {
            onDragEffect(row, screen, released);
        }
    };
    content_.onCard = [this](int index) { card(index); };
    content_.onTag = [this](const std::string& tag) {
        if (view_.tags.erase(tag) == 0) {
            view_.tags.insert(tag);
        }
        rebuild();
    };
    content_.onClear = [this] {
        view_.tags.clear();
        setSearchText({});
        if (onSearch) {
            onSearch({});
        }
    };
    content_.onGroupBy = [this](bool maker) {
        view_.byMaker = maker;
        rebuild();
    };
    content_.onScan = [this] {
        if (onScanPlugins) {
            onScanPlugins();
        }
        rebuild();
    };
    content_.onAddPlace = [this] { chooseFolder(); };
    addAndMakeVisible(rail_);
    addChildComponent(content_);
    addChildComponent(footer_);
    edge_ = std::make_unique<Edge>(*this);
    addAndMakeVisible(*edge_);
    setLayout(true);
}

Navigator::~Navigator() = default;

void Navigator::connect(Backend& backend)
{
    data_.connect(backend);
    footer_.setPreview(backend.preview());
    rebuild();
}

void Navigator::reload()
{
    rebuild();
}

void Navigator::syncTarget()
{
    if (targetName && targetName() != target_) {
        rebuild();
    }
}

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
        const bool was = narrow();
        width_ = clamped;
        if (was != narrow()) {
            rebuild();
        }
        resized();
        repaint();
    }
}

void Navigator::beginEdgeDrag(int screenX)
{
    dragFromX_ = screenX;
    dragStartWidth_ = width_;
    dragging_ = true;
    repaint();
}

void Navigator::dragEdge(int screenX)
{
    if (onResize) {
        onResize(dragStartWidth_ + screenX - dragFromX_);
    }
}

void Navigator::endEdgeDrag()
{
    dragging_ = false;
    repaint();
    if (onResizeEnd) {
        onResizeEnd();
    }
}

void Navigator::showResizeHandle()
{
    dragging_ = true;
    repaint();
}

int Navigator::railWidth() const
{
    return !open_ || narrow() ? kRailWidth : 128;
}

void Navigator::setLayout(bool open)
{
    const bool changed = open != open_;
    open_ = open;
    toggle_.setParts({KeyButton::Part::ofIcon(open ? Icon::collapse : Icon::expand, 12.0f)});
    toggle_.setTooltip(open ? "Recolher navegador (Ctrl+B)" : "Abrir navegador (Ctrl+B)");
    if (!open) {
        footer_.stop();
        closeMenu();
    }
    if (changed) {
        rebuild();
    }
    resized();
    repaint();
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
    view_.query = text.toStdString();
    rebuild();
}

bool Navigator::showingPanel() const
{
    return open_ && panel_ != nullptr && view_.category == panelCategory_;
}

void Navigator::showCategory(int index)
{
    select(index);
}

void Navigator::showPlace(int index)
{
    view_.place = index;
    select(nav::place);
}

void Navigator::showInstruments(int selectedItem)
{
    select(nav::instruments);
    content_.select(selectedItem);
}

void Navigator::selectNamed(const juce::String& name)
{
    const auto& rows = content_.rows();
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        const auto& row = rows[static_cast<std::size_t>(i)];
        if (row.name == name) {
            content_.select(i);
            if (row.kind == nav::Row::Kind::sample) {
                footer_.setFile(row.file, false);
            }
            return;
        }
    }
}

void Navigator::openMenuNamed(const juce::String& name)
{
    selectNamed(name);
    if (content_.selected() >= 0) {
        openMenu(content_.selected(), {96, 480});
    }
}

void Navigator::select(int category)
{
    view_.category = category;
    closeMenu();
    content_.select(-1);
    search_.setTextToShowWhenEmpty(category == kTimbresCategory ? "Buscar timbre" : "Buscar", token("texto-apoio"));
    search_.repaint();
    rebuild();
    if (!open_ && onToggle) {
        onToggle();  // categoria no trilho recolhido abre o painel nela
    } else {
        resized();
        repaint();
    }
}

void Navigator::rebuild()
{
    static const char* const names[] = {"Todos", "Plugins VST", "Instrumentos", "Efeitos", "Timbres", "Samples", "Clipes",
                                        "Projetos"};
    nav::Rail::State rail;
    rail.category = view_.category;
    rail.colour = view_.colour;
    rail.place = view_.place;
    rail.collapsed = !open_;
    rail.labelled = open_ && !narrow();
    for (const auto& place : data_.places()) {
        rail.places.add(place.name);
    }
    rail_.setState(std::move(rail));

    nav::Content::Model model;
    if (open_ && view_.category != kTimbresCategory) {
        model.rows = data_.rows(view_);
        model.count = juce::String{data_.count()};
    }
    model.narrow = narrow();
    const bool tree = view_.category == nav::samples || view_.category == nav::place;
    model.tags = view_.category == nav::samples && !narrow();
    model.groups = view_.category == nav::plugins;
    model.byMaker = view_.byMaker;
    model.activeTags = view_.tags;
    model.query = view_.query;
    target_ = targetName ? targetName() : juce::String{};
    model.target = target_;
    // Larga: a coluna é "Nome"; estreita: o nome da categoria, que a coluna de ícones não mostra.
    model.column = "Nome";
    if (view_.category == nav::place && view_.place < static_cast<int>(data_.places().size())) {
        model.column = data_.places()[static_cast<std::size_t>(view_.place)].name;
    } else if (narrow() && view_.category < static_cast<int>(std::size(names))) {
        model.column = utf(names[view_.category]);
    }
    const bool hasSamples = tree || view_.category == nav::all || view_.category == nav::collection;
    content_.setModel(std::move(model));
    footer_.setWide(width_ >= 360);
    const bool footer = open_ && hasSamples && !content_.rows().empty();
    if (!footer) {
        footer_.stop();
    }
    footer_.setVisible(footer);
    resized();
}

void Navigator::pick(int index)
{
    const auto row = content_.rows()[static_cast<std::size_t>(index)];
    if (row.expandable) {
        if (view_.closed.erase(row.key) == 0) {
            view_.closed.insert(row.key);
        }
        rebuild();
        return;
    }
    content_.select(index);
    if (row.kind == nav::Row::Kind::sample) {
        footer_.setFile(row.file, true);
    }
}

void Navigator::activate(int index)
{
    const auto row = content_.rows()[static_cast<std::size_t>(index)];
    if (row.kind == nav::Row::Kind::instrument && onPlaceInstrument) {
        onPlaceInstrument(row.choice);
    } else if (row.kind == nav::Row::Kind::project && onOpenProject) {
        onOpenProject(row.file);
    } else if ((row.kind == nav::Row::Kind::effect || row.kind == nav::Row::Kind::plugin) && !row.expandable) {
        card(index);
    }
}

void Navigator::card(int index)
{
    const auto row = content_.rows()[static_cast<std::size_t>(index)];
    if (row.kind == nav::Row::Kind::instrument || row.choice.source == InstrumentSource::vst) {
        if (onCreateTrack) {
            onCreateTrack(row.choice);
        }
    } else if (row.kind == nav::Row::Kind::project) {
        if (onOpenProject) {
            onOpenProject(row.file);
        }
    } else if (onInsert) {
        onInsert(row);
    }
}

void Navigator::openMenu(int index, juce::Point<int> at)
{
    const auto row = content_.rows()[static_cast<std::size_t>(index)];
    content_.select(index);
    const auto change = [this, key = row.key](const library::Mark& mark) {
        data_.setMark(key, mark);
        rebuild();
    };
    std::vector<Menu::Item> items;
    if (row.kind == nav::Row::Kind::sample) {
        items.push_back({"Ouvir", 32, 0, false, [this, file = row.file] { footer_.setFile(file, true); }});
    }
    items.push_back({row.mark.favourite ? "Tirar dos favoritos" : utf("Pôr nos favoritos"), 32, 0, false,
                     [change, mark = row.mark] { change({!mark.favourite, mark.colour}); }});
    items.push_back({"Marcadores", 24, 0, false, {}});
    for (const auto& [name, colour] : {std::pair{"Peso", 20}, std::pair{"Clima", 14}, std::pair{"Vozes", 16}}) {
        items.push_back({name, 32, colour, row.mark.colour == colour,
                         [change, mark = row.mark, value = colour] { change({mark.favourite, mark.colour == value ? 0 : value}); }});
    }
    if (row.file != juce::File{}) {
        items.push_back({"Mostrar na pasta", 32, 0, false, [file = row.file] { file.revealToUser(); }});
    }
    menu_ = std::make_unique<Menu>(std::move(items), at, [this] {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<Navigator>{this}] {
            if (safe != nullptr) {
                safe->closeMenu();
            }
        });
    });
    menu_->setBounds(getLocalBounds());
    addAndMakeVisible(*menu_);
}

void Navigator::closeMenu()
{
    menu_.reset();
}

void Navigator::chooseFolder()
{
    chooser_ = std::make_unique<juce::FileChooser>("Adicionar pasta de samples", juce::File{}, juce::String{}, true);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this](const juce::FileChooser& chosen) {
                              const auto folder = chosen.getResult();
                              if (folder.isDirectory()) {
                                  data_.addPlace(folder);
                                  showPlace(static_cast<int>(data_.places().size()) - 1);
                              }
                          });
}

void Navigator::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    if (open_) {
        const auto field = juce::Rectangle<float>{7.5f, 8.0f, static_cast<float>(getWidth() - 1) - 15.0f - 34.0f, 32.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(field, 2.0f);
        g.setColour(token(view_.query.empty() ? "borda" : "selecao"));
        g.drawRoundedRectangle(field.reduced(0.5f), 2.0f, 1.0f);
        drawIcon(g, Icon::search, {field.getX() + 10.0f, field.getY() + 9.0f, 14.0f, 14.0f}, token("texto-apoio"));
    }
    g.setColour(token("borda"));
    g.fillRect(0, kHeaderHeight - 1, getWidth(), 1);
    g.fillRect(getWidth() - 1, 0, 1, getHeight());
}

void Navigator::paintOverChildren(juce::Graphics& g)
{
    if (!open_ || !dragging_) {
        return;
    }
    g.setColour(token("lampada"));
    g.fillRect(getWidth() - 3, 0, 3, getHeight());
    const auto label = juce::String{width_} + " px";
    const int width = nav::textWidth(label, 12.0f, 700) + 18;
    const juce::Rectangle<int> tip{getWidth() - 12 - width, 60, width, 24};
    nav::box(g, tip.toFloat(), "destaque");
    nav::text(g, label, tip, 12.0f, 700, token("destaque-texto"), juce::Justification::centred);
}

void Navigator::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int rail = railWidth();
    edge_->setBounds(w - 7, 0, 7, h);
    edge_->setVisible(open_);
    const int field = w - 1 - 15 - 34;
    search_.setBounds(open_ ? juce::Rectangle<int>{40, 10, std::max(0, field - 40), 28} : juce::Rectangle<int>{});
    search_.setVisible(open_);
    toggle_.setBounds(open_ ? juce::Rectangle<int>{w - 1 - 8 - 28, 8, 28, 32} : juce::Rectangle<int>{(w - 29) / 2, 8, 28, 32});
    rail_.setBounds(0, kHeaderHeight, rail, std::max(0, h - kHeaderHeight));
    const juce::Rectangle<int> panel{rail, kHeaderHeight, std::max(0, w - rail - 1), std::max(0, h - kHeaderHeight)};
    const int footer = footer_.isVisible() ? nav::Footer::kHeight : 0;
    content_.setBounds(panel.withTrimmedBottom(footer));
    content_.setVisible(open_ && !showingPanel());
    footer_.setBounds(panel.getX(), panel.getBottom() - footer, panel.getWidth(), footer);
    if (panel_ != nullptr) {
        panel_->setBounds(panel);
        panel_->setVisible(showingPanel());
    }
    if (menu_ != nullptr) {
        menu_->setBounds(getLocalBounds());
    }
}
}  // namespace daw::ui
