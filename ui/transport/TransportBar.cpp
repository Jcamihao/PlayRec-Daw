#include "ui/transport/TransportBar.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <utility>

namespace daw::ui {
namespace {
using Role = KeyButton::Role;
using Part = KeyButton::Part;
constexpr int kHeight = 22;    // todo controle da barra
constexpr int kTop = 5;
constexpr int kEdge = 8;
constexpr int kGap = 2;        // dentro de um grupo
// Larguras de janela do design (tokens.css): abaixo delas a barra aperta.
constexpr int kWide = 1656;    // some "larga": atrasar e adiantar, escala, "CPU" e a barra
constexpr int kRoomy = 1460;   // some "folgada": tom e escala; medidas menores
constexpr int kSmall = 1280;   // some "so1280": o que também está no menu Opções

struct Item {
    juce::Component* component;
    int width;
};
using Cluster = std::vector<Item>;
using Group = std::vector<Cluster>;

int clusterWidth(const Cluster& cluster)
{
    int width = 0;
    for (const auto& item : cluster) {
        width += item.width;
    }
    return width + kGap * std::max(0, static_cast<int>(cluster.size()) - 1);
}

int groupWidth(const Group& group, int spacing)
{
    int width = -spacing;
    for (const auto& cluster : group) {
        if (!cluster.empty()) {
            width += clusterWidth(cluster) + spacing;
        }
    }
    return std::max(0, width);
}

void place(int x, const Group& group, int spacing)
{
    for (const auto& cluster : group) {
        if (cluster.empty()) {
            continue;
        }
        for (const auto& item : cluster) {
            item.component->setBounds(x, kTop, item.width, kHeight);
            item.component->setVisible(true);
            x += item.width + kGap;
        }
        x += spacing - kGap;
    }
}

juce::String utf8(const char* text)
{
    return juce::String::fromUTF8(text);
}

juce::String formatTempo(double bpm)
{
    return juce::String::formatted("%.2f", bpm).replace(".", ",");
}

juce::String quantiseText(Quantisation quantisation)
{
    switch (quantisation) {
        case Quantisation::none: return "Nenhuma";
        case Quantisation::beat: return "1 tempo";
        case Quantisation::twoBars: return "2 compassos";
        case Quantisation::fourBars: return "4 compassos";
        case Quantisation::bar: break;
    }
    return "1 compasso";
}
}  // namespace

TransportBar::TransportBar()
    : navBtn_("Navegador"), bottomBtn_("Painel de baixo"), sideBtn_("Coluna das faixas"),
      tapBtn_("Marcar o andamento no toque"), nudgeBackBtn_("Atrasar"), nudgeFwdBtn_("Adiantar"),
      metroBtn_(utf8("Metrônomo")), countBtn_("Contagem de entrada"), quantBtn_(utf8("Quantização dos disparos")),
      scaleBtn_("Usar o tom do projeto"), keyNoteBtn_("Tom"), scaleKindBtn_("Escala"), followBtn_("Seguir cursor"),
      playBtn_("Tocar"), stopBtn_("Parar"), recBtn_("Gravar"), overdubBtn_("Somar notas"),
      autoRecBtn_(utf8("Gravar automação")), backToAutoBtn_(utf8("Voltar à automação")), captureBtn_("Capturar MIDI"),
      sessionRecBtn_("Gravar na Session"), punchInBtn_(utf8("Gravar só a partir do início do loop")), loopBtn_("Loop"),
      punchOutBtn_("Parar de gravar no fim do loop"), penBtn_("Desenhar notas"), keyboardBtn_("Teclado como MIDI"),
      keyMapBtn_("Teclas"), midiMapBtn_("Mapear controles MIDI"), audioBtn_(utf8("Taxa de amostragem")),
      sessionBtn_("Session"), timelineBtn_("Timeline")
{
    const auto key = [this](KeyButton& button, int width, const char* tooltip) {
        button.setBarStyle();
        button.setFixedWidth(width);
        button.setTooltip(utf8(tooltip));
        addAndMakeVisible(button);
    };
    const auto icon = [&key](KeyButton& button, Icon which, int width, const char* tooltip, float size = 16.0f) {
        button.setParts({Part::ofIcon(which, size)});
        key(button, width, tooltip);
    };
    icon(navBtn_, Icon::nav, 28, "Navegador (Ctrl+B)");
    icon(bottomBtn_, Icon::bottomPanel, 28, "Painel de baixo");
    icon(sideBtn_, Icon::sidePanel, 28, "Coluna das faixas");
    tapBtn_.setParts({Part::ofText("Tap")});
    key(tapBtn_, 36, "Marcar o andamento no toque");
    icon(nudgeBackBtn_, Icon::nudgeBack, 22, "Atrasar um pouco enquanto segura");
    icon(nudgeFwdBtn_, Icon::nudgeForward, 22, "Adiantar um pouco enquanto segura");
    icon(metroBtn_, Icon::metronome, 26, "Metrônomo", 17.0f);
    countBtn_.setParts({Part::ofChevron()});
    key(countBtn_, 18, "Contagem de entrada");
    key(quantBtn_, 0, "Quantização dos disparos");
    icon(scaleBtn_, Icon::scale, 24, "Usar o tom do projeto");
    keyNoteBtn_.setParts({Part::ofText("C"), Part::ofChevron()});
    key(keyNoteBtn_, 0, "Tom: C");
    scaleKindBtn_.setParts({Part::ofText("Menor"), Part::ofChevron()});
    key(scaleKindBtn_, 0, "Escala: menor");
    icon(followBtn_, Icon::follow, 28, "Seguir cursor");
    icon(playBtn_, Icon::play, 30, "Tocar (Espaço)");
    icon(stopBtn_, Icon::stop, 30, "Parar", 14.0f);
    icon(recBtn_, Icon::rec, 30, "Gravar (R)");
    for (auto* button : {&playBtn_, &stopBtn_, &recBtn_}) {
        button->setFlat();
    }
    icon(overdubBtn_, Icon::plus, 24, "Somar notas ao clipe MIDI em vez de trocar");
    icon(autoRecBtn_, Icon::automation, 24, "Gravar automação");
    icon(backToAutoBtn_, Icon::backToAuto, 24, "Voltar à automação");
    icon(captureBtn_, Icon::capture, 24, "Capturar o que acabei de tocar no MIDI");
    icon(sessionRecBtn_, Icon::sessionRec, 24, "Gravar na Session");
    icon(punchInBtn_, Icon::punchIn, 24, "Gravar só a partir do início do loop");
    icon(loopBtn_, Icon::loop, 28, "Loop", 17.0f);
    icon(punchOutBtn_, Icon::punchOut, 24, "Parar de gravar no fim do loop");
    icon(penBtn_, Icon::pen, 24, "Desenhar notas", 14.0f);
    icon(keyboardBtn_, Icon::keyboard, 26, "Teclado do computador como MIDI");
    keyMapBtn_.setParts({Part::ofText("Teclas")});
    key(keyMapBtn_, 0, "Teclas");
    midiMapBtn_.setParts({Part::ofText("MIDI")});
    key(midiMapBtn_, 0, "Mapear controles MIDI");
    key(audioBtn_, 0, "Taxa de amostragem, abre Áudio e MIDI");
    icon(sessionBtn_, Icon::session, 28, "Session (Tab)");
    icon(timelineBtn_, Icon::timeline, 28, "Timeline (Tab)");

    // Sem motor ainda: não têm ação, mas a aparência é a do quadro principal do design.
    for (auto* button : {&sideBtn_, &scaleBtn_, &autoRecBtn_}) {
        button->setRole(Role::on);
    }
    for (auto* button : {&nudgeBackBtn_, &nudgeFwdBtn_, &keyNoteBtn_, &scaleKindBtn_}) {
        button->setRole(Role::normal);
    }
    for (auto* button : {&overdubBtn_, &sessionRecBtn_, &punchInBtn_, &punchOutBtn_, &penBtn_, &keyboardBtn_, &keyMapBtn_,
                         &midiMapBtn_}) {
        button->setRole(Role::dim);
    }
    // no design só estes dois aparecem apagados (não há automação nem MIDI para voltar ou capturar)
    backToAutoBtn_.setRole(Role::disabled);
    captureBtn_.setRole(Role::disabled);

    wire(navBtn_, Action::navigator);
    wire(bottomBtn_, Action::bottomPanel);
    wire(tapBtn_, Action::tap);
    wire(metroBtn_, Action::metronome);
    wire(countBtn_, Action::countIn);
    wire(quantBtn_, Action::quantise);
    wire(playBtn_, Action::play);
    wire(stopBtn_, Action::stop);
    wire(recBtn_, Action::record);
    wire(loopBtn_, Action::loop);
    wire(audioBtn_, Action::devices);
    wire(sessionBtn_, Action::session);
    wire(timelineBtn_, Action::timeline);
    wire(followBtn_, Action::follow);
    stopBtn_.addMouseListener(this, false);
    bpm_.onNudge = [this](int steps, bool fine, bool continuing) {
        if (onTempoNudge) {
            onTempoNudge(steps, fine, continuing);
        }
    };

    bpm_.onEdit = [this](const juce::String& text) {
        if (onTempo) {
            onTempo(text.replace(",", ".").getDoubleValue());
        }
    };
    position_.setDotFont(fonts::text(19.0f * 1.2f, 700), 0.0f);
    position_.setRightAligned(8.0f);
    form_.setMain("4/4", fonts::number(17.0f));
    for (juce::Component* component : std::initializer_list<juce::Component*>{
             &bpm_, &form_, &position_, &loopStart_, &loopLength_, &midiLights_, &cpu_}) {
        addAndMakeVisible(*component);
    }
    update(TransportView{}, true);
}

void TransportBar::wire(KeyButton& button, Action action)
{
    button.onClick = [this, action] {
        if (onAction) {
            onAction(action);
        }
    };
}

void TransportBar::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (e.eventComponent == &stopBtn_ && onAction) {
        onAction(Action::rewind);
    }
}

void TransportBar::update(const TransportView& view, bool timelineView)
{
    lastView_ = view;
    lastTimeline_ = timelineView;
    const bool open = view.projectOpen;
    const bool loopUsable = open && timelineView;
    const auto usable = [open](Role role) { return open ? role : Role::disabled; };
    const auto lit = [](bool on) { return on ? Role::on : Role::dim; };

    navBtn_.setRole(lit(navigatorOpen_));
    followBtn_.setRole(lit(follow_));
    bottomBtn_.setRole(mixerFull_ ? Role::disabled : lit(panelOpen_));
    tapBtn_.setRole(usable(Role::normal));
    bpm_.setMain(open && view.tempoKnown ? formatTempo(view.tempo) : "--,--", fonts::number(17.0f));
    bpm_.setDimmed(!open || !view.tempoKnown);
    form_.setDimmed(!open);
    metroBtn_.setRole(usable(lit(view.metronome)));
    countBtn_.setRole(usable(view.countIn == CountIn::off ? Role::dim : Role::on));
    quantBtn_.setParts({Part::ofText(quantiseText(view.quantisation)), Part::ofChevron()});
    quantBtn_.setRole(usable(Role::normal));

    position_.setMain(open ? formatPosition(view.beats) : "1.1.1", fonts::display(19.0f));
    position_.setDimmed(!open);

    const bool playing = view.state == TransportState::playing;
    const bool recording = view.state == TransportState::recording;
    playBtn_.setRole(usable(playing || recording ? Role::play : Role::normal));
    stopBtn_.setRole(usable(Role::normal));
    recBtn_.setRole(usable(recording ? Role::rec : Role::armed));

    const auto from = view.loop.from.value;
    const auto to = view.loop.to.value;
    loopStart_.setMain(open && view.loopKnown ? formatPosition(from) : "1.1.1", fonts::number(17.0f));
    loopStart_.setDimmed(!loopUsable);
    loopLength_.setMain(open && view.loopKnown ? formatDuration(to - from) : "4.0.0", fonts::number(17.0f));
    loopLength_.setDimmed(!loopUsable);
    loopBtn_.setRole(!loopUsable ? Role::disabled : lit(view.loop.enabled));

    if (view.sampleRate > 0.0) {
        audioBtn_.setParts({Part::ofText(juce::String{view.sampleRate / 1000.0}.replace(".", ",") + " kHz")});
        audioBtn_.setRole(Role::normal);
    } else {
        audioBtn_.setParts({Part::ofText(utf8("Sem áudio"))});
        audioBtn_.setRole(Role::alert);
    }
    cpu_.setLoad(view.cpu);
    sessionBtn_.setRole(timelineView || mixerFull_ ? Role::dim : Role::active);
    timelineBtn_.setRole(timelineView && !mixerFull_ ? Role::active : Role::dim);
    relayout();
}

void TransportBar::MidiLights::paint(juce::Graphics& g)
{
    g.setColour(token("controle"));
    g.fillRoundedRectangle(0.0f, 2.0f, static_cast<float>(getWidth()), 8.0f, 1.0f);
    g.fillRoundedRectangle(0.0f, 12.0f, static_cast<float>(getWidth()), 8.0f, 1.0f);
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
    const int w = getWidth();
    const bool wide = w >= kWide;
    const bool roomy = w >= kRoomy;
    const bool small = w < kSmall;
    const int spacing = roomy ? 14 : small ? 6 : 7;
    const int number = roomy ? 62 : 54;
    const int positionWidth = roomy ? 88 : small ? 82 : 78;
    const int touch = roomy ? 30 : 26;
    cpu_.setWide(wide);

    const auto item = [](KeyButton& button) { return Item{&button, button.preferredWidth()}; };
    Cluster tempo{item(tapBtn_), {&bpm_, 54}};
    if (wide) {
        tempo.insert(tempo.end(), {item(nudgeBackBtn_), item(nudgeFwdBtn_)});
    }
    tempo.insert(tempo.end(), {{&form_, 46}, item(metroBtn_), item(countBtn_), item(quantBtn_)});
    Cluster tone;
    if (roomy) {
        tone = {item(scaleBtn_), item(keyNoteBtn_)};
        if (wide) {
            tone.push_back(item(scaleKindBtn_));
        }
    }
    const Group left{{item(navBtn_), item(bottomBtn_), item(sideBtn_)}, tempo, tone};

    Cluster record{item(autoRecBtn_), item(backToAutoBtn_), item(captureBtn_)};
    if (!small) {
        record.insert(record.begin(), item(overdubBtn_));
        record.push_back(item(sessionRecBtn_));
    }
    const Group centre{{item(followBtn_), {&position_, positionWidth}},
                       {{&playBtn_, touch}, {&stopBtn_, touch}, {&recBtn_, touch}},
                       record,
                       {{&loopStart_, number}, item(punchInBtn_), item(loopBtn_), item(punchOutBtn_), {&loopLength_, number}}};

    Cluster tools;
    Cluster audio;
    if (!small) {
        tools = {item(penBtn_), item(keyboardBtn_), item(keyMapBtn_), {&midiLights_, 8}, item(midiMapBtn_)};
        audio.push_back(item(audioBtn_));
    }
    audio.push_back({&cpu_, cpu_.preferredWidth()});
    Group right{tools, audio, {item(sessionBtn_), item(timelineBtn_)}};

    // Como no flex do design: os lados dividem a sobra ao meio, então o centro fica no meio.
    const int centreWidth = groupWidth(centre, spacing);
    int rightWidth = groupWidth(right, spacing);
    // "Sem áudio" é mais largo que "48 kHz": se não couber, saem os mapas de teclas e MIDI (ainda sem motor).
    if (!small && groupWidth(left, spacing) + centreWidth + rightWidth + 2 * (spacing + kEdge) > w) {
        right[0] = {item(penBtn_), item(keyboardBtn_), {&midiLights_, 8}};
        rightWidth = groupWidth(right, spacing);
    }
    const int side = (w - 2 * kEdge - centreWidth - 2 * spacing) / 2;
    const int leftWidth = std::max(groupWidth(left, spacing), side);
    place(kEdge, left, spacing);
    place(kEdge + leftWidth + spacing, centre, spacing);
    place(w - kEdge - rightWidth, right, spacing);

    // Esconde só o que ficou de fora: esconder tudo antes tirava o foco do visor de BPM a cada quadro.
    for (auto* child : getChildren()) {
        bool placed = false;
        for (const auto* group : {&left, &centre, &std::as_const(right)}) {
            for (const auto& cluster : *group) {
                placed = placed || std::any_of(cluster.begin(), cluster.end(),
                                               [child](const Item& it) { return it.component == child; });
            }
        }
        if (!placed) {
            child->setVisible(false);
        }
    }
}
}  // namespace daw::ui
