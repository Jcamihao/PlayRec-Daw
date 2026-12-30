#include "ui/shell/timbres/TimbresPanel.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kBand = 34;          // "Nome ▲" e a contagem (a faixa do navegador começa em 48 px)
constexpr int kButtonsTop = 34;    // Favoritos e + Salvar
constexpr int kButtonHeight = 22;
constexpr int kListTop = 65;
constexpr int kGroupHeight = 26;
constexpr int kRowHeight = 26;
constexpr int kIndent = 22;        // nome do timbre; a seta do grupo fica em x 10
constexpr int kScrollbar = 10;
constexpr int kPluginHeight = 22;
constexpr int kApplyHeight = 30;
constexpr int kChainBase = 53;     // título, subtítulo e espaço até a primeira linha da cadeia
constexpr int kMissingNote = 40;   // texto de "o resto funciona" (duas linhas)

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
    void mouseDown(const juce::MouseEvent& e) override { owner_.clickList(e.getPosition()); }

private:
    TimbresPanel& owner_;
};

TimbresPanel::TimbresPanel(ITimbres& timbres) : timbres_(timbres), body_(std::make_unique<Body>(*this))
{
    favourites_.setParts({KeyButton::Part::ofIcon(Icon::star, 12.0f), KeyButton::Part::ofText("Favoritos")});
    favourites_.setTooltip(juce::String::fromUTF8("Mostrar só os favoritos"));
    favourites_.setPadding(8);
    favourites_.setTextPx(12.0f);
    favourites_.onClick = [this] {
        state_.favoritesOnly = !state_.favoritesOnly;
        rebuild();
    };
    save_.setParts({KeyButton::Part::ofText("+ Salvar")});
    save_.setPadding(10);
    save_.setTextPx(12.0f);
    save_.onClick = [this] {
        if (onSave) {
            onSave();
        }
    };
    apply_.setPadding(10);
    apply_.setTextPx(13.0f);
    apply_.setRole(KeyButton::Role::solid);
    apply_.onClick = [this] {
        if (onApply) {
            onApply();
        }
    };
    menu_.setParts({KeyButton::Part::ofText("...")});
    menu_.setPadding(6);
    menu_.setTextPx(13.0f);
    menu_.setRole(KeyButton::Role::normal);

    for (auto* button : {&favourites_, &save_, &apply_, &menu_}) {
        addAndMakeVisible(*button);
    }
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarThickness(kScrollbar);
    addAndMakeVisible(viewport_);
}

TimbresPanel::~TimbresPanel() = default;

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
    rebuild();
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

void TimbresPanel::setTrackName(const juce::String& track)
{
    trackName_ = track;
    resized();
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
            emptyTitle_ = "Nenhum timbre ainda";
            emptyText_ = "Monte uma cadeia numa faixa e salve aqui para usar de novo.";
            emptyAction_ = "Salvar a cadeia da faixa";
            break;
        case timbres::Empty::noSearch:
            emptyTitle_ = juce::String::fromUTF8("Nenhum timbre com “") + utf(state_.search) + juce::String::fromUTF8("”");
            emptyText_ = state_.favoritesOnly ? juce::String::fromUTF8("O filtro Favoritos também está ligado.")
                                              : juce::String::fromUTF8("A busca procura no nome do timbre.");
            emptyAction_ = "Limpar";
            break;
        case timbres::Empty::noFavorites:
            emptyTitle_ = "Nenhum favorito";
            emptyText_ = "Clique na estrela de um timbre para ele aparecer aqui.";
            emptyAction_ = "Mostrar todos";
            break;
        case timbres::Empty::none:
            break;
    }
    favourites_.setRole(state_.favoritesOnly ? KeyButton::Role::on : KeyButton::Role::normal);
    resized();
    repaint();
}

void TimbresPanel::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    chainHeight_ = chain_ ? chainHeightFor(*chain_) : 0;
    const int saveWidth = 74;
    const int favWidth = 84;
    save_.setBounds(w - 8 - saveWidth, kButtonsTop, saveWidth, kButtonHeight);
    favourites_.setBounds(save_.getX() - 6 - favWidth, kButtonsTop, favWidth, kButtonHeight);
    viewport_.setBounds(0, kListTop, w, std::max(0, h - kListTop - chainHeight_));
    const int top = h - chainHeight_;
    menu_.setBounds(w - 8 - 26, top + 9, 26, 24);
    menu_.setVisible(chain_.has_value());
    apply_.setBounds(10, h - 10 - kApplyHeight, std::max(0, w - 20), kApplyHeight);
    apply_.setParts({KeyButton::Part::ofText(trackName_.isEmpty() ? juce::String{"Aplicar"} : "Aplicar em " + trackName_)});
    apply_.setRole(trackName_.isEmpty() ? KeyButton::Role::disabled : KeyButton::Role::solid);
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
    g.drawText("Nome", juce::Rectangle<int>{10, 0, 60, kBand}, juce::Justification::centredLeft, false);
    juce::Path arrow;
    arrow.startNewSubPath(56.0f, 15.0f);
    arrow.lineTo(62.0f, 15.0f);
    arrow.lineTo(59.0f, 11.0f);
    arrow.closeSubPath();
    g.setColour(token("texto-apoio"));
    g.fillPath(arrow);
    g.setFont(fonts::text(12.0f, 500));
    g.drawText(juce::String{shownCount_}, juce::Rectangle<int>{w - 40, 0, 32, kBand}, juce::Justification::centredRight, false);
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
    if (daw::anyMissing(timbre.plugins)) {
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText("O resto funciona. No lugar do ausente, o som passa direto.", {10, y + 8, w - 20, 32},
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

void TimbresPanel::clickList(juce::Point<int> at)
{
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
            selected_ = groups_[static_cast<std::size_t>(hit.group)].shown[static_cast<std::size_t>(hit.item)].id;
            rebuild();  // a cadeia mostrada muda; o som não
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
}  // namespace daw::ui
