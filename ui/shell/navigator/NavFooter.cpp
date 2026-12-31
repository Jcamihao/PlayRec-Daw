#include "ui/shell/navigator/NavFooter.h"

#include <algorithm>
#include <cmath>

namespace daw::ui::nav {
namespace {
constexpr int kBins = 91;
constexpr int kSecondRow = 53;
constexpr double kMinDb = -36.0;  // curso do volume: -36..+6 dB, -6 perto do meio
constexpr double kMaxDb = 6.0;

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}
}  // namespace

Footer::Footer()
{
    // ponytail: o andamento só vale quando o motor tiver warping (fase 9); até lá o botão fica apagado.
    setTooltip(juce::String::fromUTF8("Seguir andamento ainda não funciona: a escuta toca na velocidade do arquivo"));
}

void Footer::setFile(const juce::File& file, bool play)
{
    if (preview_ == nullptr) {
        return;
    }
    if (file != file_) {
        stop();
        file_ = file;
        const auto info = preview_->inspect(toPath(file), kBins);
        peaks_ = info.ok() ? info.value().peaks : std::vector<float>{};
    }
    if (play && preview_->play(toPath(file_)).ok()) {
        startTimerHz(30);
    }
    repaint();
}

void Footer::setWide(bool wide)
{
    wide_ = wide;
    repaint();
}

void Footer::stop()
{
    stopTimer();
    if (preview_ != nullptr) {
        preview_->stop();
    }
    repaint();
}

void Footer::toggle()
{
    if (preview_ == nullptr || file_ == juce::File{}) {
        return;
    }
    if (preview_->playing()) {
        stop();
    } else {
        setFile(file_, true);
    }
}

void Footer::timerCallback()
{
    if (preview_ == nullptr || !preview_->playing()) {
        stopTimer();
    }
    repaint();
}

juce::Rectangle<int> Footer::followArea() const
{
    const int width = wide_ ? 8 + 17 + 6 + textWidth("Andamento", 12.0f, 600) + 8 : 33;
    return {getWidth() - 10 - width, kSecondRow, width, 26};
}

juce::Rectangle<int> Footer::sliderArea() const
{
    return {32, kSecondRow + 3, std::max(24, followArea().getX() - 8 - 32), 20};
}

void Footer::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    g.setColour(token("borda"));
    g.fillRect(0, 0, getWidth(), 1);

    const bool playing = preview_ != nullptr && preview_->playing();
    const auto button = playArea().toFloat();
    box(g, button, playing ? "destaque" : "controle");
    g.setColour(token(playing ? "destaque-texto" : "texto"));
    if (playing) {
        g.fillRoundedRectangle(button.withSizeKeepingCentre(12.0f, 12.0f), 2.0f);
    } else {
        auto play = juce::Drawable::parseSVGPath("M3 1.8v12.4a.8.8 0 0 0 1.2.7l10-6.2a.8.8 0 0 0 0-1.4l-10-6.2a.8.8 0 0 0-1.2.7z");
        play.applyTransform(juce::AffineTransform::translation(button.getCentreX() - 8.0f, button.getCentreY() - 8.0f));
        g.fillPath(play);
    }

    const auto wave = waveArea().toFloat();
    g.setColour(token("campo"));
    g.fillRect(wave);
    if (!peaks_.empty()) {
        const float step = wave.getWidth() / static_cast<float>(peaks_.size() - 1);
        const float middle = wave.getCentreY();
        const float half = wave.getHeight() * 0.44f;
        juce::Path path;
        const auto level = [&](std::size_t i) { return std::max(0.02f, peaks_[i]) * half; };
        path.startNewSubPath(wave.getX(), middle - level(0));
        for (std::size_t i = 1; i < peaks_.size(); ++i) {
            path.lineTo(wave.getX() + step * static_cast<float>(i), middle - level(i));
        }
        for (std::size_t i = peaks_.size(); i-- > 0;) {
            path.lineTo(wave.getX() + step * static_cast<float>(i), middle + level(i));
        }
        path.closeSubPath();
        g.setColour(token("visor-texto"));
        g.fillPath(path);
    }
    if (playing) {
        g.setColour(token("cursor"));
        g.fillRect(wave.getX() + wave.getWidth() * static_cast<float>(preview_->progress()), wave.getY(), 2.0f, wave.getHeight());
    }

    draw(g, glyph::speaker16, {10.0f, kSecondRow + 6.0f, 14.0f, 14.0f}, token("texto-apoio"), 1.6f, 16.0f);
    const auto slider = sliderArea();
    g.setColour(token("campo"));
    g.fillRect(slider.getX(), slider.getY() + 8, slider.getWidth(), 4);
    const double db = preview_ != nullptr ? preview_->gainDb() : -6.0;
    const float position = static_cast<float>(std::clamp((db - kMinDb) / (kMaxDb - kMinDb), 0.0, 1.0));
    // o meio do mockup é -6 dB
    const float shown = db <= -6.0 ? 0.5f * position / static_cast<float>((-6.0 - kMinDb) / (kMaxDb - kMinDb))
                                   : 0.5f + 0.5f * static_cast<float>((db + 6.0) / (kMaxDb + 6.0));
    const float x = static_cast<float>(slider.getX()) + shown * static_cast<float>(slider.getWidth());
    box(g, {x - 6.0f, static_cast<float>(slider.getY() + 1), 12.0f, 18.0f}, "fader", 1.0f);
    g.setColour(token("gravacao"));
    g.fillRect(x - 1.0f, static_cast<float>(slider.getY() + 1), 2.0f, 18.0f);

    const auto follow = followArea();
    box(g, follow.toFloat(), "controle");
    draw(g, glyph::metronome16, {static_cast<float>(follow.getX() + 8), follow.getY() + 4.5f, 17.0f, 17.0f}, token("texto"),
         1.5f, 16.0f);
    if (wide_) {
        text(g, "Andamento", follow.withTrimmedLeft(8 + 17 + 6), 12.0f, 600, token("texto"));
    }
}

void Footer::setVolumeAt(int x)
{
    if (preview_ == nullptr) {
        return;
    }
    const auto slider = sliderArea();
    const double at = std::clamp((x - slider.getX()) / static_cast<double>(slider.getWidth()), 0.0, 1.0);
    preview_->setGainDb(at <= 0.5 ? kMinDb + (-6.0 - kMinDb) * at * 2.0 : -6.0 + (kMaxDb + 6.0) * (at - 0.5) * 2.0);
    repaint();
}

void Footer::mouseDown(const juce::MouseEvent& e)
{
    if (playArea().contains(e.getPosition())) {
        toggle();
    } else if (sliderArea().expanded(6, 4).contains(e.getPosition())) {
        setVolumeAt(e.x);
    }
}

void Footer::mouseDrag(const juce::MouseEvent& e)
{
    if (sliderArea().expanded(6, 4).contains(e.getMouseDownPosition())) {
        setVolumeAt(e.x);
    }
}
}  // namespace daw::ui::nav
