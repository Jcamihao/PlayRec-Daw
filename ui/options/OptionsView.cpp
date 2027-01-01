#include "ui/options/OptionsView.h"

#include "ui/shell/ThemePicker.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"

#include <algorithm>

namespace daw::ui {
namespace {
using options::Row;
using options::RowType;

constexpr int kHeader = 32;
constexpr int kNav = 184;
constexpr int kSelectWidth = 236;
constexpr int kPadX = 20;

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

juce::String utf(const char* text)
{
    return juce::String::fromUTF8(text);
}

float textWidth(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth(font, text);
}

juce::TextLayout wrap(const juce::String& text, const juce::Font& font, juce::Colour colour, float width)
{
    juce::AttributedString string;
    string.setLineSpacing(2.0f);
    string.append(text, font, colour);
    juce::TextLayout layout;
    layout.createLayout(string, std::max(40.0f, width));
    return layout;
}

// Ícones das seções: os mesmos traços do mockup (viewBox 16).
const char* const kSectionIcons[] = {
    "M2.5 6v4h2.7L8.8 13V3L5.2 6zM11 6a3 3 0 0 1 0 4M12.9 4.2a5.6 5.6 0 0 1 0 7.6",
    "M1.5 4h13v8.5h-13zM5.7 4v5M10.3 4v5",
    "M8 2a6 6 0 1 0 0 12zM8 2a6 6 0 0 1 0 12",
    "M2.5 8a5.5 5.5 0 1 0 11 0a5.5 5.5 0 1 0-11 0M6.5 8a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0-3 0",
    "M1.8 12.8V3.3h4.4l1.5 1.9h6.5v7.6z",
    "M5.5 2v3M10.5 2v3M3.7 5h8.6v3.2a4.3 4.3 0 0 1-8.6 0zM8 12.5V14.5",
    "M3.5 1.8h6l3 3v9.4h-9zM6 8h4M6 10.7h4",
    "M2 8a6 6 0 1 0 12 0a6 6 0 1 0-12 0M8 7.3v3.5M8 5v0.1"};

void strokeSvg(juce::Graphics& g, const char* data, juce::Rectangle<float> area, float viewBox, float width,
               juce::Colour colour)
{
    auto path = juce::Drawable::parseSVGPath(data);
    const float scale = area.getWidth() / viewBox;
    path.applyTransform(juce::AffineTransform::scale(scale).translated(area.getX(), area.getY()));
    g.setColour(colour);
    g.strokePath(path, juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void warningIcon(juce::Graphics& g, float x, float y)
{
    strokeSvg(g, "M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v0.1", {x, y, 14.0f, 14.0f}, 14.0f, 1.6f, token("aviso"));
}

void drawMark(juce::Graphics& g, juce::Rectangle<float> area)
{
    const auto part = [&](const char* data, const char* colour, bool evenOdd) {
        auto path = juce::Drawable::parseSVGPath(data);
        path.setUsingNonZeroWinding(!evenOdd);
        path.applyTransform(juce::AffineTransform::scale(area.getWidth() / 64.0f).translated(area.getX(), area.getY()));
        g.setColour(token(colour));
        g.fillPath(path);
    };
    part("M2 6h8v52H2z", "faixa-1", false);
    part("M13 58h8L32 6h-8z", "faixa-2", false);
    part("M30 41a17 17 0 1 0 34 0a17 17 0 1 0 -34 0zM39.8 41a7.2 7.2 0 1 0 14.4 0a7.2 7.2 0 1 0 -14.4 0z", "faixa-1", true);
    part("M39.8 41a7.2 7.2 0 1 0 14.4 0a7.2 7.2 0 1 0 -14.4 0zM45 41a2 2 0 1 0 4 0a2 2 0 1 0 -4 0z", "gravacao", true);
}
}  // namespace

// Botão das Opções: um estilo por papel do mockup.
class OptionsView::Button : public juce::Button {
public:
    enum class Style { key, primary, select, segment, check, nav, item, icon, close };

    Button(Style style, const juce::String& text) : juce::Button(text), style_(style), text_(text)
    {
        setWantsKeyboardFocus(false);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    bool on = false;
    bool neutral = false;  // "Desligado"/"Off" escolhido: sem a cor de ligado
    bool dim = false;
    const char* icon = nullptr;

    int preferredWidth() const
    {
        switch (style_) {
        case Style::segment: return std::max(52, juce::roundToInt(textWidth(fonts::text(12.0f, 600), text_)) + 20);
        case Style::check: return juce::roundToInt(textWidth(fonts::text(12.0f, 600), text_)) + 37;
        default: return juce::roundToInt(textWidth(fonts::text(12.0f, 600), text_)) + 24;
        }
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool live = isEnabled() && !dim;
        const auto ink = token(live ? "texto" : "texto-desabilitado");
        switch (style_) {
        case Style::key:
        case Style::primary: {
            const bool primary = style_ == Style::primary && live;
            g.setColour(token(primary ? (over ? "destaque-hover" : "destaque")
                                      : (down && live ? "controle-pressionado" : over && live ? "controle-hover" : "controle")));
            g.fillRoundedRectangle(bounds, 2.0f);
            g.setColour(primary ? token("destaque-texto") : ink);
            g.setFont(fonts::text(text_.length() == 1 ? 15.0f : 12.0f, 600));
            g.drawText(text_, bounds, juce::Justification::centred, false);
            break;
        }
        case Style::select:
            g.setColour(token("campo"));
            g.fillRoundedRectangle(bounds, 2.0f);
            g.setColour(token(on ? "foco" : "borda"));
            g.drawRoundedRectangle(bounds.reduced(0.5f), 2.0f, 1.0f);
            g.setColour(ink);
            g.setFont(fonts::text(13.0f, 500));
            g.drawText(text_, bounds.withTrimmedLeft(10.0f).withTrimmedRight(26.0f), juce::Justification::centredLeft, true);
            drawIcon(g, Icon::chevron, {bounds.getRight() - 18.0f, bounds.getCentreY() - 5.0f, 10.0f, 10.0f}, ink);
            break;
        case Style::segment:
            if (on) {
                g.setColour(token(neutral || !live ? "controle-ativo" : "ligado"));
                g.fillRoundedRectangle(bounds, 1.0f);
                if (!neutral && live) {
                    g.setColour(token("lampada"));
                    g.fillRect(bounds.removeFromBottom(3.0f));
                    bounds = getLocalBounds().toFloat();
                }
            }
            g.setColour(!live ? token("texto-desabilitado")
                              : token(!on ? "texto-apoio" : neutral ? "texto" : "ligado-texto"));
            g.setFont(fonts::text(12.0f, 600));
            g.drawText(text_, bounds, juce::Justification::centred, false);
            break;
        case Style::check: {
            if (over && live) {
                g.setColour(token("controle-hover"));
                g.fillRoundedRectangle(bounds, 1.0f);
            }
            const juce::Rectangle<float> box{5.0f, bounds.getCentreY() - 8.0f, 16.0f, 16.0f};
            g.setColour(token(on && live ? "ligado" : "campo"));
            g.fillRoundedRectangle(box, 1.0f);
            g.setColour(token("texto-apoio"));
            g.drawRoundedRectangle(box.reduced(0.5f), 1.0f, 1.0f);
            if (on) {
                drawIcon(g, Icon::check, box.reduced(2.0f), token(live ? "ligado-texto" : "texto-desabilitado"));
            }
            g.setColour(ink);
            g.setFont(fonts::text(12.0f, 600));
            g.drawText(text_, bounds.withTrimmedLeft(28.0f), juce::Justification::centredLeft, false);
            break;
        }
        case Style::nav:
            if (on || over) {
                g.setColour(token(on ? "ligado" : "controle-hover"));
                g.fillRoundedRectangle(bounds, 1.0f);
            }
            if (on) {
                g.setColour(token("lampada"));
                g.fillRect(bounds.withWidth(3.0f));
            }
            strokeSvg(g, icon, {10.0f, bounds.getCentreY() - 8.0f, 16.0f, 16.0f}, 16.0f, 1.5f,
                      token(on ? "ligado-texto" : "texto"));
            g.setColour(token(on ? "ligado-texto" : "texto"));
            g.setFont(fonts::text(13.0f, 600));
            g.drawText(text_, bounds.withTrimmedLeft(36.0f), juce::Justification::centredLeft, false);
            break;
        case Style::item:
            if (on || over) {
                g.setColour(token(on ? "controle-ativo" : "controle-hover"));
                g.fillRoundedRectangle(bounds, 1.0f);
            }
            if (on) {
                drawIcon(g, Icon::check, {8.0f, bounds.getCentreY() - 6.0f, 12.0f, 12.0f}, token("texto"));
            }
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, 500));
            g.drawText(text_, bounds.withTrimmedLeft(28.0f), juce::Justification::centredLeft, true);
            break;
        case Style::icon:
        case Style::close:
            if (over) {
                g.setColour(token("controle-hover"));
                g.fillRoundedRectangle(bounds, 2.0f);
            }
            drawIcon(g, Icon::close, bounds.withSizeKeepingCentre(10.0f, 10.0f), ink);
            break;
        }
    }

private:
    Style style_;
    juce::String text_;
};

// Lista aberta de uma escolha: por cima de tudo, fecha com clique fora ou Esc.
class OptionsView::List : public juce::Component {
public:
    List(const Row& row, std::function<void(int)> onPick, std::function<void()> onDismiss)
        : onDismiss_(std::move(onDismiss))
    {
        setInterceptsMouseClicks(true, true);
        for (std::size_t i = 0; i < row.options.size(); ++i) {
            auto item = std::make_unique<Button>(Button::Style::item, utf(row.options[i]));
            item->on = static_cast<int>(i) == row.selected;
            item->onClick = [onPick, i] { onPick(static_cast<int>(i)); };
            width_ = std::max(width_, juce::roundToInt(textWidth(fonts::text(13.0f, 500), utf(row.options[i]))) + 44);
            items_.addAndMakeVisible(*item);
            buttons_.push_back(std::move(item));
        }
        view_.setViewedComponent(&items_, false);
        view_.setScrollBarsShown(true, false);
        view_.setScrollBarThickness(8);
        addAndMakeVisible(view_);
    }

    // anchor: o campo, nas coordenadas da janela.
    void place(juce::Rectangle<int> anchor)
    {
        const int count = static_cast<int>(buttons_.size());
        const int content = count * 27 - 1;
        const int height = std::min(218, content + 10);
        const int width = std::max(anchor.getWidth(), width_);
        const bool below = anchor.getBottom() + 4 + height <= getHeight();
        panel_ = {anchor.getRight() - width, below ? anchor.getBottom() + 4 : anchor.getY() - 4 - height, width, height};
        view_.setBounds(panel_.reduced(5));
        const int inner = view_.getWidth() - (content > view_.getHeight() ? 8 : 0);
        items_.setSize(inner, content);
        for (int i = 0; i < count; ++i) {
            buttons_[static_cast<std::size_t>(i)]->setBounds(0, i * 27, inner, 26);
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(panel_.toFloat(), 2.0f);
        g.setColour(token("texto-apoio"));
        g.drawRoundedRectangle(panel_.toFloat().reduced(0.5f), 2.0f, 1.0f);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!panel_.contains(e.getPosition())) {
            onDismiss_();
        }
    }

private:
    std::function<void()> onDismiss_;
    juce::Viewport view_;
    juce::Component items_;
    std::vector<std::unique_ptr<Button>> buttons_;
    juce::Rectangle<int> panel_;
    int width_ = 0;
};

// Uma linha de uma seção. layout(width) posiciona os controles e devolve a altura.
class OptionsView::RowView : public juce::Component {
public:
    RowView(OptionsView& owner, Row row) : owner_(owner), row_(std::move(row))
    {
        switch (row_.type) {
        case RowType::choice: {
            auto* button = add(Button::Style::select, utf(row_.value), 0);
            button->onClick = [this, button] { owner_.pick(row_, *button); };
            break;
        }
        case RowType::toggle:
            for (std::size_t i = 0; i < row_.options.size(); ++i) {
                auto* button = add(Button::Style::segment, utf(row_.options[i]), static_cast<int>(i));
                button->on = static_cast<int>(i) == row_.selected;
                button->neutral = row_.options[i] == "Desligado" || row_.options[i] == "Off";
            }
            break;
        case RowType::number:
            add(Button::Style::key, utf("−"), -1);
            add(Button::Style::key, "+", 1);
            break;
        case RowType::button:
        case RowType::folder:
        case RowType::blocked: add(Button::Style::key, utf(row_.button), 0); break;
        case RowType::brand: add(Button::Style::key, utf(row_.button), 0); break;
        case RowType::input: {
            auto* box = add(Button::Style::check, utf(row_.label), 0);
            box->on = row_.on;
            name_ = std::make_unique<juce::TextEditor>();
            name_->setText(utf(row_.value), false);
            name_->setFont(fonts::text(13.0f, 400));
            name_->setTextToShowWhenEmpty("Sem nome", token("texto-desabilitado"));
            name_->setInputRestrictions(40);
            name_->setColour(juce::TextEditor::backgroundColourId, token("campo"));
            name_->setColour(juce::TextEditor::textColourId, token("texto"));
            name_->setColour(juce::TextEditor::outlineColourId, token("borda"));
            name_->setColour(juce::TextEditor::focusedOutlineColourId, token("foco"));
            const auto commit = [this] {
                if (name_->getText() != utf(row_.value)) {
                    row_.value = name_->getText().toStdString();
                    owner_.act(row_, 1, name_->getText());
                }
            };
            name_->onReturnKey = commit;
            name_->onFocusLost = commit;
            name_->onEscapeKey = [this] { name_->setText(utf(row_.value), false); owner_.grabKeyboardFocus(); };
            addAndMakeVisible(*name_);
            break;
        }
        case RowType::midiPort: {
            auto* notes = add(Button::Style::check, "Notas", 0);
            notes->on = row_.on;
            auto* controls = add(Button::Style::check, "Controles", 1);
            controls->on = row_.on;
            controls->dim = true;
            controls->setTooltip("Separar notas e controles: em breve");
            controls->onClick = nullptr;
            break;
        }
        case RowType::themes:
            for (int i = 0; i < ThemeStore::instance().count(); ++i) {
                auto card = std::make_unique<ThemePicker::Card>(i);
                card->setSelected(ThemeStore::instance().theme(i).id() == ThemeStore::instance().current().id());
                addAndMakeVisible(*card);
                cards_.push_back(std::move(card));
            }
            break;
        case RowType::pluginFolder:
            if (!row_.button.empty()) {
                auto* button = add(Button::Style::icon, utf(row_.button), 0);
                button->setTooltip("Tirar pasta");
            }
            break;
        case RowType::scan:
            if (row_.on) {
                add(Button::Style::key, "Cancelar", 2);
            } else {
                add(Button::Style::key, "Adicionar pasta", 0);
                add(Button::Style::primary, "Escanear agora", 1);
            }
            break;
        case RowType::update: break;  // a tela preenche os botões em options (texto) e selected (estado)
        default: break;
        }
        if (row_.type == RowType::update) {
            for (std::size_t i = 0; i < row_.options.size(); ++i) {
                const bool primary = !row_.button.empty() && row_.options[i] == row_.button;
                add(primary ? Button::Style::primary : Button::Style::key, utf(row_.options[i]), static_cast<int>(i));
            }
        }
        if (row_.type == RowType::update && row_.selected >= 0) {
            buttons_[static_cast<std::size_t>(row_.selected)]->setEnabled(false);
        }
        for (auto& button : buttons_) {
            if (row_.disabled) {
                button->setEnabled(false);
            }
        }
        if (name_ != nullptr && row_.disabled) {
            name_->setEnabled(false);
        }
    }

    int layout(int width)
    {
        setSize(width, 34);
        const auto right = [&](int w, int y, int h = 26) { return juce::Rectangle<int>{width - w, y, w, h}; };
        switch (row_.type) {
        case RowType::themes: {
            const int cardWidth = (width - 4) / 2;
            const int cardHeight = 82;
            for (std::size_t i = 0; i < cards_.size(); ++i) {
                const int index = static_cast<int>(i);
                cards_[i]->setBounds((index % 2) * (cardWidth + 4), (index / 2) * (cardHeight + 4), cardWidth, cardHeight);
            }
            return done((static_cast<int>(cards_.size()) + 1) / 2 * (cardHeight + 4) - 4);
        }
        case RowType::note: {
            note_ = wrap(utf(row_.note), fonts::text(12.0f, 400), token("texto-apoio"), static_cast<float>(width));
            return done(std::max(row_.id == "entradasNota" ? 20 : 34, juce::roundToInt(note_.getHeight()) + 8));
        }
        case RowType::input: {
            buttons_[0]->setBounds(10, 5, 120, 24);
            name_->setBounds(140, 5, width - 146, 24);
            return done(34);
        }
        case RowType::midiPort: {
            const int b = buttons_[1]->preferredWidth(), a = buttons_[0]->preferredWidth();
            buttons_[1]->setBounds(width - 6 - b, 9, b, 24);
            buttons_[0]->setBounds(width - 16 - b - a, 9, a, 24);
            return done(42);
        }
        case RowType::pluginFolder: {
            if (!buttons_.empty()) {
                buttons_[0]->setBounds(width - 32, 8, 26, 26);
            }
            return done(42);
        }
        case RowType::blocked:
            buttons_[0]->setBounds(right(buttons_[0]->preferredWidth(), 8).translated(-6, 0));
            return done(42);
        case RowType::scan:
            if (row_.on) {
                const int w = buttons_[0]->preferredWidth();
                buttons_[0]->setBounds(right(w, 8));
            } else {
                int x = 0;
                for (auto& button : buttons_) {
                    const int w = button->preferredWidth();
                    button->setBounds(x, 4, w, 26);
                    x += w + 8;
                }
            }
            return done(row_.on ? 40 : 34);
        case RowType::brand:
            buttons_[0]->setBounds(right(buttons_[0]->preferredWidth(), 25));
            return done(64);
        case RowType::update: return layoutUpdate(width);
        case RowType::licences: return done(3 * 40 + 14);
        default: break;
        }
        // Rótulo e nota à esquerda, controle à direita.
        int control = 0;
        switch (row_.type) {
        case RowType::choice: control = kSelectWidth; break;
        case RowType::toggle:
            control = 4;
            for (auto& button : buttons_) {
                control += button->preferredWidth() + 2;
            }
            control -= 2;
            break;
        case RowType::number: control = 26 + 2 + 92 + 2 + 26; break;
        case RowType::info: control = juce::roundToInt(textWidth(fonts::text(13.0f, 500), utf(row_.value))) + 20; break;
        default: control = buttons_.empty() ? 0 : buttons_[0]->preferredWidth(); break;
        }
        control_ = control;
        const float textSpace = static_cast<float>(width - control - 20);
        note_ = wrap(utf(row_.note), fonts::text(12.0f, 400), token("texto-apoio"), textSpace);
        const int noteHeight = row_.note.empty() ? 0 : juce::roundToInt(note_.getHeight()) + 3;
        const int height = std::max(34, 16 + noteHeight + 6);
        const int y = (height - 26) / 2;
        switch (row_.type) {
        case RowType::toggle: {
            int x = width - control + 2;
            for (auto& button : buttons_) {
                const int w = button->preferredWidth();
                button->setBounds(x, y + 1, w, 24);
                x += w + 2;
            }
            break;
        }
        case RowType::number:
            buttons_[0]->setBounds(width - control, y, 26, 26);
            buttons_[1]->setBounds(width - 26, y, 26, 26);
            break;
        default:
            if (!buttons_.empty()) {
                buttons_[0]->setBounds(right(control, y));
            }
            break;
        }
        return done(height);
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto card = [&] {
            g.setColour(token("superficie-2"));
            g.fillRoundedRectangle(bounds, 2.0f);
        };
        const auto title = [&](const juce::String& text, juce::Rectangle<float> area, float px = 13.0f, int weight = 600) {
            g.setColour(token(row_.disabled && row_.soon ? "texto-desabilitado" : "texto"));
            g.setFont(fonts::text(px, weight));
            g.drawText(text, area, juce::Justification::centredLeft, true);
        };
        const auto small = [&](const juce::String& text, juce::Rectangle<float> area, const char* colour = "texto-apoio",
                               juce::Justification how = juce::Justification::centredLeft) {
            g.setColour(token(colour));
            g.setFont(fonts::text(12.0f, 400));
            g.drawText(text, area, how, true);
        };
        const float w = bounds.getWidth();
        switch (row_.type) {
        case RowType::note: note_.draw(g, bounds.withTrimmedTop((bounds.getHeight() - note_.getHeight()) / 2.0f)); return;
        case RowType::themes: return;
        case RowType::input: card(); return;
        case RowType::midiPort:
            card();
            title(utf(row_.label), {10.0f, 6.0f, w - 220.0f, 16.0f});
            small(utf(row_.note), {10.0f, 23.0f, w - 220.0f, 15.0f});
            return;
        case RowType::pluginFolder:
            card();
            title(utf(row_.label), {10.0f, 6.0f, w - 50.0f, 16.0f});
            small(utf(row_.note), {10.0f, 23.0f, w - 50.0f, 15.0f}, row_.on ? "aviso" : "texto-apoio");
            return;
        case RowType::blocked:
            card();
            warningIcon(g, 10.0f, 14.0f);
            title(utf(row_.label), {34.0f, 6.0f, w - 160.0f, 16.0f});
            small(utf(row_.note), {34.0f, 23.0f, w - 160.0f, 15.0f});
            return;
        case RowType::scan:
            if (row_.on) {
                const float space = w - static_cast<float>(buttons_[0]->getWidth()) - 8.0f;
                title(utf(row_.label), {0.0f, 6.0f, space - 70.0f, 16.0f}, 12.0f);
                small(utf(row_.value), {space - 70.0f, 6.0f, 70.0f, 16.0f}, "texto-apoio", juce::Justification::centredRight);
                bar(g, {0.0f, 28.0f, space, 6.0f}, row_.selected);
            } else {
                small(utf(row_.value), bounds.withTrimmedLeft(w * 0.5f), "texto-apoio", juce::Justification::centredRight);
            }
            return;
        case RowType::brand: {
            drawMark(g, {0.0f, 6.0f, 52.0f, 52.0f});
            g.setColour(token("marca"));
            g.setFont(fonts::title(24.0f));
            g.drawText("PlayRec", juce::Rectangle<float>{68.0f, 10.0f, 300.0f, 30.0f}, juce::Justification::centredLeft, false);
            g.setColour(token("texto-apoio"));
            g.drawText("DAW", juce::Rectangle<float>{68.0f + textWidth(fonts::title(24.0f), "PlayRec "), 10.0f, 90.0f, 30.0f},
                       juce::Justification::centredLeft, false);
            g.setFont(fonts::text(13.0f, 400));
            g.drawText(utf("Versão ") + utf(row_.value) + ", Windows, 64 bits",
                       juce::Rectangle<float>{68.0f, 42.0f, 320.0f, 16.0f}, juce::Justification::centredLeft, false);
            return;
        }
        case RowType::update: paintUpdate(g); return;
        case RowType::licences: {
            card();
            const std::pair<const char*, const char*> licences[] = {
                {"JUCE", "Interface e áudio"}, {"Tracktion Engine", "Motor de edição"},
                {"NeuralAmpModelerCore", "Amp NAM"}, {"Archivo", "Fonte dos títulos"},
                {"IBM Plex Sans", "Fonte dos textos"}, {"Doto", "Fonte do visor"}};
            for (int i = 0; i < 6; ++i) {
                const float x = 12.0f + static_cast<float>(i % 2) * (w - 24.0f) / 2.0f;
                const float y = 10.0f + static_cast<float>(i / 2) * 40.0f;
                title(utf(licences[i].first), {x, y, w / 2.0f - 24.0f, 16.0f});
                small(utf(licences[i].second), {x, y + 17.0f, w / 2.0f - 24.0f, 15.0f});
            }
            return;
        }
        default: break;
        }
        const float textSpace = w - static_cast<float>(control_) - 20.0f;
        const float noteHeight = row_.note.empty() ? 0.0f : note_.getHeight() + 3.0f;
        const float top = (bounds.getHeight() - 16.0f - noteHeight) / 2.0f;
        const auto label = utf(row_.label);
        title(label, {0.0f, top, textSpace, 16.0f}, 13.0f, 500);
        if (row_.soon) {
            const float x = textWidth(fonts::text(13.0f, 500), label) + 8.0f;
            const juce::Rectangle<float> chip{x, top, textWidth(fonts::text(11.0f, 600), "em breve") + 12.0f, 16.0f};
            g.setColour(token("controle"));
            g.fillRoundedRectangle(chip, 2.0f);
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::text(11.0f, 600));
            g.drawText("em breve", chip, juce::Justification::centred, false);
        }
        if (!row_.note.empty()) {
            note_.draw(g, {0.0f, top + 19.0f, textSpace, note_.getHeight()});
        }
        const float x = w - static_cast<float>(control_);
        const float y = (bounds.getHeight() - 26.0f) / 2.0f;
        if (row_.type == RowType::toggle) {
            g.setColour(token("campo"));
            g.fillRoundedRectangle(x, y - 1.0f, static_cast<float>(control_), 28.0f, 2.0f);
        }
        if (row_.type == RowType::number || row_.type == RowType::info) {
            const juce::Rectangle<float> visor = row_.type == RowType::number
                                                     ? juce::Rectangle<float>{x + 28.0f, y, 92.0f, 26.0f}
                                                     : juce::Rectangle<float>{x, y, static_cast<float>(control_), 26.0f};
            g.setColour(token("visor"));
            g.fillRoundedRectangle(visor, 2.0f);
            g.setColour(token("visor-texto"));
            g.setFont(fonts::text(13.0f, 500));
            g.drawText(utf(row_.value), visor, juce::Justification::centred, false);
        }
    }

private:
    Button* add(Button::Style style, const juce::String& text, int arg)
    {
        auto button = std::make_unique<Button>(style, text);
        auto* raw = button.get();
        raw->onClick = [this, arg] { owner_.act(row_, arg); };
        addAndMakeVisible(*raw);
        buttons_.push_back(std::move(button));
        return raw;
    }

    int done(int height)
    {
        setSize(getWidth(), height);
        return height;
    }

    static void bar(juce::Graphics& g, juce::Rectangle<float> area, int percent)
    {
        g.setColour(token("campo"));
        g.fillRoundedRectangle(area, 2.0f);
        g.setColour(token("lampada"));
        g.fillRect(area.withWidth(area.getWidth() * static_cast<float>(percent) / 100.0f));
    }

    // Cartão de atualização: value = título, note = detalhe, on = barra, index = %, message = novidades em label.
    int layoutUpdate(int width)
    {
        int x = width - 12;
        for (auto it = buttons_.rbegin(); it != buttons_.rend(); ++it) {
            const int w = (*it)->preferredWidth();
            x -= w;
            (*it)->setBounds(x, 14, w, 26);
            x -= 12;
        }
        control_ = width - x - 12;
        note_ = wrap(utf(row_.note), fonts::text(12.0f, 400), token("texto-apoio"),
                     static_cast<float>(width - control_ - 56));
        int height = 12 + std::max(28, 19 + juce::roundToInt(note_.getHeight())) + 12;
        if (row_.on) {
            height += 16;
        }
        if (!row_.label.empty()) {
            news_ = wrap(utf(row_.label), fonts::text(13.0f, 400), token("texto-apoio"), static_cast<float>(width - 56));
            height += 34 + juce::roundToInt(news_.getHeight());
        }
        return done(height);
    }

    void paintUpdate(juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();
        const bool highlight = row_.id == "at-nova" || row_.id == "at-pronta";
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(bounds, 2.0f);
        g.setColour(token(highlight ? "lampada" : "borda"));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 2.0f, 1.0f);
        const bool ok = row_.id == "at-emdia" || row_.id == "at-pronta" || row_.id == "at-agendada";
        const char* icon = ok ? "M3.5 10.5 8 15 16.5 5.5"
                           : row_.id == "at-erro" ? "M10 3 18 16.5H2zM10 8v4M10 14.3v0.1"
                           : row_.id == "at-vendo" || row_.id == "at-nunca" ? "M16.5 10a6.5 6.5 0 1 1-2-4.7M16.5 2.5v4h-4"
                                                                            : "M10 3v10M5.5 9 10 13.5 14.5 9M4 17h12";
        strokeSvg(g, icon, {12.0f, 16.0f, 20.0f, 20.0f}, 20.0f, 1.8f,
                  token(row_.id == "at-erro" ? "aviso" : ok ? "ok" : row_.id == "at-nova" ? "lampada" : "texto"));
        const float space = bounds.getWidth() - static_cast<float>(control_) - 56.0f;
        g.setColour(token("texto"));
        g.setFont(fonts::text(14.0f, 600));
        g.drawText(utf(row_.value), juce::Rectangle<float>{44.0f, 12.0f, space, 17.0f}, juce::Justification::centredLeft, true);
        note_.draw(g, {44.0f, 31.0f, space, note_.getHeight()});
        float y = std::max(40.0f, 31.0f + note_.getHeight()) + 10.0f;
        if (row_.on) {
            bar(g, {12.0f, y, bounds.getWidth() - 24.0f, 6.0f}, row_.index);
            y += 16.0f;
        }
        if (!row_.label.empty()) {
            g.setColour(token("borda-fina"));
            g.fillRect(12.0f, y, bounds.getWidth() - 24.0f, 1.0f);
            g.setColour(token("texto"));
            g.setFont(fonts::text(12.0f, 600));
            g.drawText("O que muda", juce::Rectangle<float>{44.0f, y + 8.0f, space, 15.0f}, juce::Justification::centredLeft, false);
            news_.draw(g, {44.0f, y + 28.0f, bounds.getWidth() - 56.0f, news_.getHeight()});
        }
    }

    OptionsView& owner_;
    Row row_;
    std::vector<std::unique_ptr<Button>> buttons_;
    std::vector<std::unique_ptr<ThemePicker::Card>> cards_;
    std::unique_ptr<juce::TextEditor> name_;
    juce::TextLayout note_, news_;
    int control_ = 0;
};

// Conteúdo que rola: aviso, títulos de grupo e linhas.
class OptionsView::Body : public juce::Component {
public:
    Body(OptionsView& owner, const Content& content) : warning_(utf(content.warning))
    {
        if (!content.warningButton.empty()) {
            fix_ = std::make_unique<Button>(Button::Style::key, utf(content.warningButton));
            fix_->onClick = [&owner] {
                if (owner.onWarning) {
                    owner.onWarning();
                }
            };
            addAndMakeVisible(*fix_);
        }
        for (const auto& group : content.groups) {
            titles_.push_back({utf(group.title), {}});
            counts_.push_back(group.rows.size());
            for (const auto& row : group.rows) {
                rows_.push_back(std::make_unique<RowView>(owner, row));
                addAndMakeVisible(*rows_.back());
            }
        }
    }

    void layout(int width)
    {
        const int inner = width - 2 * kPadX;
        int y = 14;
        warningArea_ = {};
        if (warning_.isNotEmpty()) {
            const int button = fix_ != nullptr ? fix_->preferredWidth() + 10 : 0;
            const auto text = wrap(warning_, fonts::text(13.0f, 500), token("texto"), static_cast<float>(inner - 44 - button));
            warningArea_ = {kPadX, y, inner, std::max(36, juce::roundToInt(text.getHeight()) + 12)};
            if (fix_ != nullptr) {
                fix_->setBounds(warningArea_.getRight() - button, warningArea_.getCentreY() - 13, button - 10, 26);
            }
            y = warningArea_.getBottom() + 14;
        }
        std::size_t next = 0;
        for (std::size_t g = 0; g < titles_.size(); ++g) {
            titles_[g].second = {kPadX, y, inner, 24};
            y += 28;
            for (std::size_t i = 0; i < counts_[g]; ++i, ++next) {
                const int height = rows_[next]->layout(inner);
                rows_[next]->setTopLeftPosition(kPadX, y);
                y += height + 4;
            }
            y += 10;
        }
        setSize(width, y + 6);
    }

    void paint(juce::Graphics& g) override
    {
        if (!warningArea_.isEmpty()) {
            const auto area = warningArea_.toFloat();
            g.setColour(token("aviso-fundo"));
            g.fillRoundedRectangle(area, 2.0f);
            warningIcon(g, area.getX() + 10.0f, area.getCentreY() - 7.0f);
            const int button = fix_ != nullptr ? fix_->getWidth() + 10 : 0;
            const auto text = wrap(warning_, fonts::text(13.0f, 500), token("texto"),
                                   area.getWidth() - 44.0f - static_cast<float>(button));
            text.draw(g, {area.getX() + 34.0f, area.getCentreY() - text.getHeight() / 2.0f,
                          area.getWidth() - 44.0f - static_cast<float>(button), text.getHeight()});
        }
        for (const auto& [title, area] : titles_) {
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, 700));
            g.drawText(title, area, juce::Justification::centredLeft, false);
            const float x = static_cast<float>(area.getX()) + textWidth(fonts::text(13.0f, 700), title) + 10.0f;
            g.setColour(token("borda"));
            g.fillRect(x, static_cast<float>(area.getCentreY()), static_cast<float>(area.getRight()) - x, 1.0f);
        }
    }

private:
    juce::String warning_;
    juce::Rectangle<int> warningArea_;
    std::unique_ptr<Button> fix_;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> titles_;
    std::vector<std::size_t> counts_;
    std::vector<std::unique_ptr<RowView>> rows_;
};

OptionsView::OptionsView()
{
    setWantsKeyboardFocus(true);
    for (std::size_t i = 0; i < options::sections.size(); ++i) {
        auto button = std::make_unique<Button>(Button::Style::nav, utf(options::sections[i].title));
        button->icon = kSectionIcons[i];
        button->onClick = [this, i] {
            if (onSection) {
                onSection(options::sections[i].id);
            }
        };
        addAndMakeVisible(*button);
        nav_.push_back(std::move(button));
    }
    close_ = std::make_unique<Button>(Button::Style::close, "Fechar");
    close_->setTooltip("Fechar (Esc)");
    close_->onClick = [this] {
        if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(*close_);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(10);
    addAndMakeVisible(viewport_);
    setSize(kWidth, kHeight);
}

OptionsView::~OptionsView() = default;

void OptionsView::show(Content content)
{
    juce::String signature;
    signature << utf(content.section) << '|' << utf(content.warning) << '|' << ThemeStore::instance().current().id();
    for (const auto& group : content.groups) {
        signature << utf(group.title);
        for (const auto& row : group.rows) {
            signature << utf(row.id) << utf(row.label) << utf(row.note) << utf(row.value) << utf(row.button)
                      << row.selected << (row.on ? 1 : 0) << (row.disabled ? 1 : 0) << row.index;
            for (const auto& option : row.options) {
                signature << utf(option);
            }
        }
    }
    if (signature == signature_) {
        return;
    }
    const bool sameSection = content.section == content_.section;
    // Não derruba uma lista aberta nem o nome sendo digitado: o próximo tique atualiza.
    if (sameSection && body_ != nullptr) {
        if (list_ != nullptr) {
            return;
        }
        if (dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()) != nullptr) {
            return;
        }
    }
    closeList();
    signature_ = signature;
    const int scroll = sameSection ? viewport_.getViewPositionY() : 0;
    content_ = std::move(content);
    rebuild();
    viewport_.setViewPosition(0, scroll);
    for (std::size_t i = 0; i < nav_.size(); ++i) {
        nav_[i]->on = content_.section == options::sections[i].id;
        nav_[i]->repaint();
    }
    repaint();
}

void OptionsView::rebuild()
{
    body_ = std::make_unique<Body>(*this, content_);
    viewport_.setViewedComponent(body_.get(), false);
    if (viewport_.getWidth() > 0) {
        body_->layout(viewport_.getWidth());
        if (body_->getHeight() > viewport_.getHeight()) {
            body_->layout(viewport_.getWidth() - viewport_.getScrollBarThickness());
        }
    }
}

void OptionsView::pick(const options::Row& row, juce::Component& anchor)
{
    closeList();
    const auto copy = row;
    list_ = std::make_unique<List>(
        copy,
        [this, copy](int index) {
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<OptionsView>{this}, copy, index] {
                if (safe != nullptr) {
                    safe->closeList();
                    safe->act(copy, index);
                }
            });
        },
        [this] {
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<OptionsView>{this}] {
                if (safe != nullptr) {
                    safe->closeList();
                }
            });
        });
    addAndMakeVisible(*list_);
    list_->setBounds(getLocalBounds());
    list_->place(getLocalArea(&anchor, anchor.getLocalBounds()));
    grabKeyboardFocus();
}

void OptionsView::openList(const std::string& rowId)
{
    for (const auto& group : content_.groups) {
        for (const auto& row : group.rows) {
            if (row.id != rowId || body_ == nullptr) {
                continue;
            }
            // O campo da linha: o botão de 236 px com o texto dela.
            for (auto* child : body_->getChildren()) {
                for (auto* button : child->getChildren()) {
                    auto* field = dynamic_cast<Button*>(button);
                    if (field != nullptr && field->getWidth() == kSelectWidth && field->getName() == utf(row.value)) {
                        pick(row, *field);
                        return;
                    }
                }
            }
        }
    }
}

void OptionsView::closeList()
{
    list_.reset();
}

void OptionsView::act(const options::Row& row, int arg, const juce::String& text)
{
    if (!onAction) {
        return;
    }
    // Depois do clique: a ação reconstrói as linhas, inclusive o botão que foi clicado.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<OptionsView>{this}, row, arg, text] {
        if (safe != nullptr && safe->onAction) {
            safe->onAction(row, arg, text);
        }
    });
}

void OptionsView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie"));
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(token("controle"));
    g.fillRect(bounds.withHeight(static_cast<float>(kHeader)).reduced(1.0f, 1.0f));
    g.setColour(token("fundo"));
    g.fillRect(1.0f, static_cast<float>(kHeader), static_cast<float>(kNav), bounds.getHeight() - kHeader - 1.0f);
    g.setColour(token("borda"));
    g.fillRect(static_cast<float>(kNav), static_cast<float>(kHeader), 1.0f, bounds.getHeight() - kHeader - 1.0f);
    g.setColour(token("texto-apoio"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);
    g.setColour(token("texto"));
    g.setFont(fonts::title(15.0f));
    g.drawText(utf("Opções"), juce::Rectangle<int>{12, 0, 200, kHeader}, juce::Justification::centredLeft, false);
}

void OptionsView::resized()
{
    close_->setBounds(getWidth() - 33, 3, 30, 26);
    int y = kHeader + 8;
    for (std::size_t i = 0; i < nav_.size(); ++i) {
        const auto id = std::string{options::sections[i].id};
        if (id == "projeto" || id == "sobre") {
            y += 12;
        }
        nav_[i]->setBounds(8, y, kNav - 16, 32);
        y += 34;
    }
    viewport_.setBounds(kNav + 1, kHeader, getWidth() - kNav - 2, getHeight() - kHeader - 1);
    closeList();
    if (body_ != nullptr) {
        const int scroll = viewport_.getViewPositionY();
        rebuild();
        viewport_.setViewPosition(0, scroll);
    }
}

bool OptionsView::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) {
        if (list_ != nullptr) {
            closeList();
        } else if (onClose) {
            onClose();
        }
        return true;
    }
    int index = options::sectionIndex(content_.section);
    const int count = static_cast<int>(options::sections.size());
    if (key == juce::KeyPress::downKey) {
        index = (index + 1) % count;
    } else if (key == juce::KeyPress::upKey) {
        index = (index + count - 1) % count;
    } else if (key == juce::KeyPress::homeKey) {
        index = 0;
    } else if (key == juce::KeyPress::endKey) {
        index = count - 1;
    } else {
        return false;
    }
    if (onSection) {
        onSection(options::sections[static_cast<std::size_t>(index)].id);
    }
    return true;
}
}  // namespace daw::ui
