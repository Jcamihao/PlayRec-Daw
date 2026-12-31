#include "ui/shell/navigator/NavContent.h"

#include <algorithm>

namespace daw::ui::nav {
namespace {
constexpr int kRow = 24;
constexpr int kBar = 10;  // barra de rolagem
const char* const kTags[] = {"Bateria", "Loop", "Voz", "Curto"};

juce::String utf(const char* value)
{
    return juce::String::fromUTF8(value);
}

// Texto do botão do cartão; vazio = o cartão não tem botão.
juce::String cardAction(const Row& row, const juce::String& target)
{
    switch (row.kind) {
        case Row::Kind::instrument: return "Criar faixa com ele";
        case Row::Kind::plugin:
            if (row.choice.source == InstrumentSource::vst) {
                return "Criar faixa com ele";
            }
            [[fallthrough]];
        case Row::Kind::effect: return target.isEmpty() ? juce::String{"Escolha uma faixa"} : "Inserir em " + target;
        case Row::Kind::project: return "Abrir projeto";
        default: return {};
    }
}

bool hasCard(const Row& row)
{
    return row.kind != Row::Kind::folder && row.kind != Row::Kind::sample && row.kind != Row::Kind::group;
}
}  // namespace

void Content::setModel(Model model)
{
    const auto* before = selectedRow();
    const auto key = before != nullptr ? before->key : std::string{};
    model_ = std::move(model);
    selected_ = -1;
    for (int i = 0; i < static_cast<int>(model_.rows.size()) && !key.empty(); ++i) {
        if (model_.rows[static_cast<std::size_t>(i)].key == key) {
            selected_ = i;
        }
    }
    repaint();
}

void Content::select(int index)
{
    selected_ = index >= 0 && index < static_cast<int>(model_.rows.size()) ? index : -1;
    repaint();
}

const Row* Content::selectedRow() const
{
    return selected_ >= 0 && selected_ < static_cast<int>(model_.rows.size())
        ? &model_.rows[static_cast<std::size_t>(selected_)]
        : nullptr;
}

int Content::headerHeight() const
{
    int height = 6 + 22 + 7 + 1;
    if (model_.groups) {
        height += 6 + 24;
    }
    if (model_.tags) {
        int x = 0;
        int lines = 1;
        for (const auto* tag : kTags) {
            const int width = textWidth(tag, 11.0f, 600) + 12;
            if (x + width > getWidth() - 16) {
                ++lines;
                x = 0;
            }
            x += width + 4;
        }
        height += 6 + lines * 22 + (lines - 1) * 4;
    }
    return height;
}

int Content::cardHeight() const
{
    const auto* row = selectedRow();
    if (row == nullptr || !hasCard(*row)) {
        return 0;
    }
    const int lines = paragraph(nullptr, row->detail, {10, 0, getWidth() - 20, 200}, 12.0f, juce::Colours::white,
                                juce::Justification::topLeft, 1.4f);
    return 10 + 17 + 4 + lines + (cardAction(*row, model_.target).isEmpty() ? 0 : 9 + 30) + 10;
}

juce::Rectangle<int> Content::listArea() const
{
    const int top = headerHeight();
    return {0, top, getWidth(), std::max(0, getHeight() - top - cardHeight())};
}

int Content::rowAt(juce::Point<int> at) const
{
    if (!listArea().contains(at)) {
        return -1;
    }
    const int index = (at.y - listArea().getY() - 4 + scroll_) / kRow;
    return index >= 0 && index < static_cast<int>(model_.rows.size()) ? index : -1;
}

void Content::button(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& label, bool primary,
                     std::function<void()> click, float px)
{
    box(g, area.toFloat(), primary ? "destaque" : "controle");
    text(g, label, area.reduced(4, 0), px, 600, token(primary ? "destaque-texto" : "texto"), juce::Justification::centred);
    hits_.push_back({area, std::move(click)});
}

void Content::paint(juce::Graphics& g)
{
    hits_.clear();
    g.fillAll(token("fundo"));
    paintHeader(g);
    if (model_.rows.empty()) {
        paintEmpty(g);
    } else {
        paintRows(g);
    }
    paintCard(g);
}

void Content::paintHeader(juce::Graphics& g)
{
    const int w = getWidth();
    const int height = headerHeight();
    g.setColour(token("superficie"));
    g.fillRect(0, 0, w, height);
    g.setColour(token("borda"));
    g.fillRect(0, height - 1, w, 1);

    text(g, model_.column, {8, 6, w - 60, 22}, 12.0f, 600, token("texto"));
    const float x = static_cast<float>(std::min(w - 56, 8 + textWidth(model_.column, 12.0f, 600) + 6));
    juce::Path arrow;
    arrow.addTriangle(x + 4.0f, 14.0f, x + 8.0f, 20.0f, x, 20.0f);
    g.setColour(token("texto-apoio"));
    g.fillPath(arrow);
    text(g, model_.count, {w - 60, 6, 52, 22}, 12.0f, 400, token("texto-apoio"), juce::Justification::centredRight);

    int chipX = 8;
    int chipY = 34;
    const auto chip = [&](const juce::String& label, bool on, int chipHeight, std::function<void()> click) {
        const int width = textWidth(label, 11.0f, 600) + 12;
        if (chipX + width > w - 8 && chipX > 8) {
            chipX = 8;
            chipY += chipHeight + 4;
        }
        const juce::Rectangle<int> area{chipX, chipY, width, chipHeight};
        box(g, area.toFloat(), on ? "ligado" : "superficie-2", 1.0f);
        text(g, label, area, 11.0f, 600, token(on ? "ligado-texto" : "texto"), juce::Justification::centred);
        hits_.push_back({area, std::move(click)});
        chipX += width + 4;
    };
    if (model_.groups) {
        chip("Tipo", !model_.byMaker, 24, [this] { onGroupBy(false); });
        chipX -= 2;
        chip("Fabricante", model_.byMaker, 24, [this] { onGroupBy(true); });
        const juce::Rectangle<int> scan{w - 8 - 24, chipY, 24, 24};
        box(g, scan.toFloat(), "controle");
        draw(g, glyph::scan16, scan.toFloat().reduced(5.0f), token("texto"), 1.7f, 16.0f);
        hits_.push_back({scan, [this] { onScan(); }});
    }
    if (model_.tags) {
        for (const auto* tag : kTags) {
            chip(tag, model_.activeTags.count(tag) != 0, 22, [this, name = std::string{tag}] { onTag(name); });
        }
    }
}

void Content::paintRows(juce::Graphics& g)
{
    const auto list = listArea();
    const int content = static_cast<int>(model_.rows.size()) * kRow + 12;
    scroll_ = std::clamp(scroll_, 0, std::max(0, content - list.getHeight()));
    const bool scrolling = content > list.getHeight();
    const bool samplesList = model_.tags || model_.narrow;
    juce::Graphics::ScopedSaveState state{g};
    g.reduceClipRegion(list);
    for (int i = std::max(0, scroll_ / kRow - 1); i < static_cast<int>(model_.rows.size()); ++i) {
        const auto& row = model_.rows[static_cast<std::size_t>(i)];
        const juce::Rectangle<int> area{4, list.getY() + 4 + i * kRow - scroll_, getWidth() - 8 - (scrolling ? kBar : 0), kRow};
        if (area.getY() > list.getBottom()) {
            break;
        }
        if (i == selected_) {
            box(g, area.toFloat(), "controle-ativo", 1.0f);
        }
        const auto ink = token("texto");
        const auto metaInk = token(i == selected_ ? "texto" : "texto-apoio");
        int x = area.getX() + (row.expandable ? 4 : 6) + row.depth * (model_.narrow ? 7 : 11);
        const float middle = static_cast<float>(area.getY()) + 12.0f;
        if (row.expandable) {
            auto chevron = juce::Drawable::parseSVGPath(row.open ? "M3 5.5 8 10.5 13 5.5" : "M5.5 3 10.5 8 5.5 13");
            chevron.applyTransform(juce::AffineTransform::scale(10.0f / 16.0f).translated(static_cast<float>(x), middle - 5.0f));
            g.setColour(ink);
            g.strokePath(chevron, juce::PathStrokeType{1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
            x += 16;
        }
        // estreito: pasta e sample sem ícone, para o nome caber
        const bool plain = model_.narrow && samplesList
                           && (row.kind == Row::Kind::folder || row.kind == Row::Kind::sample);
        if (!plain && row.kind != Row::Kind::group) {
            draw(g, row.icon, {static_cast<float>(x), middle - 7.0f, 14.0f, 14.0f}, ink);
            x += 20;
        }
        const int metaWidth = row.meta.isEmpty() ? 0 : textWidth(row.meta, 11.0f, 400) + 2;
        const int marks = (row.mark.colour != 0 ? 14 : 0) + (row.mark.favourite ? 17 : 0);
        const int room = std::max(0, area.getRight() - 6 - metaWidth - 6 - marks - x);
        const int weight = row.expandable ? 500 : 400;
        const int nameWidth = std::min(room, textWidth(row.name, 12.0f, weight) + 1);
        text(g, row.name, {x, area.getY(), nameWidth, kRow}, 12.0f, weight, ink);
        x += nameWidth + 6;
        if (row.mark.colour != 0) {
            g.setColour(token("paleta-" + juce::String{row.mark.colour}));
            g.fillRect(juce::Rectangle<float>{static_cast<float>(x), middle - 4.0f, 8.0f, 8.0f});
            x += 14;
        }
        if (row.mark.favourite) {
            draw(g, glyph::star16, {static_cast<float>(x), middle - 5.5f, 11.0f, 11.0f}, ink, 1.0f, 16.0f);
        }
        text(g, row.meta, {area.getRight() - 6 - metaWidth, area.getY(), metaWidth, kRow}, 11.0f, 400, metaInk,
             juce::Justification::centredRight);
    }
    if (scrolling) {
        const float track = static_cast<float>(list.getHeight());
        const float thumb = std::max(24.0f, track * track / static_cast<float>(content));
        const float y = static_cast<float>(list.getY())
                        + (track - thumb) * static_cast<float>(scroll_) / static_cast<float>(content - list.getHeight());
        box(g, {static_cast<float>(getWidth() - 8), y, 6.0f, thumb}, "controle-ativo", 3.0f);
    }
}

void Content::paintCard(juce::Graphics& g)
{
    const int height = cardHeight();
    if (height == 0) {
        return;
    }
    const auto& row = *selectedRow();
    juce::Rectangle<int> card{0, getHeight() - height, getWidth(), height};
    g.setColour(token("superficie"));
    g.fillRect(card);
    g.setColour(token("borda"));
    g.fillRect(card.withHeight(1));
    auto inner = card.reduced(10, 10);
    text(g, row.name, inner.removeFromTop(17), 14.0f, 700, token("texto"));
    inner.removeFromTop(4);
    const auto action = cardAction(row, model_.target);
    paragraph(&g, row.detail, inner.withTrimmedBottom(action.isEmpty() ? 0 : 39), 12.0f, token("texto-apoio"),
              juce::Justification::topLeft, 1.4f);
    if (!action.isEmpty()) {
        button(g, inner.removeFromBottom(30), action, false, [this] { onCard(selected_); });
    }
}

void Content::paintEmpty(juce::Graphics& g)
{
    const auto area = listArea().reduced(20, 0);
    const bool searched = !model_.query.empty() || !model_.activeTags.empty();
    const auto title = searched ? utf("Nada com “") + utf(model_.query.c_str()) + utf("”") : utf("Nada por aqui ainda");
    const auto message = !searched ? utf("Adicione uma pasta de samples ou procure seus plugins VST3.")
                         : model_.activeTags.empty()
                             ? utf("A busca procura no nome.")
                             : "A tag " + utf(model_.activeTags.begin()->c_str()) + utf(" também está ligada.");
    const int titleHeight = 22;
    const int messageHeight = paragraph(nullptr, message, {0, 0, area.getWidth(), 300}, 13.0f, juce::Colours::white);
    const int buttons = searched ? 34 : 34 + 10 + 34;
    int y = area.getY() + std::max(0, (area.getHeight() - titleHeight - 10 - messageHeight - 16 - buttons) / 2);
    g.setColour(token("texto"));
    g.setFont(fonts::title(area.getWidth() < 160 ? 15.0f : 18.0f));
    g.drawFittedText(title, area.getX(), y, area.getWidth(), titleHeight, juce::Justification::centred, 1, 0.8f);
    y += titleHeight + 10;
    paragraph(&g, message, {area.getX(), y, area.getWidth(), messageHeight + 4}, 13.0f, token("texto-apoio"),
              juce::Justification::centredTop);
    y += messageHeight + 16;
    const auto place = [&](const juce::String& label) {
        const int width = std::min(area.getWidth() + 24, textWidth(label, 13.0f, 600) + 28);
        return juce::Rectangle<int>{(getWidth() - width) / 2, y, width, 34};
    };
    if (searched) {
        button(g, place("Limpar busca e tags"), "Limpar busca e tags", true, [this] { onClear(); });
    } else {
        button(g, place("Adicionar pasta"), "Adicionar pasta", true, [this] { onAddPlace(); });
        y += 44;
        button(g, place("Escanear plugins"), "Escanear plugins", false, [this] { onScan(); });
    }
}

void Content::resized()
{
    repaint();
}

void Content::mouseDown(const juce::MouseEvent& e)
{
    dragging_ = false;
    if (const int index = rowAt(e.getPosition()); index >= 0) {
        if (!model_.rows[static_cast<std::size_t>(index)].expandable) {
            selected_ = index;
            repaint();
        }
    }
}

void Content::mouseDrag(const juce::MouseEvent& e)
{
    if (rowAt(e.getMouseDownPosition()) < 0 || selected_ < 0 || (!dragging_ && e.getDistanceFromDragStart() < 6)) {
        return;
    }
    dragging_ = true;
    if (onDrag) {
        onDrag(selected_, e.getScreenPosition(), false);
    }
}

void Content::mouseUp(const juce::MouseEvent& e)
{
    if (dragging_) {
        dragging_ = false;
        if (onDrag) {
            onDrag(selected_, e.getScreenPosition(), true);
        }
        return;
    }
    if (const int index = rowAt(e.getPosition()); index >= 0 && index == rowAt(e.getMouseDownPosition())) {
        if (e.mods.isPopupMenu()) {
            if (!model_.rows[static_cast<std::size_t>(index)].expandable && onMenu) {
                onMenu(index, e.getPosition());
            }
        } else if (onPick) {
            onPick(index);
        }
        return;
    }
    for (const auto& hit : hits_) {
        if (hit.area.contains(e.getPosition()) && hit.area.contains(e.getMouseDownPosition())) {
            const auto click = hit.click;  // o clique pode refazer a lista
            click();
            return;
        }
    }
}

void Content::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (const int index = rowAt(e.getPosition()); index >= 0 && onDouble) {
        onDouble(index);
    }
}

void Content::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    scroll_ -= juce::roundToInt(wheel.deltaY * 120.0f);
    repaint();
}
}  // namespace daw::ui::nav
