#include "ui/widgets/KeyButton.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

namespace daw::ui {
namespace {
constexpr float kRadius = 2.0f;  // 2 * cantos (cantos = 1)
constexpr float kGap = 6.0f;
}  // namespace

KeyButton::Part KeyButton::Part::ofIcon(Icon icon, float size, bool onlyWide)
{
    Part part{Kind::icon};
    part.icon = icon;
    part.size = size;
    part.onlyWide = onlyWide;
    return part;
}

KeyButton::Part KeyButton::Part::ofText(juce::String text, bool onlyWide)
{
    Part part{Kind::text};
    part.text = std::move(text);
    part.onlyWide = onlyWide;
    return part;
}

KeyButton::Part KeyButton::Part::ofChevron()
{
    Part part{Kind::chevron};
    part.size = 10.0f;
    return part;
}

KeyButton::KeyButton(const juce::String& name) : juce::Button(name)
{
    setWantsKeyboardFocus(false);
}

void KeyButton::setParts(std::vector<Part> parts)
{
    parts_ = std::move(parts);
    repaint();
}

void KeyButton::setRole(Role role)
{
    role_ = role;
    setEnabled(role != Role::disabled);
    repaint();
}

void KeyButton::setCompact(bool compact)
{
    compact_ = compact;
}

bool KeyButton::pressedLook() const
{
    return role_ == Role::on || role_ == Role::play || role_ == Role::rec || role_ == Role::active;
}

std::vector<KeyButton::Part> KeyButton::visibleParts() const
{
    std::vector<Part> visible;
    for (const auto& part : parts_) {
        if (!(compact_ && part.onlyWide)) {
            visible.push_back(part);
        }
    }
    return visible;
}

int KeyButton::preferredWidth() const
{
    if (fixedWidth_ > 0) {
        return fixedWidth_;
    }
    const auto font = fonts::text(textPx_, 600);
    float width = 0.0f;
    const auto parts = visibleParts();
    for (const auto& part : parts) {
        if (part.kind == Part::Kind::text) {
            width += font.getStringWidthFloat(part.text);
        } else {
            width += part.size;
        }
    }
    if (parts.size() > 1) {
        width += kGap * static_cast<float>(parts.size() - 1);
    }
    return static_cast<int>(width + 2.0f * static_cast<float>(padding_) + 0.5f);
}

void KeyButton::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    auto bounds = getLocalBounds().toFloat();
    juce::Colour background, foreground;
    switch (role_) {
        case Role::dim: background = token("controle"); foreground = token("texto-apoio"); break;
        case Role::on: background = token("ligado"); foreground = token("ligado-texto"); break;
        case Role::play: background = token("destaque"); foreground = token("destaque-texto"); break;
        case Role::armed: background = token("controle"); foreground = token("gravacao"); break;
        case Role::rec: background = token("gravacao"); foreground = token("gravacao-texto"); break;
        case Role::disabled: background = token("superficie-2"); foreground = token("texto-desabilitado"); break;
        case Role::alert: background = token("aviso-fundo"); foreground = token("aviso"); break;
        case Role::solidAlert: background = token("aviso"); foreground = token("texto-inverso"); break;
        case Role::solid: background = token("destaque"); foreground = token("destaque-texto"); break;
        case Role::active: background = token("controle-ativo"); foreground = token("texto"); break;
        case Role::normal: background = token("controle"); foreground = token("texto"); break;
    }
    const bool hoverable = role_ == Role::normal || role_ == Role::dim;
    if (hoverable && isButtonDown) {
        background = token("controle-pressionado");
    } else if (hoverable && isMouseOver) {
        background = token("controle-hover");
    }

    g.setColour(background);
    g.fillRoundedRectangle(bounds, kRadius);
    if (pressedLook()) {
        juce::Path clip;
        clip.addRoundedRectangle(bounds, kRadius);
        g.saveState();
        g.reduceClipRegion(clip);
        g.setColour(token("lampada"));
        g.fillRect(bounds.removeFromBottom(3.0f));
        g.restoreState();
    } else {
        g.setColour(token("controle-ativo"));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), kRadius, 1.0f);
    }

    const auto parts = visibleParts();
    const auto font = fonts::text(textPx_, 600);
    float total = 0.0f;
    for (const auto& part : parts) {
        total += part.kind == Part::Kind::text ? font.getStringWidthFloat(part.text) : part.size;
    }
    if (parts.size() > 1) {
        total += kGap * static_cast<float>(parts.size() - 1);
    }
    float x = (static_cast<float>(getWidth()) - total) * 0.5f;
    const float centreY = static_cast<float>(getHeight()) * 0.5f;
    g.setColour(foreground);
    for (const auto& part : parts) {
        if (part.kind == Part::Kind::text) {
            const auto width = font.getStringWidthFloat(part.text);
            g.setFont(font);
            g.drawText(part.text, juce::Rectangle<float>{x, 0.0f, width + 1.0f, static_cast<float>(getHeight())},
                       juce::Justification::centredLeft, false);
            x += width;
        } else {
            const auto icon = part.kind == Part::Kind::chevron ? Icon::chevron : part.icon;
            const auto colour = part.kind == Part::Kind::chevron ? token("texto-apoio") : foreground;
            drawIcon(g, icon, {x, centreY - part.size * 0.5f, part.size, part.size}, colour);
            x += part.size;
        }
        x += kGap;
    }
}

IconButton::IconButton(Icon icon, const juce::String& name) : juce::Button(name), icon_(icon)
{
    setWantsKeyboardFocus(false);
}

void IconButton::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    if (isButtonDown) {
        g.fillAll(token("controle-pressionado"));
    } else if (isMouseOver) {
        g.fillAll(token("controle-hover"));
    }
    const auto centre = getLocalBounds().toFloat().getCentre();
    drawIcon(g, icon_, {centre.x - 5.0f, centre.y - 5.0f, 10.0f, 10.0f}, token("texto-apoio"));
}
}  // namespace daw::ui
