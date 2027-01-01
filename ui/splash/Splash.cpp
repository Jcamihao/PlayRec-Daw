#include "ui/splash/Splash.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Disc.h"
#include "ui/widgets/Icons.h"

#include <cmath>

namespace daw::ui {
namespace {
constexpr float kSize = 560.0f;  // base do desenho
constexpr int kSmallSize = 480;  // telas com menos de 720 de altura

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

// Letras do mockup: px exatos e espaço de -0.045em (title() já aplica escala 0.9 e -0.02em).
juce::Font letters(float px)
{
    return fonts::title(px / 0.9f).withExtraKerningFactor(-0.045f);
}
}  // namespace

Splash::Splash(std::string projectName) : projectName_(std::move(projectName))
{
    setOpaque(true);
    setWantsKeyboardFocus(false);
    setSize(static_cast<int>(kSize), static_cast<int>(kSize));
}

void Splash::showOnDesktop()
{
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) {
        const auto area = display->userArea;
        const int side = area.getHeight() < 720 ? kSmallSize : static_cast<int>(kSize);
        setBounds(area.withSizeKeepingCentre(side, side));
    }
    addToDesktop(0);  // sem moldura, sombra nem botão na barra de tarefas; não fica por cima dos outros
    setVisible(true);
    toFront(false);
    shownAt_ = juce::Time::getMillisecondCounter();
    if (ThemeStore::instance().animationsEnabled()) {
        startTimerHz(30);
    }
    paintNow();
}

void Splash::paintNow()
{
    repaint();
    if (auto* peer = getPeer()) {
        peer->performAnyPendingRepaintsNow();  // o carregamento a seguir trava a thread da janela
    }
}

void Splash::setStage(splash::Stage stage)
{
    stage_ = stage;
    paintNow();
}

void Splash::setNoAudio()
{
    noAudio_ = true;
    paintNow();
}

void Splash::finish(std::function<bool()> asking, std::function<void()> done)
{
    asking_ = std::move(asking);
    done_ = std::move(done);
    ready_ = true;
    startTimerHz(30);
}

void Splash::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const bool animate = ThemeStore::instance().animationsEnabled();
    if (animate) {
        turn_ = std::fmod(turn_ + 1.0f / (30.0f * 1.8f), 1.0f);
    }
    if (fadeAt_ != 0) {
        const float alpha = 1.0f - static_cast<float>(now - fadeAt_) / 150.0f;
        if (alpha > 0.0f && animate) {
            setAlpha(alpha);
            return;
        }
        stopTimer();
        setVisible(false);
        if (done_) {
            done_();  // pode destruir este objeto: nada depois
        }
        return;
    }
    const bool asking = ready_ && asking_ && asking_();
    if (ready_ && splash::shouldClose(static_cast<int>(now - shownAt_), true, noAudio_, asking)) {
        fadeAt_ = now;
        if (asking) {
            setVisible(false);  // nunca cobre uma pergunta
        }
    }
    repaint();
}

void Splash::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / kSize));

    const auto line = [&g](const juce::String& text, const juce::Font& font, const char* colour, float x, float baseline) {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText(font, text, x, baseline);
        g.setColour(token(colour));
        glyphs.draw(g);
    };
    line("Play", letters(124.0f), "marca", 19.0f, 125.0f);
    line("Rec", letters(124.0f), "marca", 19.0f, 447.0f);
    const auto daw = letters(40.0f);
    line("DAW", daw, "texto-apoio", kSize - 28.0f - juce::GlyphArrangement::getStringWidth(daw, "DAW"), 447.0f);

    // Sulcos: de fora para dentro, um por etapa.
    std::array<GrooveState, 4> grooves;
    const int at = static_cast<int>(stage_);
    for (int i = 0; i < 4; ++i) {
        auto& groove = grooves[static_cast<std::size_t>(i)];
        groove.kind = i < at ? Groove::full : i == at ? Groove::spin : Groove::empty;
    }
    if (noAudio_ && at > 0) {
        grooves[0].kind = Groove::fail;
    }
    paintDisc(g, {272.0f, 158.0f, 232.0f, 232.0f}, grooves, turn_);
    paintMark(g, {kSize - 26.0f - 34.0f, 28.0f, 34.0f, 34.0f});

    const auto version = fonts::display(20.0f / 1.2f);
    const auto number = juce::String(DAW_VERSION);
    const float versionWidth = juce::GlyphArrangement::getStringWidth(version, number) + 2.0f;
    g.setFont(version);
    g.setColour(token("texto"));
    g.drawText(number, juce::Rectangle<float>{kSize - 28.0f - versionWidth, kSize - 44.0f, versionWidth, 20.0f},
               juce::Justification::centredRight, false);

    const float space = kSize - 56.0f - versionWidth - 20.0f;
    g.setFont(fonts::text(13.0f, 400));
    g.setColour(token("texto-apoio"));
    g.drawText(utf(splash::stageText(stage_, projectName_)), juce::Rectangle<float>{28.0f, kSize - 41.0f, space, 17.0f},
               juce::Justification::centredLeft, true);
    if (noAudio_ && at > 0) {
        drawIcon(g, Icon::warning, {28.0f, kSize - 63.0f, 14.0f, 14.0f}, token("aviso"));
        g.setColour(token("aviso"));
        g.setFont(fonts::text(13.0f, 600));
        g.drawText(utf(splash::noAudioWarning), juce::Rectangle<float>{50.0f, kSize - 65.0f, space - 22.0f, 17.0f},
                   juce::Justification::centredLeft, true);
    }
}
}  // namespace daw::ui
