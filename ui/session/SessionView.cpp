#include "ui/session/SessionView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
constexpr int kTopBarH = 44;
constexpr int kRightCol = 156;      // coluna pinada (cenas e master) mais a folga
constexpr int kWideWidth = 1440;    // abaixo disto a contagem de cenas some (classe larga do mockup)
constexpr int kMaxScenes = 256;
constexpr int kTickHz = 10;

juce::String trackName(TrackKind kind, int count)
{
    return juce::String::fromUTF8(kind == TrackKind::midi ? "MIDI " : "\xc3\x81udio ") + juce::String{count};
}
}  // namespace

SessionKey::SessionKey(juce::String label, const char* fill, const char* ink, float textPx)
    : juce::Button(label), label_(std::move(label)), fill_(fill), ink_(ink), textPx_(textPx)
{
    setWantsKeyboardFocus(false);
}

int SessionKey::preferredWidth() const
{
    return static_cast<int>(std::ceil(fonts::text(textPx_, 600).getStringWidthFloat(label_))) + 22;
}

void SessionKey::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto area = getLocalBounds().toFloat();
    juce::Colour fill = token(fill_);
    if (isButtonDown) {
        fill = token("controle-pressionado");
    } else if (isMouseOver) {
        fill = token("controle-hover");
    }
    draw::drawKey(g, area, fill, false, 3.0f);
    g.setFont(fonts::text(textPx_, 600));
    g.setColour(token(ink_));
    g.drawText(label_, area, juce::Justification::centred, false);
}

SessionView::Empty::Empty()
    : audio_(juce::String::fromUTF8("Faixa de \xc3\xa1udio"), "destaque", "destaque-texto", 13.0f),
      midi_("Faixa MIDI", "controle", "texto", 13.0f)
{
    addAndMakeVisible(audio_);
    addAndMakeVisible(midi_);
    audio_.onClick = [this] {
        if (onAudio) {
            onAudio();
        }
    };
    midi_.onClick = [this] {
        if (onMidi) {
            onMidi();
        }
    };
}

void SessionView::Empty::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const float centre = area.getCentreY();
    g.setColour(token("texto"));
    g.setFont(fonts::title(24.0f));
    g.drawText("Nenhuma faixa ainda", juce::Rectangle<float>{0.0f, centre - 58.0f, area.getWidth(), 32.0f},
               juce::Justification::centred, false);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(14.0f, 400));
    g.drawText("Cada faixa vira uma coluna, e cada cena é uma linha.",
               juce::Rectangle<float>{0.0f, centre - 22.0f, area.getWidth(), 20.0f}, juce::Justification::centred, false);
}

void SessionView::Empty::resized()
{
    const auto area = getLocalBounds();
    const int y = area.getCentreY() + 14;
    audio_.setBounds(area.getCentreX() - 150, y, 150, 36);
    midi_.setBounds(area.getCentreX() + 8, y, 150, 36);
}

SessionView::SessionView(Backend& backend)
    : backend_(backend),
      grid_(backend),
      addTrack_("+ Faixa", "superficie-2", "texto"),
      addScene_("+ Cena", "superficie-2", "texto")
{
    addAndMakeVisible(addTrack_);
    addAndMakeVisible(addScene_);
    addTrack_.onClick = [this] { addTrack(TrackKind::audio); };
    addScene_.onClick = [this] { addScene(); };

    scroll_.setViewedComponent(&grid_, false);
    scroll_.setScrollBarsShown(true, true);
    addAndMakeVisible(scroll_);
    scroll_.onMoved = [this] {
        grid_.setView(scroll_.getViewArea());
        grid_.repaint();
    };

    empty_.onAudio = [this] { addTrack(TrackKind::audio); };
    empty_.onMidi = [this] { addTrack(TrackKind::midi); };
    addAndMakeVisible(empty_);

    grid_.onStatus = [this](const daw::Status& status) { report(status); };
    grid_.onChanged = [this] { refresh(); };
    startTimerHz(kTickHz);
}

SessionView::~SessionView()
{
    stopTimer();
}

void SessionView::timerCallback()
{
    if (isShowing()) {
        refresh();
    }
}

void SessionView::report(const daw::Status& status)
{
    if (!status.ok() && onStatus) {
        onStatus(status);
    }
}

void SessionView::refresh()
{
    const auto device = backend_.devices().status();
    grid_.setModel(session::readSession(backend_, !device.input.empty()));
    scenes_ = grid_.model().scenes;
    projectOpen_ = grid_.model().projectOpen;
    empty_.setVisible(projectOpen_ && grid_.model().tracks.empty());
    layoutContent();
    grid_.setView(scroll_.getViewArea());
    grid_.repaint();
    repaint();
}

void SessionView::layoutContent()
{
    const auto size = grid_.contentSize(scroll_.getWidth(), scroll_.getHeight());
    grid_.setSize(std::max(size.x, scroll_.getWidth()), std::max(size.y, scroll_.getHeight()));
}

void SessionView::resized()
{
    const auto area = getLocalBounds();
    scroll_.setBounds(0, kTopBarH, area.getWidth(), area.getHeight() - kTopBarH);
    empty_.setBounds(0, kTopBarH, area.getWidth() - kRightCol, area.getHeight() - kTopBarH);
    wide_ = area.getWidth() >= kWideWidth;
    const int addTrackW = addTrack_.preferredWidth();
    addTrack_.setBounds(8, 8, addTrackW, 28);
    addScene_.setBounds(addTrack_.getRight() + 8, 8, addScene_.preferredWidth(), 28);
    layoutContent();
    grid_.setView(scroll_.getViewArea());
}

void SessionView::addTrack(TrackKind kind)
{
    if (!projectOpen_) {
        return;
    }
    const int count = static_cast<int>(grid_.model().tracks.size()) + 1;
    const auto added = backend_.tracks().add(kind, trackName(kind, count).toStdString());
    if (!added.ok()) {
        report(Error{added.error().message});
    }
    refresh();
}

void SessionView::addScene()
{
    if (!projectOpen_) {
        return;
    }
    if (scenes_ >= kMaxScenes) {
        report(Error{"número de cenas inválido (1 a 256)"});
        return;
    }
    report(backend_.session().ensureScenes(scenes_ + 1));
    refresh();
}

void SessionView::applyPreview(Preview preview, int trackIndex, int scene)
{
    refresh();
    switch (preview) {
        case Preview::none: break;
        case Preview::midi: grid_.openPopup(trackIndex, scene, SessionGrid::Popup::midi); break;
        case Preview::menu: grid_.openPopup(trackIndex, scene, SessionGrid::Popup::menu); break;
        case Preview::colour: grid_.openPopup(trackIndex, scene, SessionGrid::Popup::colour); break;
    }
    resized();
}

void SessionView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
    const auto bar = juce::Rectangle<float>{0.0f, 0.0f, static_cast<float>(getWidth()), static_cast<float>(kTopBarH)};
    g.setColour(token("superficie"));
    g.fillRect(bar);
    g.setColour(token("borda"));
    g.fillRect(0.0f, static_cast<float>(kTopBarH - 1), static_cast<float>(getWidth()), 1.0f);
    if (wide_ && projectOpen_) {
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawText(juce::String{scenes_} + " cenas de " + juce::String{kMaxScenes},
                   juce::Rectangle<int>{addScene_.getRight() + 12, 0, 220, kTopBarH}, juce::Justification::centredLeft, false);
    }
}
}  // namespace daw::ui
