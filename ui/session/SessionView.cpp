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
constexpr int kRightCol = 146;      // coluna pinada (cenas e master) mais a folga
constexpr int kWideWidth = 1440;    // abaixo disto a contagem de cenas some (classe larga do mockup)
constexpr int kMaxScenes = 256;
constexpr int kScrollBar = 8;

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
    g.drawText(juce::String::fromUTF8("Cada faixa vira uma coluna, e cada cena \xc3\xa9 uma linha."),
               juce::Rectangle<float>{0.0f, centre - 22.0f, area.getWidth(), 20.0f}, juce::Justification::centred, false);
}

void SessionView::Empty::resized()
{
    const auto area = getLocalBounds();
    const int y = area.getCentreY() + 18;
    const int audioW = audio_.preferredWidth() + 10;
    const int midiW = midi_.preferredWidth() + 10;
    const int x = area.getCentreX() - (audioW + 8 + midiW) / 2;
    audio_.setBounds(x, y, audioW, 36);
    midi_.setBounds(x + audioW + 8, y, midiW, 36);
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
    scroll_.setScrollBarThickness(kScrollBar);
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
}

SessionView::~SessionView()
{
    scroll_.setViewedComponent(nullptr, false);
}

void SessionView::visibilityChanged()
{
    if (!isVisible()) {
        grid_.closePopups();  // nada fica aberto na vista escondida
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
    const auto path = backend_.project().path();
    const auto project = path.ok() ? juce::String{path.value().c_str()} : juce::String{};
    if (project != project_) {
        project_ = project;
        grid_.closePopups();
    }
    auto model = session::readSession(backend_, !device.input.empty());
    if (demo_) {
        demo_(model);
    }
    mutedTrack_.clear();
    for (const auto& track : model.tracks) {
        if (mutedTrack_.isEmpty() && model.timelineMuted(track.id)) {
            mutedTrack_ = track.name;
        }
    }
    for (auto* bar : {&scroll_.getHorizontalScrollBar(), &scroll_.getVerticalScrollBar()}) {
        bar->setColour(juce::ScrollBar::thumbColourId, token("controle-ativo"));
        bar->setColour(juce::ScrollBar::trackColourId, token("superficie"));
    }
    grid_.setModel(std::move(model));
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
    // a barra de rolagem tira espaço do trecho visível
    int w = scroll_.getWidth();
    int h = scroll_.getHeight();
    if (grid_.contentSize(w, h).y > h) {
        w -= kScrollBar;
    }
    if (grid_.contentSize(w, h).x > w) {
        h -= kScrollBar;
    }
    const auto size = grid_.contentSize(w, h);
    grid_.setSize(std::max(size.x, w), std::max(size.y, h));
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

std::optional<Id> SessionView::trackAt(juce::Point<int> at) const
{
    if (!scroll_.getBounds().contains(at)) {
        return std::nullopt;
    }
    return grid_.trackAt(grid_.getLocalPoint(this, at));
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
    report(backend_.session().ensureScenes(scenes_ + 1));  // conta a partir das linhas na tela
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
    if (mutedTrack_.isEmpty()) {
        return;
    }
    // aviso centrado no espaço que sobra depois da contagem de cenas
    const float left = static_cast<float>(addScene_.getRight() + (wide_ ? 140 : 8));
    const auto text = mutedTrack_ + juce::String::fromUTF8(": timeline muda at\xc3\xa9 voc\xc3\xaa parar o transporte.");
    const auto font = fonts::text(12.0f, 500);
    const float space = static_cast<float>(getWidth()) - 8.0f - left;
    const float width = std::min(space, std::ceil(font.getStringWidthFloat(text)) + 45.0f);
    auto badge = juce::Rectangle<float>{left + (space - width) / 2.0f, 8.0f, width, 28.0f};
    g.setColour(token("aviso-fundo"));
    g.fillRoundedRectangle(badge, 3.0f);
    badge.reduce(11.0f, 0.0f);
    draw::drawSvg(g, badge.removeFromLeft(14.0f).withSizeKeepingCentre(14.0f, 14.0f), 14.0f, 14.0f,
                  std::string{draw::kStroke} + draw::strokeWidth(1.6f), "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v0\"/>", token("aviso"));
    badge.removeFromLeft(8.0f);
    g.setFont(font);
    g.setColour(token("texto"));
    g.drawText(text, badge, juce::Justification::centredLeft, true);
}
}  // namespace daw::ui
