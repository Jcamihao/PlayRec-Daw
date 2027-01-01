#include "ui/shell/timbres/TimbresPanel.h"

#include "core/Error.h"
#include "ui/shell/timbres/TimbreDialogRules.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kBand = 66;          // cabeçalho: "Nome ▲" com a contagem e os botões (a faixa começa em 48 px)
constexpr int kTitleTop = 6;
constexpr int kTitleHeight = 22;
constexpr int kButtonsTop = 34;    // Favoritos e + Salvar
constexpr int kButtonHeight = 24;
constexpr int kListTop = 70;
constexpr int kGroupHeight = 26;
constexpr int kRowHeight = 26;
constexpr int kIndent = 22;        // nome do timbre; a seta do grupo fica em x 10
constexpr int kScrollbar = 10;
constexpr int kPluginHeight = 22;
constexpr int kApplyHeight = 30;
constexpr int kChainBase = 53;     // título, subtítulo e espaço até a primeira linha da cadeia
constexpr int kMissingNote = 40;   // texto de "o resto funciona" (duas linhas)
enum MenuPick { pickApply = 1, pickFavourite, pickRename, pickDelete };

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str(), static_cast<int>(text.size()));
}

juce::Rectangle<int> starRect(juce::Rectangle<int> row)
{
    return {row.getRight() - 24, row.getY() + 2, 22, 22};
}

bool pluginMissing(const TimbrePlugin& plugin)
{
    return plugin.missing || !plugin.missingFile.empty();
}

int chainHeightFor(const TimbreInfo& timbre)
{
    const int missing = daw::anyMissing(timbre.plugins) ? kMissingNote : 0;
    return kChainBase + static_cast<int>(timbre.plugins.size()) * kPluginHeight + missing + 8 + kApplyHeight + 10;
}
}  // namespace

class TimbresPanel::Body : public juce::Component {
public:
    explicit Body(TimbresPanel& owner) : owner_(owner) {}
    void paint(juce::Graphics& g) override { owner_.paintList(g); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        owner_.grabKeyboardFocus();
        owner_.clickList(e.getPosition(), false, e.mods.isPopupMenu());
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override { owner_.clickList(e.getPosition(), true, false); }
    void mouseDrag(const juce::MouseEvent& e) override { owner_.dragList(e); }
    void mouseUp(const juce::MouseEvent& e) override { owner_.releaseList(e); }

private:
    TimbresPanel& owner_;
};

TimbresPanel::TimbresPanel(ITimbres& timbres) : timbres_(timbres), body_(std::make_unique<Body>(*this))
{
    setWantsKeyboardFocus(true);
    favourites_.setParts({KeyButton::Part::ofIcon(Icon::star, 12.0f), KeyButton::Part::ofText("Favoritos")});
    favourites_.setPadding(8);
    favourites_.setTextPx(12.0f);
    favourites_.setWantsKeyboardFocus(false);
    favourites_.onClick = [this] {
        state_.favoritesOnly = !state_.favoritesOnly;
        rebuild();
    };
    save_.setParts({KeyButton::Part::ofText("+ Salvar")});
    save_.setPadding(10);
    save_.setTextPx(12.0f);
    save_.setWantsKeyboardFocus(false);
    save_.onClick = [this] {
        if (onSave) {
            onSave();
        }
    };
    apply_.setPadding(10);
    apply_.setTextPx(13.0f);
    apply_.setRole(KeyButton::Role::solid);
    apply_.setWantsKeyboardFocus(false);
    apply_.onClick = [this] {
        if (chain_ && onApply) {
            onApply(selected_);
        }
    };
    menuButton_.setParts({KeyButton::Part::ofText("...")});
    menuButton_.setPadding(6);
    menuButton_.setTextPx(13.0f);
    menuButton_.setRole(KeyButton::Role::normal);
    menuButton_.setWantsKeyboardFocus(false);
    menuButton_.onClick = [this] {
        if (chain_) {
            openMenu(selected_, {menuButton_.getX() - 170, menuButton_.getY() - 150});
        }
    };

    for (auto* button : {&favourites_, &save_, &apply_, &menuButton_}) {
        addAndMakeVisible(*button);
    }
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarThickness(kScrollbar);
    addAndMakeVisible(viewport_);
}

TimbresPanel::~TimbresPanel()
{
    closeMenu();
    retired_.clear();
}

void TimbresPanel::visibilityChanged()
{
    if (isShowing()) {
        refresh();
    }
}

void TimbresPanel::refresh()
{
    all_ = timbres_.list();
    const bool kept = std::any_of(all_.begin(), all_.end(), [this](const TimbreInfo& t) { return t.id == selected_; });
    if (!kept) {
        selected_.clear();
    }
    refreshUse();
    rebuild();
}

void TimbresPanel::refreshUse()
{
    trackTimbre_.clear();
    trackModified_ = false;
    blocked_.clear();
    if (!track_) {
        return;
    }
    if (const auto state = timbres_.onTrack(*track_); state.ok()) {
        trackTimbre_ = state.value().id;
        trackModified_ = state.value().modified;
    }
}

void TimbresPanel::setTrack(std::optional<Id> track, const juce::String& name)
{
    if (track == track_ && name == trackName_) {
        return;  // só relê quando a faixa muda: não a cada quadro
    }
    track_ = track;
    trackName_ = name;
    refreshUse();
    refreshBlocked();
    resized();
    repaint();
}

void TimbresPanel::openMenuNamed(const juce::String& name)
{
    for (const auto& hit : hits_) {
        if (hit.kind != Kind::row) {
            continue;
        }
        const auto& timbre = groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)];
        if (utf(timbre.name) == name) {
            openMenu(timbre.id, {100, hit.bounds.getBottom() - viewport_.getViewPositionY() + kListTop});
            return;
        }
    }
}

void TimbresPanel::renameNamed(const juce::String& name)
{
    for (const auto& timbre : all_) {
        if (utf(timbre.name) == name) {
            beginRename(timbre.id);
            return;
        }
    }
}

void TimbresPanel::setSearch(const juce::String& text)
{
    state_.search = text.toStdString();
    rebuild();
}

void TimbresPanel::setFavoritesOnly(bool on)
{
    state_.favoritesOnly = on;
    rebuild();
}

void TimbresPanel::selectNamed(const juce::String& name)
{
    for (const auto& timbre : all_) {
        if (utf(timbre.name) == name) {
            selected_ = timbre.id;
        }
    }
    rebuild();
}

bool TimbresPanel::applicable() const
{
    return chain_ && track_ && blocked_.empty() && !(chain_->id == trackTimbre_ && !trackModified_);
}

void TimbresPanel::refreshBlocked()
{
    blocked_.clear();
    if (!chain_ || !track_) {
        return;
    }
    if (const auto plan = timbres_.preview(chain_->id, *track_); plan.ok()) {
        blocked_ = plan.value().blocked;
    }
}

void TimbresPanel::dragList(const juce::MouseEvent& e)
{
    if (pressed_.empty() || !onDrag) {
        return;
    }
    dragging_ = dragging_ || e.getDistanceFromDragStart() >= 4;
    if (!dragging_) {
        return;
    }
    for (const auto& timbre : all_) {
        if (timbre.id == pressed_) {
            onDrag(pressed_, utf(timbre.name), e.getScreenPosition());
            return;
        }
    }
}

void TimbresPanel::releaseList(const juce::MouseEvent& e)
{
    const auto id = pressed_;
    const bool dragged = dragging_;
    pressed_.clear();
    dragging_ = false;
    if (dragged && !id.empty() && onDrop) {
        onDrop(id, e.getScreenPosition());
    }
}

void TimbresPanel::cancelDrag()
{
    pressed_.clear();
    dragging_ = false;
    if (onDragCancel) {
        onDragCancel();
    }
}

void TimbresPanel::mouseDown(const juce::MouseEvent& e)
{
    if (menu_ && e.eventComponent != menu_.get() && !menu_->isParentOf(e.eventComponent) && e.eventComponent != &menuButton_) {
        closeMenu();
    }
}

int TimbresPanel::bodyWidth() const
{
    return std::max(0, getWidth() - kScrollbar);
}

void TimbresPanel::rebuild()
{
    const auto shown = timbres::visibleTimbres(all_, state_);
    shownCount_ = static_cast<int>(shown.size());
    groups_ = timbres::groupsOf(all_, state_, collapsed_);
    empty_ = timbres::emptyStateOf(all_.size(), shown.size(), state_);

    chain_.reset();
    for (const auto& timbre : shown) {
        if (timbre.id == selected_) {
            chain_ = timbre;
            break;
        }
    }

    switch (empty_) {
        case timbres::Empty::noTimbres:
            emptyTitle_ = juce::String::fromUTF8("Nenhum timbre ainda");
            emptyText_ = juce::String::fromUTF8("Monte uma cadeia numa faixa e salve aqui para usar de novo.");
            emptyAction_ = juce::String::fromUTF8("Salvar a cadeia da faixa");
            break;
        case timbres::Empty::noSearch:
            emptyTitle_ = juce::String::fromUTF8("Nenhum timbre com “") + utf(state_.search) + juce::String::fromUTF8("”");
            emptyText_ = state_.favoritesOnly ? juce::String::fromUTF8("O filtro Favoritos também está ligado.")
                                              : juce::String::fromUTF8("A busca procura no nome do timbre.");
            emptyAction_ = juce::String::fromUTF8("Limpar");
            break;
        case timbres::Empty::noFavorites:
            emptyTitle_ = juce::String::fromUTF8("Nenhum favorito");
            emptyText_ = juce::String::fromUTF8("Clique na estrela de um timbre para ele aparecer aqui.");
            emptyAction_ = juce::String::fromUTF8("Mostrar todos");
            break;
        case timbres::Empty::none:
            break;
    }
    favourites_.setRole(state_.favoritesOnly ? KeyButton::Role::on : KeyButton::Role::normal);
    refreshBlocked();
    resized();
    repaint();
}

void TimbresPanel::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    chainHeight_ = chain_ ? chainHeightFor(*chain_) + (!blocked_.empty() && !daw::anyMissing(chain_->plugins) ? kMissingNote : 0) : 0;
    const int saveWidth = 74;
    const int favWidth = 84;
    save_.setBounds(w - 8 - saveWidth, kButtonsTop, saveWidth, kButtonHeight);
    favourites_.setBounds(8, kButtonsTop, favWidth, kButtonHeight);
    viewport_.setBounds(0, kListTop, w, std::max(0, h - kListTop - chainHeight_));
    const int top = h - chainHeight_;
    menuButton_.setBounds(w - 8 - 26, top + 9, 26, 24);
    menuButton_.setVisible(chain_.has_value());
    apply_.setBounds(10, h - 10 - kApplyHeight, std::max(0, w - 20), kApplyHeight);
    if (!track_ || trackName_.isEmpty()) {
        apply_.setParts({KeyButton::Part::ofText("Aplicar")});
        apply_.setRole(KeyButton::Role::disabled);
    } else if (!blocked_.empty()) {
        apply_.setParts({KeyButton::Part::ofText("Aplicar em " + trackName_)});
        apply_.setRole(KeyButton::Role::disabled);
    } else if (chain_ && chain_->id == trackTimbre_ && !trackModified_) {
        apply_.setParts({KeyButton::Part::ofText("Em uso em " + trackName_)});
        apply_.setRole(KeyButton::Role::disabled);
    } else {
        apply_.setParts({KeyButton::Part::ofText("Aplicar em " + trackName_)});
        apply_.setRole(KeyButton::Role::solid);
    }
    apply_.setVisible(chain_.has_value());
    layoutList();
}

void TimbresPanel::layoutList()
{
    hits_.clear();
    const int width = bodyWidth();
    int y = 0;
    if (empty_ != timbres::Empty::none) {
        const int actionWidth = static_cast<int>(fonts::text(13.0f, 600).getStringWidthFloat(emptyAction_)) + 28;
        hits_.push_back({Kind::action, {(width - actionWidth) / 2, 124, actionWidth, kButtonHeight + 4}, -1, -1});
        listHeight_ = 0;
    } else {
        for (int g = 0; g < static_cast<int>(groups_.size()); ++g) {
            hits_.push_back({Kind::group, {0, y, width, kGroupHeight}, g, -1});
            y += kGroupHeight;
            if (!groups_[static_cast<std::size_t>(g)].open) {
                continue;
            }
            const auto& shown = groups_[static_cast<std::size_t>(g)].shown;
            for (int i = 0; i < static_cast<int>(shown.size()); ++i) {
                const juce::Rectangle<int> row{0, y, width, kRowHeight};
                hits_.push_back({Kind::row, row, g, i});
                hits_.push_back({Kind::star, starRect(row), g, i});
                y += kRowHeight;
            }
        }
        listHeight_ = y;
    }
    body_->setSize(width, std::max(listHeight_, viewport_.getHeight()));
    body_->repaint();
}

void TimbresPanel::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    paintHeader(g);
    if (chain_) {
        paintChain(g);
    }
}

void TimbresPanel::paintHeader(juce::Graphics& g) const
{
    const int w = getWidth();
    g.setColour(token("superficie"));
    g.fillRect(0, 0, w, kBand);
    g.setColour(token("borda"));
    g.fillRect(0, kBand - 1, w, 1);
    g.setColour(token("texto"));
    g.setFont(fonts::text(12.0f, 600));
    g.drawText("Nome", juce::Rectangle<int>{8, kTitleTop, 60, kTitleHeight}, juce::Justification::centredLeft, false);
    juce::Path arrow;
    arrow.addTriangle(52.0f, 14.0f, 56.0f, 20.0f, 48.0f, 20.0f);
    g.setColour(token("texto-apoio"));
    g.fillPath(arrow);
    g.setFont(fonts::text(12.0f, 500));
    g.drawText(juce::String{shownCount_}, juce::Rectangle<int>{w - 40, kTitleTop, 32, kTitleHeight}, juce::Justification::centredRight, false);
}

void TimbresPanel::paintChain(juce::Graphics& g) const
{
    const auto& timbre = *chain_;
    const int w = getWidth();
    const int top = getHeight() - chainHeight_;
    g.setColour(token("superficie"));
    g.fillRect(0, top, w, chainHeight_);
    g.setColour(token("borda"));
    g.fillRect(0, top, w, 1);

    g.setColour(token("texto"));
    g.setFont(fonts::text(14.0f, 600));
    g.drawFittedText(utf(timbre.name), {10, top + 9, w - 46, 20}, juce::Justification::centredLeft, 1, 0.9f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    const auto sub = utf(timbre.group) + ", " + juce::String(static_cast<int>(timbre.plugins.size())) + " plugins";
    g.drawFittedText(sub, {10, top + 31, w - 20, 16}, juce::Justification::centredLeft, 1, 0.9f);

    int y = top + kChainBase;
    for (std::size_t i = 0; i < timbre.plugins.size(); ++i) {
        const auto& plugin = timbre.plugins[i];
        const juce::Rectangle<int> line{8, y, std::max(0, w - 16), kPluginHeight};
        g.setColour(token(pluginMissing(plugin) ? "aviso-fundo" : "campo"));
        g.fillRect(line);
        g.setColour(token(pluginMissing(plugin) ? "aviso" : "texto-apoio"));
        g.setFont(fonts::text(11.0f, 500));
        g.drawText(juce::String{static_cast<int>(i + 1)}, line.withWidth(16).translated(2, 0), juce::Justification::centred, false);
        g.setColour(token("texto"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(utf(timbres::pluginName(plugin)), line.withTrimmedLeft(22).withTrimmedRight(pluginMissing(plugin) ? 56 : 4),
                         juce::Justification::centredLeft, 1, 0.9f);
        if (pluginMissing(plugin)) {
            g.setColour(token("aviso"));
            g.setFont(fonts::text(11.0f, 600));
            g.drawText("Ausente", line.withTrimmedRight(6), juce::Justification::centredRight, false);
        }
        y += kPluginHeight;
    }
    // nota: por que não entra na faixa (instrumento em faixa de áudio, gravação) ou o que falta
    const juce::String note = !blocked_.empty()
                                  ? (timbre.instrument ? juce::String::fromUTF8("Tem instrumento: só entra em faixa MIDI.") : utf(blocked_))
                              : daw::anyMissing(timbre.plugins)
                                  ? juce::String::fromUTF8("O resto funciona. No lugar do ausente, o som passa direto.")
                                  : juce::String{};
    if (note.isNotEmpty()) {
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(note, {10, y + 8, w - 20, 32},
                         juce::Justification::topLeft, 2, 0.9f);
    }
}

void TimbresPanel::paintList(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    if (empty_ != timbres::Empty::none) {
        const int width = bodyWidth() - 24;
        g.setColour(token("texto"));
        g.setFont(fonts::title(15.0f));
        g.drawFittedText(emptyTitle_, {12, 36, width, 40}, juce::Justification::centred, 2, 0.8f);
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(13.0f, 400));
        g.drawFittedText(emptyText_, {12, 80, width, 36}, juce::Justification::centredTop, 2, 0.9f);
    }
    for (const auto& hit : hits_) {
        if (hit.kind == Kind::group) {
            const auto& group = groups_[static_cast<std::size_t>(hit.group)];
            const auto b = hit.bounds.toFloat();
            const float cx = b.getX() + 13.0f;
            const float cy = b.getCentreY();
            juce::Path arrow;
            if (group.open) {
                arrow.startNewSubPath(cx - 4.0f, cy - 2.0f);
                arrow.lineTo(cx, cy + 2.5f);
                arrow.lineTo(cx + 4.0f, cy - 2.0f);
            } else {
                arrow.startNewSubPath(cx - 2.0f, cy - 4.0f);
                arrow.lineTo(cx + 2.5f, cy);
                arrow.lineTo(cx - 2.0f, cy + 4.0f);
            }
            g.setColour(token("texto-apoio"));
            g.strokePath(arrow, juce::PathStrokeType{1.6f});
            g.setColour(token("texto"));
            g.setFont(fonts::text(12.0f, 600));
            g.drawText(utf(group.name), hit.bounds.withTrimmedLeft(kIndent - 4), juce::Justification::centredLeft, true);
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::text(12.0f, 500));
            g.drawText(juce::String(static_cast<int>(group.shown.size())), hit.bounds.withTrimmedRight(12),
                       juce::Justification::centredRight, false);
        } else if (hit.kind == Kind::row) {
            const auto& timbre = groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)];
            const bool selected = timbre.id == selected_;
            const bool missing = daw::anyMissing(timbre.plugins);
            if (selected) {
                g.setColour(token("controle-ativo"));
                g.fillRect(hit.bounds.reduced(4, 0));
            }
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, selected ? 600 : 500));
            const int textLeft = kIndent + (missing ? 16 : 0);
            const int textRight = hit.bounds.getRight() - 30;
            if (missing) {
                drawIcon(g, Icon::warning, {static_cast<float>(kIndent), hit.bounds.getY() + 6.0f, 13.0f, 13.0f}, token("aviso"));
            }
            g.drawFittedText(utf(timbre.name), {textLeft, hit.bounds.getY(), std::max(0, textRight - textLeft), hit.bounds.getHeight()},
                             juce::Justification::centredLeft, 1, 0.9f);
            drawIcon(g, timbre.favorite ? Icon::star : Icon::starLine, starRect(hit.bounds).toFloat().reduced(3.0f),
                     timbre.favorite || selected ? token("texto") : token("texto-apoio"));
        } else if (hit.kind == Kind::action) {
            g.setColour(token("controle"));
            g.fillRoundedRectangle(hit.bounds.toFloat(), 2.0f);
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, 600));
            g.drawText(emptyAction_, hit.bounds, juce::Justification::centred, true);
        }
    }
}

void TimbresPanel::clickList(juce::Point<int> at, bool twice, bool popup)
{
    closeMenu();
    endRename(true);
    pressed_.clear();
    dragging_ = false;
    // Estrela vem depois da linha na lista: procura de trás para a frente.
    for (auto it = hits_.rbegin(); it != hits_.rend(); ++it) {
        if (!it->bounds.contains(at)) {
            continue;
        }
        const auto& hit = *it;
        if (hit.kind == Kind::group) {
            const auto name = groups_[static_cast<std::size_t>(hit.group)].name;
            if (timbres::isCollapsed(collapsed_, name)) {
                collapsed_.erase(std::remove(collapsed_.begin(), collapsed_.end(), name), collapsed_.end());
            } else {
                collapsed_.push_back(name);
            }
            rebuild();
        } else if (hit.kind == Kind::star) {
            const auto& timbre = groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)];
            setFavourite(timbre.id, !timbre.favorite);
        } else if (hit.kind == Kind::row) {
            const auto id = groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)].id;
            selected_ = id;
            pressed_ = popup || twice ? std::string{} : id;
            rebuild();  // a cadeia mostrada muda; o som não
            if (twice && onApply && applicable()) {
                onApply(id);
            } else if (popup) {
                openMenu(id, {viewport_.getX() + 8, viewport_.getY() + hit.bounds.getBottom() - viewport_.getViewPositionY()});
            }
        } else {
            runEmptyAction();
        }
        return;
    }
}

void TimbresPanel::setFavourite(const std::string& id, bool favourite)
{
    const auto status = timbres_.setFavorite(id, favourite);
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
    refresh();
    if (onChanged) {
        onChanged();
    }
}

void TimbresPanel::runEmptyAction()
{
    switch (empty_) {
        case timbres::Empty::noSearch:
            state_.search.clear();
            state_.favoritesOnly = false;
            if (onClearSearch) {
                onClearSearch();
            }
            rebuild();
            break;
        case timbres::Empty::noFavorites:
            state_.favoritesOnly = false;
            rebuild();
            break;
        case timbres::Empty::noTimbres:
            if (onSave) {
                onSave();
            }
            break;
        case timbres::Empty::none:
            break;
    }
}

void TimbresPanel::moveSelection(int step)
{
    std::vector<std::string> ids;
    for (const auto& group : groups_) {
        if (!group.open) {
            continue;
        }
        for (const auto& timbre : group.shown) {
            ids.push_back(timbre.id);
        }
    }
    if (ids.empty()) {
        return;
    }
    const auto at = std::find(ids.begin(), ids.end(), selected_);
    const int current = at == ids.end() ? -1 : static_cast<int>(at - ids.begin());
    const int next = std::clamp(current + step, 0, static_cast<int>(ids.size()) - 1);
    selected_ = ids[static_cast<std::size_t>(next)];
    rebuild();
}

bool TimbresPanel::keyPressed(const juce::KeyPress& key)
{
    if (dragging_ && key.isKeyCode(juce::KeyPress::escapeKey)) {
        cancelDrag();
        return true;
    }
    if (!renaming_.empty()) {
        return false;  // o campo de renomear trata o teclado
    }
    if (key.isKeyCode(juce::KeyPress::escapeKey) && menu_ && menu_->isVisible()) {
        closeMenu();
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::returnKey)) {
        if (applicable() && onApply) {
            onApply(selected_);
        }
        return true;
    }
    if (key.getKeyCode() == juce::KeyPress::F2Key) {
        if (!selected_.empty()) {
            beginRename(selected_);
        }
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::deleteKey)) {
        if (!selected_.empty() && onDelete) {
            onDelete(selected_);
        }
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::upKey)) {
        moveSelection(-1);
        return true;
    }
    if (key.isKeyCode(juce::KeyPress::downKey)) {
        moveSelection(1);
        return true;
    }
    return false;
}

void TimbresPanel::openMenu(const std::string& id, juce::Point<int> topLeft)
{
    const auto found = std::find_if(all_.begin(), all_.end(), [&id](const TimbreInfo& t) { return t.id == id; });
    if (found == all_.end()) {
        return;
    }
    closeMenu();
    retired_.clear();
    const bool applies = track_ && !(id == trackTimbre_ && !trackModified_);
    std::vector<MenuRow> rows{
        {0, utf(found->name), {}, false},
        {pickApply, "Aplicar em " + trackName_, {}, applies},
        {pickFavourite, found->favorite ? juce::String::fromUTF8("Tirar dos favoritos") : juce::String::fromUTF8("Favoritar"), {}, true},
        {0, {}, {}, true, false, true},
        {pickRename, "Renomear", "F2", true},
        {pickDelete, "Apagar", "Del", true},
    };
    menu_ = std::make_unique<MenuList>();
    menu_->setRows(rows);
    menu_->onPick = [this, id](int pick) {
        closeMenu();
        if (pick == pickApply && onApply) {
            onApply(id);
        } else if (pick == pickFavourite) {
            const auto timbre = std::find_if(all_.begin(), all_.end(), [&id](const TimbreInfo& t) { return t.id == id; });
            if (timbre != all_.end()) {
                setFavourite(id, !timbre->favorite);
            }
        } else if (pick == pickRename) {
            beginRename(id);
        } else if (pick == pickDelete && onDelete) {
            onDelete(id);
        }
    };
    // O menu sai do painel: é filho da janela, como no mockup (ele passa por cima da timeline).
    auto* host = getTopLevelComponent();
    const auto origin = host->getLocalPoint(this, topLeft);
    const int height = menu_->preferredHeight();
    const int x = std::clamp(origin.x, 0, std::max(0, host->getWidth() - MenuList::kWidth));
    const int y = std::clamp(origin.y, 0, std::max(0, host->getHeight() - height));
    host->addAndMakeVisible(*menu_);
    menu_->setBounds(x, y, MenuList::kWidth, height);
    menu_->toFront(false);
    juce::Desktop::getInstance().addGlobalMouseListener(this);
    menuFor_ = id;
    resized();
}

void TimbresPanel::closeMenu()
{
    if (menu_) {
        juce::Desktop::getInstance().removeGlobalMouseListener(this);
        if (auto* parent = menu_->getParentComponent()) {
            parent->removeChildComponent(menu_.get());
        }
        retired_.push_back(std::move(menu_));
        menuFor_.clear();
    }
}

void TimbresPanel::beginRename(const std::string& id)
{
    closeMenu();
    const auto found = std::find_if(all_.begin(), all_.end(), [&id](const TimbreInfo& t) { return t.id == id; });
    if (found == all_.end()) {
        return;
    }
    const auto row = std::find_if(hits_.begin(), hits_.end(), [&](const Hit& hit) {
        return hit.kind == Kind::row && groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)].id == id;
    });
    if (row == hits_.end()) {
        return;  // o timbre não está na lista (grupo recolhido ou filtrado)
    }
    if (!rename_) {
        rename_ = std::make_unique<juce::TextEditor>();
        rename_->setFont(fonts::text(13.0f, 600));
        rename_->setColour(juce::TextEditor::backgroundColourId, token("campo"));
        rename_->setColour(juce::TextEditor::outlineColourId, token("destaque"));
        rename_->setColour(juce::TextEditor::focusedOutlineColourId, token("destaque"));
        rename_->setColour(juce::TextEditor::textColourId, token("texto"));
        rename_->setIndents(kIndent - 4, 2);
        rename_->onReturnKey = [this] { endRename(true); };
        rename_->onEscapeKey = [this] { endRename(false); };
        rename_->onFocusLost = [this] { endRename(true); };
        body_->addAndMakeVisible(*rename_);
    }
    renaming_ = id;
    rename_->setText(utf(found->name), juce::dontSendNotification);
    rename_->setBounds(row->bounds.reduced(4, 1));
    rename_->setVisible(true);
    rename_->grabKeyboardFocus();
    rename_->selectAll();
}

void TimbresPanel::endRename(bool commit)
{
    if (renaming_.empty()) {
        return;
    }
    const auto id = renaming_;
    renaming_.clear();
    const auto text = rename_->getText();
    rename_->setVisible(false);
    grabKeyboardFocus();
    if (!commit) {
        return;
    }
    const auto clean = cleanTimbreName(text.toStdString());
    const auto current = std::find_if(all_.begin(), all_.end(), [&id](const TimbreInfo& t) { return t.id == id; });
    if (!clean || current == all_.end() || current->name == *clean) {
        return;
    }
    if (const auto* same = timbres::sameName(all_, *clean); same != nullptr && same->id != id) {
        if (onStatus) {
            onStatus(daw::Error{"Já existe um timbre com este nome. O nome antigo ficou."});
        }
        return;
    }
    const auto status = timbres_.rename(id, *clean);
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
    refresh();
    if (onChanged) {
        onChanged();
    }
}
}  // namespace daw::ui
