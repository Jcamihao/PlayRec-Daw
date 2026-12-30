#include "ui/transport/TransportBar.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <array>

namespace daw::ui {
namespace {
using Role = KeyButton::Role;
using Part = KeyButton::Part;
constexpr int kGap = 6;
constexpr int kEdge = 6;
constexpr int kSegHeight = 32;
constexpr int kSegTop = 4;

KeyButton::Role enabledRole(bool enabled, Role role)
{
    return enabled ? role : Role::disabled;
}

juce::String countLabel(CountIn countIn)
{
    switch (countIn) {
        case CountIn::oneBar: return "1";
        case CountIn::twoBars: return "2";
        case CountIn::off: break;
    }
    return "0";
}

int groupWidth(const std::vector<Segment*>& group)
{
    int width = 0;
    for (const auto* segment : group) {
        width += segment->preferredWidth();
    }
    return width + kGap * (static_cast<int>(group.size()) - 1);
}

juce::String formatTempo(double bpm)
{
    return juce::String::formatted("%.2f", bpm).replace(".", ",");
}
}  // namespace

TransportBar::TransportBar()
    : navBtn_("Navegador"), bottomBtn_("Painel inferior"), sideBtn_("Painel lateral"),
      tapBtn_("Marcar o andamento"), metroBtn_(juce::String::fromUTF8("Metrônomo")), countBtn_("Contagem de entrada"),
      quantBtn_(juce::String::fromUTF8("Quantização")), followBtn_("Seguir cursor"), playBtn_("Tocar"), stopBtn_("Parar"),
      recBtn_("Gravar"), loopBtn_("Loop"), undoBtn_("Desfazer"), redoBtn_("Refazer"),
      penBtn_("Desenhar notas"), keyBtn_("Teclado do computador como MIDI"),
      audioBtn_(juce::String::fromUTF8("Áudio e MIDI")), exportBtn_("Exportar WAV"), sessionBtn_("Session"), timelineBtn_("Timeline")
{
    navBtn_.setParts({Part::ofIcon(Icon::nav)});
    bottomBtn_.setParts({Part::ofIcon(Icon::bottomPanel)});
    sideBtn_.setParts({Part::ofIcon(Icon::sidePanel)});
    for (auto* button : {&navBtn_, &bottomBtn_, &sideBtn_}) {
        button->setFixedWidth(28);
        addAndMakeVisible(*button);
    }
    sideBtn_.setRole(Role::disabled);
    navBtn_.setTooltip("Navegador (Ctrl+B)");
    wire(navBtn_, Action::navigator);
    wire(bottomBtn_, Action::bottomPanel);
    bottomBtn_.setTooltip("Painel inferior");
    tapBtn_.setParts({Part::ofText("Tap")});
    tapBtn_.setFixedWidth(38);
    metroBtn_.setParts({Part::ofIcon(Icon::metronome, 17.0f)});
    metroBtn_.setFixedWidth(28);
    countBtn_.setParts({Part::ofIcon(Icon::countIn), Part::ofText("Contagem", true), Part::ofText("0"), Part::ofChevron()});
    followBtn_.setParts({Part::ofIcon(Icon::follow)});
    followBtn_.setFixedWidth(28);
    followBtn_.setRole(Role::disabled);
    playBtn_.setParts({Part::ofIcon(Icon::play)});
    playBtn_.setFixedWidth(38);
    stopBtn_.setParts({Part::ofIcon(Icon::stop, 14.0f)});
    stopBtn_.setFixedWidth(30);
    recBtn_.setParts({Part::ofIcon(Icon::rec)});
    recBtn_.setFixedWidth(30);
    loopBtn_.setParts({Part::ofIcon(Icon::loop, 17.0f)});
    loopBtn_.setFixedWidth(28);
    undoBtn_.setParts({Part::ofIcon(Icon::undo)});
    undoBtn_.setFixedWidth(28);
    redoBtn_.setParts({Part::ofIcon(Icon::redo)});
    redoBtn_.setFixedWidth(28);
    penBtn_.setParts({Part::ofIcon(Icon::pen, 14.0f)});
    penBtn_.setFixedWidth(28);
    penBtn_.setRole(Role::disabled);
    keyBtn_.setParts({Part::ofIcon(Icon::keyboard)});
    keyBtn_.setFixedWidth(28);
    keyBtn_.setRole(Role::disabled);
    exportBtn_.setParts({Part::ofIcon(Icon::exportWav, 14.0f), Part::ofText("WAV", true)});
    sessionBtn_.setParts({Part::ofIcon(Icon::session), Part::ofText("Session", true)});
    timelineBtn_.setParts({Part::ofIcon(Icon::timeline), Part::ofText("Timeline", true)});

    wire(tapBtn_, Action::tap);
    wire(metroBtn_, Action::metronome);
    wire(countBtn_, Action::countIn);
    wire(quantBtn_, Action::quantise);
    wire(playBtn_, Action::play);
    wire(stopBtn_, Action::stop);
    wire(recBtn_, Action::record);
    wire(loopBtn_, Action::loop);
    wire(undoBtn_, Action::undo);
    wire(redoBtn_, Action::redo);
    wire(audioBtn_, Action::devices);
    wire(exportBtn_, Action::exportWav);
    wire(sessionBtn_, Action::session);
    wire(timelineBtn_, Action::timeline);

    bpm_.onEdit = [this](const juce::String& text) {
        if (onTempo) {
            onTempo(text.replace(",", ".").getDoubleValue());
        }
    };
    position_.setDotFont(fonts::text(19.0f * 1.2f, 500), 62.0f);
    form_.setMain("4/4", fonts::number(18.0f));
    bpm_.setMain("--,--", fonts::number(18.0f));
    loopStart_.setMain("1.1.1", fonts::number(18.0f));
    loopLength_.setMain("4.0.0", fonts::number(18.0f));
    position_.setMain("1.1.1", fonts::display(19.0f));
    position_.setSecondary("0:00.000", fonts::number(15.0f), true);

    for (auto* segment : {&navSeg_, &tapSeg_, &metroSeg_, &followSeg_, &transportSeg_, &loopSeg_, &undoSeg_,
                          &drawSeg_, &audioSeg_, &exportSeg_, &viewSeg_}) {
        addAndMakeVisible(*segment);
    }
    addAndMakeVisible(bpm_);
    addAndMakeVisible(form_);
    addAndMakeVisible(position_);
    addAndMakeVisible(loopStart_);
    addAndMakeVisible(loopLength_);
    addAndMakeVisible(cpu_);
    update(TransportView{}, true);
}

void TransportBar::wire(KeyButton& button, Action action)
{
    addAndMakeVisible(button);
    button.onClick = [this, action] {
        if (onAction) {
            onAction(action);
        }
    };
}

void TransportBar::setCompact(bool compact)
{
    if (compact == compact_) {
        return;
    }
    compact_ = compact;
    for (auto* button : {&navBtn_, &bottomBtn_, &sideBtn_, &tapBtn_, &metroBtn_, &countBtn_, &quantBtn_, &followBtn_,
                         &playBtn_, &stopBtn_, &recBtn_, &loopBtn_, &undoBtn_, &redoBtn_, &penBtn_, &keyBtn_,
                         &audioBtn_, &exportBtn_, &sessionBtn_, &timelineBtn_}) {
        button->setCompact(compact_);
    }
    cpu_.setCompact(compact_);
    update(lastView_, lastTimeline_);
}

void TransportBar::update(const TransportView& view, bool timelineView)
{
    lastView_ = view;
    lastTimeline_ = timelineView;
    const bool open = view.projectOpen;
    const bool loopUsable = open && timelineView;

    navBtn_.setRole(navigatorOpen_ ? Role::on : Role::dim);
    bottomBtn_.setRole(panelOpen_ ? Role::on : Role::dim);
    form_.setDimmed(!open);
    tapBtn_.setRole(enabledRole(open, Role::normal));
    bpm_.setMain(open && view.tempoKnown ? formatTempo(view.tempo) : "--,--", fonts::number(18.0f));
    bpm_.setDimmed(!open || !view.tempoKnown);
    metroBtn_.setRole(open ? (view.metronome ? Role::on : Role::dim) : Role::disabled);
    countBtn_.setParts({Part::ofIcon(Icon::countIn), Part::ofText("Contagem", true),
                        Part::ofText(countLabel(view.countIn)), Part::ofChevron()});
    countBtn_.setRole(enabledRole(open, Role::normal));
    quantBtn_.setParts({Part::ofIcon(Icon::quantise, 16.0f, true), Part::ofText(quantisationLabel(view.quantisation)), Part::ofChevron()});
    quantBtn_.setRole(enabledRole(open, Role::normal));

    position_.setMain(open ? formatPosition(view.beats) : "1.1.1", fonts::display(19.0f));
    position_.setDimmed(!open);
    position_.setSecondary(open ? formatClock(view.seconds) : "0:00.000", fonts::number(15.0f), !compact_);

    const bool playing = view.state == TransportState::playing;
    const bool recording = view.state == TransportState::recording;
    playBtn_.setRole(!open ? Role::disabled : playing ? Role::play : Role::normal);
    stopBtn_.setRole(enabledRole(open, Role::normal));
    recBtn_.setRole(!open ? Role::disabled : recording ? Role::rec : Role::armed);

    const auto from = view.loop.from.value;
    const auto to = view.loop.to.value;
    loopStart_.setMain(loopUsable && view.loopKnown ? formatPosition(from) : "1.1.1", fonts::number(18.0f));
    loopStart_.setDimmed(!loopUsable);
    loopLength_.setMain(loopUsable && view.loopKnown ? formatDuration(to - from) : "4.0.0", fonts::number(18.0f));
    loopLength_.setDimmed(!loopUsable);
    loopBtn_.setRole(!loopUsable ? Role::disabled : view.loop.enabled ? Role::on : Role::dim);

    undoBtn_.setRole(enabledRole(open && view.canUndo, Role::normal));
    redoBtn_.setRole(enabledRole(open && view.canRedo, Role::normal));
    exportBtn_.setRole(enabledRole(open, Role::normal));
    if (view.sampleRate > 0.0) {
        audioBtn_.setParts({Part::ofText(juce::String{view.sampleRate / 1000.0}.replace(".", ",") + " kHz")});
        audioBtn_.setRole(Role::normal);
    } else {
        audioBtn_.setParts({Part::ofText(juce::String::fromUTF8("Sem áudio"))});
        audioBtn_.setRole(Role::alert);
    }
    sessionBtn_.setRole(timelineView || mixerFull_ ? Role::dim : Role::active);
    timelineBtn_.setRole(timelineView && !mixerFull_ ? Role::active : Role::dim);
    repaint();
    relayout();
}

void TransportBar::paint(juce::Graphics& g)
{
    g.setColour(token("superficie"));
    g.fillAll();
    g.setColour(token("borda"));
    g.fillRect(0, getHeight() - 1, getWidth(), 1);
}

void TransportBar::resized()
{
    relayout();
}

void TransportBar::relayout()
{
    navSeg_.setItems({{&navBtn_, navBtn_.preferredWidth()}, {&bottomBtn_, bottomBtn_.preferredWidth()}, {&sideBtn_, sideBtn_.preferredWidth()}});
    tapSeg_.setItems({{&tapBtn_, tapBtn_.preferredWidth()}, {&bpm_, 54}, {&form_, 40}});
    metroSeg_.setItems({{&metroBtn_, metroBtn_.preferredWidth()}, {&countBtn_, countBtn_.preferredWidth()}, {&quantBtn_, quantBtn_.preferredWidth()}});
    followSeg_.setItems({{&followBtn_, followBtn_.preferredWidth()}, {&position_, std::max(84, position_.preferredWidth())}});
    transportSeg_.setItems({{&playBtn_, playBtn_.preferredWidth()}, {&stopBtn_, stopBtn_.preferredWidth()}, {&recBtn_, recBtn_.preferredWidth()}});
    loopSeg_.setItems({{&loopStart_, 58}, {&loopBtn_, loopBtn_.preferredWidth()}, {&loopLength_, 54}});
    undoSeg_.setItems({{&undoBtn_, undoBtn_.preferredWidth()}, {&redoBtn_, redoBtn_.preferredWidth()}});
    drawSeg_.setItems({{&penBtn_, penBtn_.preferredWidth()}, {&keyBtn_, keyBtn_.preferredWidth()}});
    audioSeg_.setItems({{&audioBtn_, audioBtn_.preferredWidth()}, {&cpu_, cpu_.preferredWidth(compact_)}});
    exportSeg_.setItems({{&exportBtn_, exportBtn_.preferredWidth()}});
    viewSeg_.setItems({{&sessionBtn_, sessionBtn_.preferredWidth()}, {&timelineBtn_, timelineBtn_.preferredWidth()}});

    const std::vector<Segment*> left{&navSeg_, &tapSeg_, &metroSeg_};
    const std::vector<Segment*> centre{&followSeg_, &transportSeg_, &loopSeg_};
    const std::vector<Segment*> right{&undoSeg_, &drawSeg_, &audioSeg_, &exportSeg_, &viewSeg_};
    const int leftNatural = groupWidth(left);
    const int centreWidth = groupWidth(centre);
    const int rightNatural = groupWidth(right);

    // Como flex: 1 0 0 nos dois lados, a sobra é dividida ao meio; o centro fica no meio.
    const int freeSpace = getWidth() - 2 * kEdge - centreWidth - 2 * kGap;
    const int leftWidth = std::max(leftNatural, freeSpace / 2);
    const int rightWidth = std::max(rightNatural, freeSpace - leftWidth);

    const auto place = [](int x, const std::vector<Segment*>& group) {
        for (auto* segment : group) {
            const int width = segment->preferredWidth();
            segment->setBounds(x, kSegTop, width, kSegHeight);
            x += width + kGap;
        }
    };
    place(kEdge, left);
    const int centreX = kEdge + leftWidth + kGap;
    place(centreX, centre);
    const int rightX = centreX + centreWidth + kGap + rightWidth - rightNatural;
    place(rightX, right);
}
}  // namespace daw::ui
