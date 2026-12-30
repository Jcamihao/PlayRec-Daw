#include "ui/shell/timbres/TimbresPanel.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>

namespace daw::ui {
namespace {
constexpr int kTopRow = 44;  // botões de cima: Salvar e favoritos
constexpr int kGroupHeight = 30;
constexpr int kRowHeight = 30;
constexpr int kIndent = 26;
constexpr int kScrollbar = 10;
constexpr int kPluginHeight = 24;
constexpr int kButtonHeight = 32;
constexpr int kMissingNote = 34;

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str(), static_cast<int>(text.size()));
}

juce::Rectangle<int> starRect(juce::Rectangle<int> row)
{
    return {row.getRight() - 28, row.getY() + 4, 22, 22};
}

bool pluginMissing(const TimbrePlugin& plugin)
{
    return plugin.missing || !plugin.missingFile.empty();
}

// Mesmo rótulo da cadeia: o tipo do plugin; VST3 mostra o nome dele.
juce::String pluginLabel(const TimbrePlugin& plugin)
{
    return utf(plugin.kind == "vst" ? plugin.name : plugin.kind);
}

int chainHeightFor(const TimbreInfo& timbre)
{
    const int notes = daw::anyMissing(timbre.plugins) ? kMissingNote : 0;
    return 12 + 20 + 4 + 16 + 8 + static_cast<int>(timbre.plugins.size()) * kPluginHeight + notes + 8 + kButtonHeight + 12;
}

void drawButton(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
{
    g.setColour(token("controle"));
    g.fillRoundedRectangle(area.toFloat(), 2.0f);
    g.setColour(token("texto"));
    g.setFont(fonts::text(13.0f, 600));
    g.drawText(text, area, juce::Justification::centred, true);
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
    favourites_.setParts({KeyButton::Part::ofIcon(Icon::star, 14.0f)});
    favourites_.setTooltip("Mostrar só os favoritos");
    favourites_.onClick = [this] {
        state_.favoritesOnly = !state_.favoritesOnly;
        rebuild();
    };
    save_.setParts({KeyButton::Part::ofText("+ Salvar")});
    save_.setPadding(14);
    save_.setTextPx(13.0f);
    apply_.setParts({KeyButton::Part::ofText("Aplicar")});
    apply_.setPadding(14);
    apply_.setTextPx(13.0f);
    apply_.setRole(KeyButton::Role::disabled);
    apply_.setVisible(false);

    addAndMakeVisible(favourites_);
    addAndMakeVisible(save_);
    addAndMakeVisible(apply_);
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

int TimbresPanel::bodyWidth() const
{
    return std::max(0, getWidth() - kScrollbar);
}

void TimbresPanel::rebuild()
{
    const auto shown = timbres::visibleTimbres(all_, state_);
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
            emptyTitle_ = "Nenhum timbre com “" + utf(state_.search) + "”";
            emptyText_ = state_.favoritesOnly ? "O filtro Favoritos também está ligado." : "A busca procura no nome do timbre.";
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
    favourites_.setBounds(w - 8 - 36, 6, 36, 32);
    save_.setBounds(8, 6, std::max(0, w - 8 - 36 - 6 - 8), 32);
    viewport_.setBounds(0, kTopRow, w, std::max(0, h - kTopRow - chainHeight_));
    apply_.setBounds(8, h - 12 - kButtonHeight, std::max(0, w - 16), kButtonHeight);
    apply_.setVisible(chain_.has_value());
    layoutList();
}

void TimbresPanel::layoutList()
{
    hits_.clear();
    const int width = bodyWidth();
    int y = 0;
    if (empty_ != timbres::Empty::none) {
        hits_.push_back({Kind::action, {12, 104, std::max(0, width - 24), kButtonHeight}, -1, -1});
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
    if (chain_) {
        paintChain(g);
    }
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
    g.drawFittedText(utf(timbre.name), {12, top + 12, w - 24, 20}, juce::Justification::centredLeft, 1, 0.9f);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    const auto sub = utf(timbre.group) + ", " + juce::String(static_cast<int>(timbre.plugins.size())) + " plugins";
    g.drawFittedText(sub, {12, top + 34, w - 24, 16}, juce::Justification::centredLeft, 1, 0.9f);

    int y = top + 54;
    for (const auto& plugin : timbre.plugins) {
        const juce::Rectangle<int> line{8, y, std::max(0, w - 16), 22};
        if (pluginMissing(plugin)) {
            g.setColour(token("aviso-fundo"));
            g.fillRoundedRectangle(line.toFloat(), 2.0f);
        }
        g.setColour(token("texto"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(pluginLabel(plugin), line.withTrimmedLeft(26), juce::Justification::centredLeft, 1, 0.9f);
        y += kPluginHeight;
    }
    if (daw::anyMissing(timbre.plugins)) {
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText("O resto funciona. No lugar do ausente, o som passa direto.", {12, y + 6, w - 24, 28},
                         juce::Justification::topLeft, 2, 0.9f);
    }
}

void TimbresPanel::paintList(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    if (empty_ != timbres::Empty::none) {
        const int width = bodyWidth() - 24;
        g.setColour(token("texto"));
        g.setFont(fonts::title(16.0f));
        g.drawFittedText(emptyTitle_, {12, 24, width, 22}, juce::Justification::centredLeft, 2, 0.8f);
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(13.0f, 400));
        g.drawFittedText(emptyText_, {12, 50, width, 48}, juce::Justification::topLeft, 3);
    }
    for (const auto& hit : hits_) {
        if (hit.kind == Kind::group) {
            const auto& group = groups_[static_cast<std::size_t>(hit.group)];
            const auto b = hit.bounds.toFloat();
            const float cx = b.getX() + 14.0f;
            const float cy = b.getCentreY();
            juce::Path arrow;
            if (group.open) {
                arrow.startNewSubPath(cx - 4.5f, cy - 2.0f);
                arrow.lineTo(cx, cy + 2.5f);
                arrow.lineTo(cx + 4.5f, cy - 2.0f);
            } else {
                arrow.startNewSubPath(cx - 2.0f, cy - 4.5f);
                arrow.lineTo(cx + 2.5f, cy);
                arrow.lineTo(cx - 2.0f, cy + 4.5f);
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
                g.fillRect(hit.bounds);
            }
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, selected ? 600 : 400));
            const int textRight = hit.bounds.getRight() - (missing ? 58 : 32);
            g.drawFittedText(utf(timbre.name), {kIndent, hit.bounds.getY(), std::max(0, textRight - kIndent), hit.bounds.getHeight()},
                             juce::Justification::centredLeft, 1, 0.9f);
            if (missing) {
                drawIcon(g, Icon::warning, {static_cast<float>(hit.bounds.getRight() - 50), hit.bounds.getY() + 8.0f, 14.0f, 14.0f},
                         token("aviso"));
            }
            drawIcon(g, timbre.favorite ? Icon::star : Icon::starLine, starRect(hit.bounds).toFloat().reduced(2.0f),
                     timbre.favorite || selected ? token("texto") : token("texto-apoio"));
        } else if (hit.kind == Kind::action) {
            drawButton(g, hit.bounds, emptyAction_);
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
        case timbres::Empty::noTimbres:  // "Salvar" entra na fatia de salvar (T3)
        case timbres::Empty::none:
            break;
    }
}
}  // namespace daw::ui
