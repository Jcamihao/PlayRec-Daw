#include "ui/stems/StemsWindow.h"

#include "engine/Backend.h"
#include "ui/options/PreferencesStore.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TrackIconArt.h"
#include "ui/widgets/Text.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
constexpr int kWide = 620;
constexpr int kNarrow = 460;
constexpr int kTitle = 32;
constexpr int kFooter = 57;
constexpr int kSide = 20;
constexpr int kGap = 14;

juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
juce::String text(std::string_view value) { return juce::String::fromUTF8(value.data(), static_cast<int>(value.size())); }

// Detalhar: tamanho do download (MB) e licença de cada peso (AVISOS-DE-TERCEIROS.txt).
double detailMegabytes(StemModel model)
{
    switch (model) {
    case StemModel::drumSplit: return 438.0;
    case StemModel::vocalsSplit: return 204.0;
    case StemModel::guitarSplit: return 337.0;
    case StemModel::roformerHybrid:
    case StemModel::htdemucs4:
    case StemModel::htdemucs6:
    case StemModel::fission: break;
    }
    return 0.0;
}

const char* detailLicence(StemModel model)
{
    switch (model) {
    case StemModel::vocalsSplit: return "GPL-3.0";
    case StemModel::guitarSplit: return "OpenRAIL++";
    case StemModel::drumSplit:
    case StemModel::roformerHybrid:
    case StemModel::htdemucs4:
    case StemModel::htdemucs6:
    case StemModel::fission: break;
    }
    return "Só uso não comercial";
}

void line(juce::Graphics& g, const juce::String& value, float px, int weight, const char* colour,
          juce::Rectangle<int> area, juce::Justification justification = juce::Justification::centredLeft)
{
    g.setColour(token(colour));
    g.setFont(fonts::text(px, weight));
    g.drawText(value, area, justification, true);
}

// Texto com quebra; devolve a altura usada.
int wrapped(juce::Graphics& g, const juce::String& value, float px, int weight, const char* colour, int x, int y, int width)
{
    return static_cast<int>(std::ceil(drawWrapped(g, value, fonts::text(px, weight), token(colour),
                                                  {static_cast<float>(x), static_cast<float>(y), static_cast<float>(width), 400.0f},
                                                  1.4f)));
}

void box(juce::Graphics& g, juce::Rectangle<int> area, const char* fill, const char* border)
{
    g.setColour(token(fill));
    g.fillRoundedRectangle(area.toFloat(), 2.0f);
    g.setColour(token(border));
    g.drawRoundedRectangle(area.toFloat().reduced(0.5f), 2.0f, 1.0f);
}

void check(juce::Graphics& g, juce::Rectangle<int> area, bool on, bool mixed = false)
{
    const auto square = area.toFloat();
    g.setColour(token(on || mixed ? "ligado" : "campo"));
    g.fillRoundedRectangle(square, 1.0f);
    g.setColour(token("texto-apoio"));
    g.drawRoundedRectangle(square.reduced(0.5f), 1.0f, 1.0f);
    if (on) {
        draw::drawSvg(g, square.reduced(2.0f), 12.0f, 12.0f, draw::kStroke + draw::strokeWidth(2.0f),
                      "<path d=\"M2 6.5 4.8 9.2 10 3.2\"/>", token("ligado-texto"));
    } else if (mixed) {
        g.setColour(token("ligado-texto"));
        g.fillRect(square.withSizeKeepingCentre(8.0f, 2.0f));
    }
}

// Quadradinho da cor com o ícone do instrumento.
void badge(juce::Graphics& g, juce::Rectangle<int> area, int palette, std::string_view icon)
{
    const auto name = "paleta-" + juce::String{palette};
    g.setColour(token(name));
    g.fillRoundedRectangle(area.toFloat(), 1.0f);
    draw::drawSvg(g, area.toFloat().withSizeKeepingCentre(15.0f, 15.0f), 24.0f, 24.0f,
                  draw::kStroke + draw::strokeWidth(2.0f), std::string{trackIconBody(icon)}, token(name + "-texto"));
}

// Seção "Nome ———".
void heading(juce::Graphics& g, const juce::String& value, int y, int width)
{
    line(g, value, 13.0f, 700, "texto", {kSide, y, width, 24});
    const int used = static_cast<int>(fonts::text(13.0f, 700).getStringWidthFloat(value)) + 10;
    g.setColour(token("borda"));
    g.fillRect(kSide + used, y + 12, std::max(0, width - used), 1);
}

std::string paletteHex(int palette)
{
    return draw::hexOf(token("paleta-" + juce::String{palette}));
}

// Nome do clipe vira nome de faixa e arquivo: sem extensão nem caracteres de caminho.
std::string safeName(const std::string& name)
{
    const auto clean = juce::File::createLegalFileName(text(name).upToLastOccurrenceOf(".wav", false, true)).trim();
    return clean.isEmpty() ? std::string{"audio"} : clean.toStdString();
}
}  // namespace

class StemsWindow::Body : public juce::Component {
public:
    explicit Body(StemsWindow& owner) : owner_(owner) {}
    void paint(juce::Graphics& g) override
    {
        owner_.hits_.clear();
        owner_.content(g);
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        for (const auto& hit : owner_.hits_) {
            if (hit.area.contains(e.getPosition())) {
                const auto act = hit.act;  // o clique pode refazer a lista
                act();
                return;
            }
        }
    }

private:
    StemsWindow& owner_;
};

StemsWindow::StemsWindow(Backend* backend, Target target)
    : backend_(backend), target_(std::move(target)), body_(std::make_unique<Body>(*this)),
      close_(Icon::close, "Fechar"), left_("esquerda"), middle_("meio"), main_("principal")
{
    mode_ = preferences().stemsMode == 4 ? 4 : 6;
    hasGpu_ = juce::File{"C:\\Windows\\System32\\nvcuda.dll"}.existsAsFile();
    gpu_ = hasGpu_ && !preferences().stemsCpu;
    setSize(target_.kind == Kind::stems ? kWide : kNarrow, 400);
    setWantsKeyboardFocus(false);
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(8);
    addAndMakeVisible(viewport_);
    close_.onClick = [this] {
        if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(close_);
    left_.onClick = [this] {
        if (const auto act = leftAct_) act();
    };
    middle_.onClick = [this] {
        if (const auto act = middleAct_) act();
    };
    main_.onClick = [this] {
        if (const auto act = mainAct_) act();
    };
    addChildComponent(left_);
    addChildComponent(middle_);
    addChildComponent(main_);
    refresh();
    startTimerHz(30);
}

StemsWindow::~StemsWindow()
{
    stopTimer();
}

void StemsWindow::timerCallback()
{
    if (++ticks_ % 6 == 0) {
        refresh();
    } else if (view() == View::running && !status_.paused && ThemeStore::instance().animationsEnabled()) {
        body_->repaint(barArea());  // o brilho repinta só a barra
    }
}

StemsWindow::View StemsWindow::view() const
{
    // O motor tem uma separação por vez: o Detalhar só mostra o estado do próprio clipe.
    if (target_.kind != Kind::stems && status_.clip != target_.clip) {
        return View::setup;
    }
    switch (status_.state) {
    case StemState::running: return View::running;
    case StemState::done: return View::done;
    case StemState::failed: return View::failed;
    case StemState::idle:
    case StemState::cancelled: break;
    }
    return View::setup;
}

StemModel StemsWindow::model() const
{
    switch (target_.kind) {
    case Kind::drums: return StemModel::drumSplit;
    case Kind::voice: return StemModel::vocalsSplit;
    case Kind::guitar: return StemModel::guitarSplit;
    case Kind::stems: break;
    }
    return mode_ == 4 ? stemFourModel(gpu_, installed(StemModel::fission)) : StemModel::htdemucs6;
}

std::vector<std::string> StemsWindow::ids() const
{
    return stemsOf(view() == View::setup ? model() : status_.options.model);
}

std::vector<std::string> StemsWindow::marked() const
{
    if (view() != View::setup) {
        return status_.options.keep;
    }
    std::vector<std::string> out;
    for (const auto& id : ids()) {
        if (off_.count(id) == 0) out.push_back(id);
    }
    return out;
}

bool StemsWindow::installed(StemModel model) const
{
    if (backend_ == nullptr) {
        return !forcedMissing_ && !(forcedNoFission_ && model == StemModel::fission);
    }
    return backend_->stems().installed(model);
}

juce::String StemsWindow::blocked() const
{
    if (recording_) {
        return utf8("Você está gravando. Pare a gravação para separar.");
    }
    return error_;
}

juce::String StemsWindow::title() const
{
    if (target_.kind == Kind::drums) return "Detalhar Bateria";
    if (target_.kind == Kind::voice) return "Detalhar Voz";
    if (target_.kind == Kind::guitar) return "Detalhar Guitarra";
    return "Separar Stems";
}

juce::String StemsWindow::footerText() const
{
    if (view() == View::running) {
        return utf8("Pode fechar esta janela. A separação continua.");
    }
    if (view() != View::setup || !installed(model())) {
        return {};
    }
    return text(stemSummary(static_cast<int>(marked().size()), skip_, stemEstimate(model(), gpu_, target_.source.seconds)));
}

void StemsWindow::start(bool gpu)
{
    if (backend_ == nullptr) {
        return;
    }
    StemOptions options;
    options.model = model();
    options.keep = marked();
    options.gpu = gpu;
    options.skipSilent = skip_;
    options.name = safeName(target_.source.name);
    options.groupColour = target_.colourHex;
    for (const auto& id : options.keep) {
        options.colours[id] = paletteHex(stemLook(id).palette);
    }
    const auto started = backend_->stems().start(target_.clip, options);
    error_ = started.ok() ? juce::String{} : text(started.error().message);
    if (started.ok() && target_.kind == Kind::stems) {  // o modo de 4 ou 6 é só da janela Separar
        PreferencesStore::instance().update([this](Preferences& p) { p.stemsMode = mode_; });
    }
    viewport_.setViewPosition(0, 0);
    refresh();
}

void StemsWindow::finishAndClose()
{
    if (backend_ != nullptr) {
        backend_->stems().dismiss();
    }
    status_ = StemStatus{};
    if (onClose) {
        onClose();
    }
}

void StemsWindow::refresh()
{
    if (backend_ != nullptr && !forced_) {
        status_ = backend_->stems().status();
        const auto state = backend_->transport().state();
        recording_ = state.ok() && state.value() == TransportState::recording;
    }

    const auto close = [this] {
        if (onClose) onClose();
    };
    leftAct_ = middleAct_ = mainAct_ = nullptr;
    juce::String left, middle, primary;
    bool dashed = false;  // botão principal desligado
    switch (view()) {
    case View::setup:
        left = "Cancelar";
        leftAct_ = close;
        if (!installed(model())) {
            const auto installer = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                                       .getSiblingFile("instalador/PlayRecStems.exe");
            if (installer.existsAsFile()) {
                primary = "Abrir o instalador";
                mainAct_ = [installer] { installer.startAsProcess(); };
            } else {
                primary = "Separar";
                dashed = true;
            }
        } else {
            primary = "Separar";
            dashed = blocked().isNotEmpty() && error_.isEmpty();
            dashed = dashed || marked().empty();
            if (!dashed) {
                mainAct_ = [this] { start(gpu_); };
            }
        }
        break;
    case View::running:
        left = "Cancelar";
        leftAct_ = [this] {
            if (backend_ != nullptr) {
                backend_->stems().cancel();
            }
        };
        break;
    case View::done:
        left = "Desfazer";
        leftAct_ = [this] {
            if (backend_ != nullptr) {
                backend_->history().undo();
            }
            finishAndClose();
        };
        primary = "Concluir";
        mainAct_ = [this] { finishAndClose(); };
        break;
    case View::failed:
        left = "Fechar";
        leftAct_ = [this] { finishAndClose(); };
        if (status_.failure == StemFailure::memory) {
            primary = utf8("Separar no processador");
            mainAct_ = [this] {
                gpu_ = false;
                mode_ = status_.options.model == StemModel::htdemucs6 ? 6 : 4;
                status_ = StemStatus{};
                start(false);
            };
        } else if (status_.failure == StemFailure::audio) {
            primary = "Localizar arquivo";  // o motor ainda não religa o áudio de um clipe
            dashed = true;
        } else {
            if (status_.failure == StemFailure::disk) {
                middle = "Trocar pasta";
                middleAct_ = [this] {
                    const auto folders = onFolders;
                    finishAndClose();
                    if (folders) folders();
                };
            }
            primary = "Tentar de novo";
            mainAct_ = [this] {
                mode_ = status_.options.model == StemModel::htdemucs6 ? 6 : 4;
                const bool gpu = status_.options.gpu;
                gpu_ = gpu;  // o modelo de 4 depende de onde roda
                status_ = StemStatus{};
                start(gpu);
            };
        }
        break;
    }

    const auto set = [](KeyButton& button, const juce::String& label, KeyButton::Role role) {
        button.setVisible(label.isNotEmpty());
        button.setTextPx(13.0f);
        button.setPadding(14);
        button.setParts({KeyButton::Part::ofText(label)});
        button.setRole(role);
    };
    set(left_, left, KeyButton::Role::normal);
    set(middle_, middle, KeyButton::Role::normal);
    set(main_, primary, dashed ? KeyButton::Role::disabled : KeyButton::Role::play);
    main_.setTooltip(dashed ? blocked() : juce::String{});

    // altura do meio: desenha numa imagem de rascunho
    juce::Image scratch(juce::Image::ARGB, 1, 1, true);
    juce::Graphics g(scratch);
    const auto kept = std::move(hits_);
    contentHeight_ = content(g);
    const int waveH = target_.kind == Kind::stems ? 56 : 40;
    const int header = kTitle + 14 + 18 + 9 + waveH + 14 + 1;
    const int height = std::min(maxHeight_, header + contentHeight_ + kFooter);
    if (height != getHeight()) {
        setSize(getWidth(), height);
        if (auto* parent = getParentComponent()) {
            setCentrePosition(parent->getLocalBounds().getCentre());
        }
    }
    resized();
    repaint();
    body_->repaint();
}

void StemsWindow::fit(int maxHeight)
{
    maxHeight_ = maxHeight;
    refresh();
}

void StemsWindow::resized()
{
    const int waveH = target_.kind == Kind::stems ? 56 : 40;
    const int header = kTitle + 14 + 18 + 9 + waveH + 14 + 1;
    close_.setBounds(getWidth() - 33, 3, 30, 26);
    viewport_.setBounds(1, header, getWidth() - 2, std::max(0, getHeight() - header - kFooter));
    body_->setSize(viewport_.getWidth(), std::max(contentHeight_, viewport_.getHeight()));

    const int y = getHeight() - 44;
    int right = getWidth() - kSide;
    for (auto* button : {&main_, &middle_, &left_}) {
        if (button->isVisible()) {
            const int width = button->preferredWidth();
            button->setBounds(right - width, y, width, 32);
            right -= width + 8;
        }
    }
}

void StemsWindow::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds();
    g.setColour(token("superficie"));
    g.fillRoundedRectangle(area.toFloat(), 4.0f);
    g.setColour(token("controle"));
    g.fillRect(1, 1, getWidth() - 2, kTitle - 1);
    g.setColour(token("texto"));
    g.setFont(fonts::title(15.0f));
    g.drawText(title(), 12, 0, getWidth() - 60, kTitle, juce::Justification::centredLeft, true);

    // cabeçalho: nome, dados e onda do áudio
    const int waveH = target_.kind == Kind::stems ? 56 : 40;
    const int headerH = 14 + 18 + 9 + waveH + 14;
    g.setColour(token("fundo"));
    g.fillRect(1, kTitle, getWidth() - 2, headerH);
    g.setColour(token("borda"));
    g.fillRect(1, kTitle + headerH, getWidth() - 2, 1);
    const auto& source = target_.source;
    juce::String info = text(stemClock(source.seconds));
    if (target_.kind != Kind::stems) {
        info = target_.group + ", " + info;
    } else {
        if (source.channels > 0) info << utf8(source.channels == 1 ? ", mono" : ", estéreo");
        if (const int rate = source.sampleRate; rate > 0) {
            info << ", " << (rate % 1000 == 0 ? juce::String{rate / 1000} : juce::String{rate / 1000.0, 1}.replace(".", ","))
                 << " kHz";
        }
    }
    const int infoW = static_cast<int>(fonts::text(12.0f).getStringWidthFloat(info)) + 2;
    line(g, text(source.name), 15.0f, 700, "texto", {kSide, kTitle + 14, getWidth() - 2 * kSide - infoW - 16, 18});
    line(g, info, 12.0f, 400, "texto-apoio", {getWidth() - kSide - infoW, kTitle + 14, infoW, 18}, juce::Justification::centredRight);
    const juce::Rectangle<int> wave{kSide, kTitle + 14 + 18 + 9, getWidth() - 2 * kSide, waveH};
    g.setColour(token("campo"));
    g.fillRoundedRectangle(wave.toFloat(), 2.0f);
    g.setColour(target_.wave);
    const auto peaks = backend_ != nullptr && target_.clip != 0
                           ? backend_->waveforms().peaks(target_.clip, 0.0, 1.0, wave.getWidth())
                           : std::nullopt;
    for (int x = 0; x < wave.getWidth(); ++x) {
        float low = -0.02f, high = 0.02f;
        if (peaks && x < static_cast<int>(peaks->size())) {
            low = std::min(low, (*peaks)[static_cast<std::size_t>(x)].min);
            high = std::max(high, (*peaks)[static_cast<std::size_t>(x)].max);
        } else if (backend_ == nullptr) {  // snapshot: onda de desenho
            high = 0.15f + 0.6f * std::abs(std::sin(x * 0.083f) * std::sin(x * 0.011f));
            low = -high;
        }
        const float mid = static_cast<float>(wave.getCentreY());
        const float half = wave.getHeight() / 2.0f;
        g.fillRect(static_cast<float>(wave.getX() + x), mid - high * half, 1.0f, std::max(1.0f, (high - low) * half));
    }

    // rodapé
    const int footerY = getHeight() - kFooter;
    g.setColour(token("superficie-2"));
    g.fillRect(1, footerY, getWidth() - 2, kFooter - 1);
    g.setColour(token("borda"));
    g.fillRect(1, footerY, getWidth() - 2, 1);
    int used = kSide;
    for (const auto* button : {&main_, &middle_, &left_}) {
        if (button->isVisible()) used += button->getWidth() + 8;
    }
    const juce::Rectangle<int> note{kSide, footerY + 10, getWidth() - kSide - used - 8, 36};
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f));
    g.drawFittedText(footerText(), note, juce::Justification::centredLeft, 2, 1.0f);
    g.setColour(token("texto-apoio"));
    g.drawRoundedRectangle(area.toFloat().reduced(0.5f), 4.0f, 1.0f);
}

int StemsWindow::content(juce::Graphics& g)
{
    switch (view()) {
    case View::setup: return setupContent(g);
    case View::running: return runningContent(g);
    case View::done:
    case View::failed: break;
    }
    return endContent(g);
}

int StemsWindow::setupContent(juce::Graphics& g)
{
    const int width = body_->getWidth() > 0 ? body_->getWidth() - 2 * kSide : getWidth() - 2 - 2 * kSide;
    const bool stems = target_.kind == Kind::stems;
    const bool present = installed(model());
    const auto again = [this] {
        error_.clear();
        refresh();
    };
    int y = 16;

    const auto why = blocked();
    if (why.isNotEmpty() && present) {
        const auto font = fonts::text(13.0f, 500);
        const int lines = static_cast<int>(std::ceil(font.getStringWidthFloat(why) / static_cast<float>(width - 46)));
        const int h = 20 + std::max(1, lines) * 19;
        g.setColour(token("aviso-fundo"));
        g.fillRoundedRectangle(juce::Rectangle<int>{kSide, y, width, h}.toFloat(), 2.0f);
        draw::drawSvg(g, {kSide + 12.0f, y + h / 2.0f - 7.0f, 14.0f, 14.0f}, 14.0f, 14.0f,
                      draw::kStroke + draw::strokeWidth(1.6f), "<path d=\"M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v0\"/>", token("aviso"));
        wrapped(g, why, 13.0f, 500, "texto", kSide + 36, y + 10, width - 46);
        y += h + kGap;
    }

    if (stems) {
        heading(g, "Modo", y, width);
        y += 30;
        const int cardW = (width - 16) / 3;
        const int cardH = 104;
        const struct {
            int mode;
            const char* name;
            const char* detail;
        } modes[] = {{12, "12 instrumentos", kTwelveOff},
                     {6, "6 instrumentos", "Bateria, baixo, voz, piano, guitarra e o resto."},
                     {4, "4 instrumentos", "Bateria, baixo, voz e o resto. O mais rápido."}};
        for (int i = 0; i < 3; ++i) {
            const auto& m = modes[i];
            const juce::Rectangle<int> card{kSide + i * (cardW + 8), y, cardW, cardH};
            const bool on = m.mode == mode_;
            const bool off = m.mode == 12;
            box(g, card, on ? "campo" : "superficie-2", on ? "texto" : "borda");
            const juce::Rectangle<float> radio{card.getX() + 11.0f, card.getY() + 10.0f, 14.0f, 14.0f};
            g.setColour(token(off ? "texto-desabilitado" : "texto-apoio"));
            g.drawEllipse(radio.reduced(0.5f), 1.0f);
            if (on) {
                g.setColour(token("lampada"));
                g.fillEllipse(radio.reduced(3.0f));
            }
            line(g, utf8(m.name), 13.0f, 700, off ? "texto-apoio" : "texto", {card.getX() + 33, card.getY() + 9, cardW - 40, 16});
            wrapped(g, utf8(m.detail), off ? 11.0f : 12.0f, 400, "texto-apoio", card.getX() + 11, card.getY() + 30, cardW - 22);
            juce::String status = "Desligado";
            if (!off) {
                const auto which = m.mode == 4 ? stemFourModel(gpu_, installed(StemModel::fission)) : StemModel::htdemucs6;
                status = installed(which)
                             ? text(stemTimeText(stemEstimate(which, gpu_, target_.source.seconds))).replace("cerca", "Cerca")
                             : utf8("Falta instalar");
                hits_.push_back({card, [this, mode = m.mode, again] {
                                     mode_ = mode;
                                     off_.clear();
                                     again();
                                 }});
            }
            line(g, status, 12.0f, 600, "texto-apoio", {card.getX() + 11, card.getBottom() - 22, cardW - 22, 16});
        }
        y += cardH + kGap;
    }

    // Instalação de antes do Stem Fission (ou pela metade): separa com o htdemucs e diz como atualizar.
    if (stems && present && mode_ == 4 && gpu_ && hasGpu_ && !installed(StemModel::fission)) {
        const auto installer = juce::File::getSpecialLocation(juce::File::currentExecutableFile)
                                   .getSiblingFile("instalador/PlayRecStems.exe");
        const bool canOpen = installer.existsAsFile();
        const auto text4 = utf8("Stem Fission não instalado: os 4 instrumentos saem pelo htdemucs, com qualidade menor. "
                                "Para atualizar, use \"Instalar ou reparar separação de stems\".");
        g.setFont(fonts::text(13.0f, 500));
        juce::Graphics::ScopedSaveState state(g);
        const int used = wrapped(g, text4, 13.0f, 500, "texto", kSide + 12, y + 10, width - 24);
        const int h = used + 20 + (canOpen ? 24 : 0);
        g.setColour(token("borda"));
        g.drawRoundedRectangle(juce::Rectangle<int>{kSide, y, width, h}.toFloat().reduced(0.5f), 2.0f, 1.0f);
        if (canOpen) {
            const juce::Rectangle<int> link{kSide + 12, y + used + 14, 150, 20};
            line(g, "Abrir o instalador", 13.0f, 700, "texto", link);
            hits_.push_back({link, [installer] { installer.startAsProcess(); }});
        }
        y += h + kGap;
    }

    if (!present) {
        const juce::Rectangle<int> panel{kSide, y, width, 150};
        box(g, panel, "superficie-2", "borda");
        line(g, "Falta instalar o modelo", 15.0f, 700, "texto", {panel.getX() + 16, y + 14, width - 32, 20});
        wrapped(g, utf8("Instala uma vez só, pelo instalador dos stems. Depois funciona sem internet, e o áudio nunca sai do computador."),
                13.0f, 400, "texto-apoio", panel.getX() + 16, y + 38, width - 32);
        const double megabytes = stems ? (mode_ == 4 ? 84.0 : 55.0) : detailMegabytes(model());
        const juce::String facts[][2] = {{"Download", text(stemSizeText(megabytes))},
                                         {utf8("Licença"), utf8(stems ? "Só uso não comercial" : detailLicence(model()))},
                                         {"Pasta", utf8("stems\\modelos, ao lado do app")}};
        int row = y + 82;
        for (const auto& fact : facts) {
            line(g, fact[0], 13.0f, 400, "texto-apoio", {panel.getX() + 16, row, 78, 18});
            line(g, fact[1], 13.0f, 500, "texto", {panel.getX() + 106, row, width - 122, 18});
            row += 20;
        }
        return y + 150 + 18;
    }

    const auto list = ids();
    const int cols = stems ? 3 : 2;
    const int chosen = static_cast<int>(marked().size());
    const int total = static_cast<int>(list.size());
    const char* heading_text = stems                         ? "Instrumentos que viram faixa"
                               : target_.kind == Kind::drums ? "Peças da bateria"
                               : target_.kind == Kind::voice ? "Partes da voz"
                                                             : "Partes da guitarra";
    heading(g, utf8(heading_text), y, width - 118);
    const juce::Rectangle<int> all{kSide + width - 104, y, 104, 24};
    check(g, {all.getX() + 4, y + 4, 16, 16}, chosen == total, chosen > 0 && chosen < total);
    line(g, "Marcar todos", 12.0f, 600, "texto", {all.getX() + 27, y, 77, 24});
    hits_.push_back({all, [this, list, again] {
                         if (off_.empty()) off_.insert(list.begin(), list.end());
                         else off_.clear();
                         again();
                     }});
    y += 28;
    const int cellW = (width - 8 * (cols - 1)) / cols;
    for (int i = 0; i < total; ++i) {
        const auto& id = list[static_cast<std::size_t>(i)];
        const juce::Rectangle<int> cell{kSide + (i % cols) * (cellW + 8), y + (i / cols) * 30, cellW, 28};
        const auto look = stemLook(id);
        const std::string_view name = look.name;
        const std::string_view icon = look.icon;
        const int palette = look.palette;
        check(g, {cell.getX() + 4, cell.getY() + 6, 16, 16}, off_.count(id) == 0);
        badge(g, {cell.getX() + 28, cell.getY() + 4, 24, 20}, palette, icon);
        line(g, text(name), 13.0f, 500, "texto", cell.withTrimmedLeft(60));
        hits_.push_back({cell, [this, id, again] {
                             if (off_.erase(id) == 0) off_.insert(id);
                             again();
                         }});
    }
    y += ((total + cols - 1) / cols) * 30 - 2 + kGap;

    heading(g, utf8("Opções"), y, width);
    y += 26;
    const auto segmented = [&](const juce::String& label, const juce::String& note, const char* first, const char* second,
                               int selected, std::function<void(int)> pick) {
        const auto font = fonts::text(12.0f, 600);
        const int a = std::max(52, static_cast<int>(font.getStringWidthFloat(utf8(first))) + 20);
        const int b = std::max(52, static_cast<int>(font.getStringWidthFloat(utf8(second))) + 20);
        const int all2 = a + b + 6;
        const juce::Rectangle<int> group{kSide + width - all2, y + 3, all2, 28};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(group.toFloat(), 2.0f);
        const juce::Rectangle<int> areas[] = {{group.getX() + 2, group.getY() + 2, a, 24}, {group.getX() + 4 + a, group.getY() + 2, b, 24}};
        const char* labels[] = {first, second};
        for (int i = 0; i < 2; ++i) {
            const bool on = i == selected;
            const bool neutral = std::string_view{labels[i]} == "Desligado";
            if (on) {
                g.setColour(token(neutral ? "controle-ativo" : "ligado"));
                g.fillRoundedRectangle(areas[i].toFloat(), 1.0f);
                if (!neutral) {
                    g.setColour(token("lampada"));
                    g.fillRect(areas[i].withTrimmedTop(21));
                }
            }
            line(g, utf8(labels[i]), 12.0f, 600, on ? (neutral ? "texto" : "ligado-texto") : "texto-apoio", areas[i],
                 juce::Justification::centred);
            hits_.push_back({areas[i], [pick, i] { pick(i); }});
        }
        const int textW = width - all2 - 20;
        line(g, label, 13.0f, 500, "texto", {kSide, y + 1, textW, 16});
        const int used = wrapped(g, note, 12.0f, 400, "texto-apoio", kSide, y + 20, textW);
        y += std::max(34, 22 + used + 4);
    };
    segmented(utf8("Pular faixa em silêncio"), utf8("Não cria faixa para o que não toca neste áudio."), "Desligado", "Ligado",
              skip_ ? 1 : 0, [this, again](int i) {
                  skip_ = i == 1;
                  again();
              });
    const auto time = text(stemTimeText(stemEstimate(model(), gpu_, target_.source.seconds)));
    const auto slow = stems && mode_ == 4 && !gpu_ && installed(StemModel::fission)
                          ? utf8(" No processador usa o htdemucs: o Stem Fission seria lento demais.")
                          : juce::String{};
    const auto where = gpu_ ? utf8("Placa de vídeo NVIDIA. ") + time.replace("cerca", "Cerca") + "."
                            : (hasGpu_ ? time.replace("cerca", "Cerca") : utf8("Sem placa de vídeo NVIDIA. ") + time.replace("cerca", "Cerca"))
                                  + utf8(", e o app fica mais pesado.");
    segmented("Onde rodar", where + slow, "Placa de vídeo", "Processador", gpu_ ? 0 : 1, [this, again](int i) {
        gpu_ = i == 0;
        again();
    });
    return y + 18;
}

int StemsWindow::runningContent(juce::Graphics& g)
{
    const int width = getWidth() - 2 - 2 * kSide;
    const int percent = juce::jlimit(0, 100, static_cast<int>(status_.progress * 100.0));
    const auto list = marked();
    const int stage = status_.stage == StemStage::preparing ? 1 : status_.stage == StemStage::separating ? 2 : 3;
    const char* names[] = {"Preparando o áudio", "Separando os instrumentos", "Criando as faixas"};
    int y = 16;
    const int pctW = 120;
    line(g, "Etapa " + juce::String{stage} + " de 3", 12.0f, 400, "texto-apoio", {kSide, y, width - pctW, 16});
    g.setColour(token("texto"));
    g.setFont(fonts::title(18.0f));
    g.drawText(status_.paused ? utf8("Em pausa enquanto você grava") : utf8(names[stage - 1]), kSide, y + 20, width - pctW, 22,
               juce::Justification::centredLeft, true);
    g.setColour(token("visor-texto"));
    g.setFont(fonts::display(34.0f));
    g.drawText(juce::String{percent} + "%", kSide + width - pctW, y, pctW, 42, juce::Justification::bottomRight, false);
    y += 52;

    bar_ = {kSide, y, width, 14};
    box(g, bar_, "campo", "borda");
    const auto inner = bar_.reduced(1);
    const auto full = inner.withWidth(inner.getWidth() * percent / 100);
    g.setColour(token("visor-texto"));
    g.fillRect(full);
    if (!status_.paused && !full.isEmpty() && ThemeStore::instance().animationsEnabled()) {
        // faixa clara de 110 px cruzando a parte cheia a cada 1,5 s
        const float at = static_cast<float>(juce::Time::getMillisecondCounter() % 1500) / 1500.0f;
        const float x = full.getX() - 110.0f + at * (full.getWidth() + 110.0f);
        juce::Graphics::ScopedSaveState state(g);
        g.reduceClipRegion(full);
        juce::ColourGradient shine(token("cor-texto-claro").withAlpha(0.0f), x, 0.0f, token("cor-texto-claro").withAlpha(0.0f),
                                   x + 110.0f, 0.0f, false);
        shine.addColour(0.5, token("cor-texto-claro").withAlpha(0.7f));
        g.setGradientFill(shine);
        g.fillRect(juce::Rectangle<float>{x, static_cast<float>(full.getY()), 110.0f, static_cast<float>(full.getHeight())});
    }
    y += 24;

    juce::String now = stage == 1 ? utf8("Lendo o arquivo") : utf8("O modelo separa todos juntos");
    if (status_.paused) {
        now = utf8("Continua quando a gravação parar.");
    } else if (!status_.saved.empty()) {
        now = "Salvando " + text(stemFileName(status_.options.name, status_.saved.back())) + ".wav";
    }
    juce::String left;
    if (!status_.paused && status_.remaining && stage == 2) {
        left = "Faltam " + text(stemTimeText(*status_.remaining));
    }
    line(g, now, 13.0f, 500, "texto", {kSide, y, width - 160, 20});
    line(g, left, 13.0f, 400, "texto-apoio", {kSide + width - 160, y, 160, 20}, juce::Justification::centredRight);
    y += 20 + kGap;

    const int rows = (static_cast<int>(list.size()) + 2) / 3;
    const juce::Rectangle<int> panel{kSide, y, width, 16 + rows * 28 - 2};
    box(g, panel, "superficie-2", "borda");
    const int cellW = (width - 20 - 16) / 3;
    for (int i = 0; i < static_cast<int>(list.size()); ++i) {
        const auto& id = list[static_cast<std::size_t>(i)];
        const bool ready = std::find(status_.saved.begin(), status_.saved.end(), id) != status_.saved.end();
        const int x = kSide + 10 + (i % 3) * (cellW + 8);
        const int row = y + 8 + (i / 3) * 28;
        const juce::Rectangle<float> mark{static_cast<float>(x), row + 4.0f, 18.0f, 18.0f};
        if (ready) {
            draw::drawSvg(g, mark, 18.0f, 18.0f, draw::kStroke + draw::strokeWidth(2.0f),
                          "<path d=\"M4.5 9.5 7.8 12.8 14 5.5\"/>", token("ok"));
        } else {
            g.setColour(token("texto-apoio"));
            juce::Path circle, dashes;
            circle.addEllipse(mark.reduced(3.0f));
            const float pattern[] = {1.0f, 3.5f};
            juce::PathStrokeType(2.0f).createDashedStroke(dashes, circle, pattern, 2);
            g.fillPath(dashes);
        }
        line(g, text(stemLook(id).name), 13.0f, 500, ready ? "texto" : "texto-apoio", {x + 26, row, cellW - 26, 26});
    }
    return panel.getBottom() + 18;
}

int StemsWindow::endContent(juce::Graphics& g)
{
    const int width = getWidth() - 2 - 2 * kSide;
    const bool failed = view() == View::failed;
    const int textX = kSide + 38;
    const int textW = width - 38;
    int y = 16;
    draw::drawSvg(g, {static_cast<float>(kSide), y + 1.0f, 24.0f, 24.0f}, 20.0f, 20.0f, draw::kStroke + draw::strokeWidth(2.0f),
                  failed ? "<path d=\"M10 3 18 16.5H2zM10 8v4M10 14.3v0\"/>" : "<path d=\"M3.5 10.5 8 15 16.5 5.5\"/>",
                  token(failed ? "aviso" : "ok"));
    juce::String heading_, body, way;
    const auto names = [](const std::vector<std::string>& list) {
        juce::String out;
        for (std::size_t i = 0; i < list.size(); ++i) {
            out << (i == 0 ? "" : i + 1 == list.size() ? " e " : ", ") << text(stemLook(list[i]).name);
        }
        return out;
    };
    if (!failed) {
        const int count = static_cast<int>(status_.created.size());
        heading_ = juce::String{count} + (count == 1 ? " faixa criada" : " faixas criadas");
        body = target_.kind == Kind::stems
                   ? "No grupo " + text(stemGroupName(status_.options.name)) + utf8(". O áudio original ficou mudo.")
                   : "Logo abaixo de " + text(target_.source.name) + utf8(". O áudio original ficou mudo.");
    } else {
        const auto none = utf8("Nenhuma faixa foi criada, e o projeto está como antes.");
        switch (status_.failure) {
        case StemFailure::memory:
            heading_ = utf8("A placa de vídeo ficou sem memória");
            body = none;
            way = utf8("Feche outros programas que usam a placa, ou separe no processador. Leva ")
                  + text(stemTimeText(stemEstimate(status_.options.model, false, target_.source.seconds))) + ".";
            break;
        case StemFailure::disk:
            heading_ = utf8("Falta espaço no disco");
            body = text(status_.message) + " " + utf8("Nenhuma faixa foi criada.");
            way = utf8("Libere espaço ou troque a pasta das gravações.");
            break;
        case StemFailure::audio:
            heading_ = utf8("Não deu para ler o áudio");
            body = "O arquivo " + juce::File{text(target_.source.file)}.getFileName() + utf8(" está com defeito ou saiu da pasta.");
            way = utf8("Se ele não abrir em outro programa, importe o áudio de novo.");
            break;
        case StemFailure::none:
        case StemFailure::other:
            heading_ = utf8("A separação parou");
            body = text(status_.message);
            way = none;
            break;
        }
    }
    g.setColour(token("texto"));
    g.setFont(fonts::title(18.0f));
    g.drawText(heading_, textX, y, textW, 24, juce::Justification::centredLeft, true);
    y += 30;
    y += wrapped(g, body, 13.0f, 400, "texto-apoio", textX, y, textW) + kGap;

    if (failed) {
        const auto font = fonts::text(13.0f);
        const int lines = static_cast<int>(std::ceil(font.getStringWidthFloat(way) / static_cast<float>(width - 40))) ;
        const int h = 22 + 22 + std::max(1, lines) * 19;
        box(g, {kSide, y, width, h}, "superficie-2", "borda");
        line(g, "O que fazer", 13.0f, 600, "texto", {kSide + 14, y + 11, width - 28, 18});
        wrapped(g, way, 13.0f, 400, "texto", kSide + 14, y + 32, width - 28);
        return y + h + 18;
    }

    const int rows = (static_cast<int>(status_.created.size()) + 2) / 3;
    const juce::Rectangle<int> panel{kSide, y, width, 16 + rows * 28 - 2};
    box(g, panel, "superficie-2", "borda");
    const int cellW = (width - 20 - 16) / 3;
    for (int i = 0; i < static_cast<int>(status_.created.size()); ++i) {
        const auto look = stemLook(status_.created[static_cast<std::size_t>(i)]);
        const int x = kSide + 10 + (i % 3) * (cellW + 8);
        const int row = y + 8 + (i / 3) * 28;
        badge(g, {x, row + 3, 24, 20}, look.palette, look.icon);
        line(g, text(look.name), 13.0f, 500, "texto", {x + 32, row, cellW - 32, 26});
    }
    y = panel.getBottom() + 6;
    if (!status_.silent.empty()) {
        const auto note = utf8(status_.options.skipSilent ? "Em silêncio, sem faixa: " : "Em silêncio: ") + names(status_.silent) + ".";
        y += wrapped(g, note, 13.0f, 400, "texto-apoio", kSide, y, width);
    }
    return y + 18;
}

void StemsWindow::applyPreview(Preview preview)
{
    forced_ = true;
    mode_ = 6;
    status_ = StemStatus{};
    const bool detail = target_.kind != Kind::stems;
    status_.options.model = detail ? model() : StemModel::htdemucs6;
    status_.options.keep = stemsOf(status_.options.model);
    status_.options.name = "ensaio";
    status_.options.skipSilent = true;
    gpu_ = hasGpu_ = true;
    switch (preview) {
    case Preview::twelveOff: break;
    case Preview::four:
        mode_ = 4;
        off_ = {"bass", "other"};
        gpu_ = false;
        break;
    case Preview::noModel: forcedMissing_ = true; break;
    case Preview::noFission:
        mode_ = 4;
        forcedNoFission_ = true;
        break;
    case Preview::recording: recording_ = true; break;
    case Preview::running:
    case Preview::paused:
        status_.state = StemState::running;
        status_.stage = StemStage::separating;
        status_.progress = 0.42;
        status_.remaining = 14.0;
        status_.paused = preview == Preview::paused;
        break;
    case Preview::done:
        status_.state = StemState::done;
        status_.created = detail ? stemsOf(model()) : std::vector<std::string>{"drums", "bass", "vocals", "piano", "guitar"};
        if (!detail) status_.silent = {"other"};
        break;
    case Preview::memory:
    case Preview::disk:
    case Preview::audio:
        status_.state = StemState::failed;
        status_.failure = preview == Preview::memory ? StemFailure::memory
                          : preview == Preview::disk ? StemFailure::disk
                                                     : StemFailure::audio;
        status_.message = "As faixas precisam de 130 MB, e há 120 MB livres no disco do projeto.";
        break;
    }
    refresh();
}
}  // namespace daw::ui
