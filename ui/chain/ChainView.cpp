#include "ui/chain/ChainView.h"
#include "ui/options/Behaviour.h"

#include "ui/chain/ChainOrder.h"

#include "engine/Backend.h"
#include "ui/instrument/InstrumentViews.h"
#include "ui/theme/Fonts.h"
#include "ui/shell/timbres/TimbreList.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineView.h"

namespace daw::ui {
namespace {
constexpr int kStripW = 28;
constexpr int kGap = 12;
constexpr int kStubW = 32;
constexpr int kLeft = 4;  // margem da primeira peça na cadeia

// Risco vertical que mostra onde a peça arrastada cai.
class Risk : public juce::Component {
public:
    void paint(juce::Graphics& g) override { g.fillAll(token("controle-ativo")); }
};

int widthOf(const juce::Component& piece)
{
    return piece.getBoundsInParent().getWidth();  // já com a redução, se houver
}

// Alça na borda direita da peça: arrastar muda a largura, duplo clique volta ao tamanho do design.
class WidthHandle : public juce::Component {
public:
    WidthHandle() { setMouseCursor(juce::MouseCursor::LeftRightResizeCursor); }
    std::function<void()> onStart, onEnd, onReset;
    std::function<void(int delta)> onDrag;
    void paint(juce::Graphics& g) override
    {
        if (isMouseOverOrDragging()) {
            g.setColour(token("controle-ativo"));
            g.fillRect(getLocalBounds().withSizeKeepingCentre(3, getHeight()));
        }
    }
    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { repaint(); }
    void mouseDown(const juce::MouseEvent&) override { onStart(); }
    // posição na tela: a alça anda junto com a borda durante o arrasto
    void mouseDrag(const juce::MouseEvent& e) override { onDrag(e.getScreenX() - e.getMouseDownScreenX()); }
    void mouseUp(const juce::MouseEvent&) override
    {
        onEnd();
        repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override { onReset(); }
};

// Efeito que ainda não tem FxSpec: peça estreita com o nome em pé.
class Stub : public juce::Component {
public:
    Stub(juce::String name, bool on) : name_(std::move(name)), on_(on) {}
    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour(token("visor"));
        g.fillRect(area);
        g.setColour(token("controle-ativo"));
        g.drawRect(area, 1.0f);
        g.setColour(token(on_ ? "lampada" : "texto-apoio"));
        g.fillEllipse(10.0f, 8.0f, 12.0f, 12.0f);
        g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, area.getCentreX(),
                                                       area.getCentreY()));
        draw::drawText(g, name_, area.withSizeKeepingCentre(area.getHeight() - 60.0f, area.getWidth()),
                       fonts::text(12.0f, 700), token("texto"), juce::Justification::centred);
    }

private:
    juce::String name_;
    bool on_;
};
constexpr int kVstW = 150;

// Peça de um VST3 de efeito: liga/desliga, abrir a janela do plugin (botão ou duplo clique), remover e
// arrastar pelo cabeçalho. Os botões do som ficam na janela do próprio plugin.
class VstPiece : public juce::Component {
public:
    VstPiece(juce::String name, bool on) : name_(std::move(name)), on_(on) {}
    std::function<void()> onToggle, onOpen, onRemove;
    std::function<void(int phase, juce::Point<int> at)> onPieceDrag;

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour(token("visor"));
        g.fillRect(area);
        g.setColour(token("controle-ativo"));
        g.drawRect(area, 1.0f);
        g.fillRect(area.withTrimmedTop(kHeader).withHeight(1.0f));
        g.setColour(token(on_ ? "lampada" : "texto-apoio"));
        const juce::Rectangle<float> dot{8.0f, 7.5f, 12.0f, 12.0f};
        on_ ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(0.5f), 1.5f);
        draw::drawText(g, name_, {26.0f, 0.0f, area.getWidth() - 30.0f, kHeader}, fonts::text(13.0f, 700), token("texto"),
                       juce::Justification::centredLeft);
        draw::drawText(g, on_ ? "VST3" : "VST3, desligado", {0.0f, 60.0f, area.getWidth(), 16.0f}, fonts::text(12.0f, 400),
                       token("texto-apoio"), juce::Justification::centred);
        for (const auto& [box, label] : {std::pair{openBox(), "Abrir janela"}, std::pair{removeBox(), "Remover"}}) {
            g.setColour(token("controle"));
            g.fillRoundedRectangle(box, 2.0f);
            draw::drawText(g, label, box, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
        }
    }
    void mouseDown(const juce::MouseEvent&) override { moving_ = false; }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (e.getMouseDownY() >= kHeader || (!moving_ && e.getDistanceFromDragStart() < 4) || !onPieceDrag) {
            return;
        }
        if (!moving_) {
            moving_ = true;
            onPieceDrag(0, getParentComponent()->getLocalPoint(this, e.getMouseDownPosition()));
        }
        onPieceDrag(1, getParentComponent()->getLocalPoint(this, e.getPosition()));
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (moving_) {
            moving_ = false;
            onPieceDrag(2, {});
            return;
        }
        if (e.getNumberOfClicks() > 1) {
            return;  // o duplo clique é tratado à parte
        }
        const auto p = e.position;
        if (p.x < 24.0f && p.y < kHeader) {
            onToggle();
        } else if (openBox().contains(p)) {
            onOpen();
        } else if (removeBox().contains(p)) {
            onRemove();
        }
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!removeBox().contains(e.position) && !openBox().contains(e.position) && e.position.x >= 24.0f) {
            onOpen();
        }
    }

private:
    static constexpr float kHeader = 27.0f;
    juce::Rectangle<float> openBox() const { return {12.0f, 96.0f, static_cast<float>(getWidth()) - 24.0f, 26.0f}; }
    juce::Rectangle<float> removeBox() const { return {12.0f, 130.0f, static_cast<float>(getWidth()) - 24.0f, 26.0f}; }

    juce::String name_;
    bool on_;
    bool moving_ = false;
};

// Botão do timbre na tira da faixa (design ListaPlugins): ícone, ou triângulo se falta plugin, e o asterisco.
class TimbreKey : public juce::Component, public juce::SettableTooltipClient {
public:
    void set(juce::Colour ink, bool modified, bool missing, const juce::String& tip)
    {
        ink_ = ink;
        modified_ = modified;
        missing_ = missing;
        setTooltip(tip);
        repaint();
    }
    void paint(juce::Graphics& g) override
    {
        drawIcon(g, missing_ ? Icon::warning : Icon::timbre, {5.0f, 7.0f, 18.0f, 18.0f}, ink_);
        if (modified_) {
            draw::drawText(g, "*", juce::Rectangle<float>{0.0f, 28.0f, 28.0f, 14.0f}, fonts::text(15.0f, 700), ink_,
                           juce::Justification::centred);
        }
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (onClick && getLocalBounds().contains(e.getPosition())) {
            onClick();
        }
    }
    std::function<void()> onClick;

private:
    juce::Colour ink_;
    bool modified_ = false;
    bool missing_ = false;
};
}  // namespace

TrackTag trackTagOf(Backend& backend, Id track)
{
    TrackTag tag;
    const auto tracks = backend.tracks().list();
    if (!tracks.ok()) {
        return tag;
    }
    int number = 0;
    for (const auto& info : tracks.value()) {
        const bool group = info.kind == TrackKind::group;
        number += group ? 0 : 1;
        if (info.id != track) {
            continue;
        }
        tag.track = track;
        tag.number = group ? 0 : number;
        tag.name = juce::String::fromUTF8(info.name.c_str());
        const juce::String index{((std::max(number, 1) - 1) % 8) + 1};
        if (info.colour) {
            tag.fill = draw::hexColour(info.colour->hex());
            tag.ink = token(draw::relativeLuminance(tag.fill) > 0.179 ? "cor-texto-escuro" : "cor-texto-claro");
        } else {
            tag.fill = token("faixa-" + index);
            tag.ink = token("faixa-" + index + "-texto");
        }
    }
    return tag;
}

void ChainView::DropZone::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced(0.5f);
    juce::Path outline;
    outline.addRoundedRectangle(area, 3.0f);
    const float dashes[] = {3.0f, 3.0f};
    juce::Path dashed;
    juce::PathStrokeType{1.0f}.createDashedStroke(dashed, outline, dashes, 2);
    g.setColour(token("controle-ativo"));
    g.fillPath(dashed);
    draw::drawText(g, "Solte um plugin aqui", area.withTrimmedTop(72.0f).withHeight(16.0f), fonts::text(12.0f),
                   token("texto-apoio"), juce::Justification::centred);
}

ChainView::ChainView(Backend& backend, TimelineView& timeline) : backend_(backend), timeline_(timeline)
{
    viewport_.setViewedComponent(&content_, false);
    viewport_.setScrollBarsShown(false, false, false, true);  // sem barra, como no design: rola com a roda
    viewport_.setScrollBarThickness(8);
    addAndMakeVisible(viewport_);
    zone_.setInterceptsMouseClicks(false, false);
    content_.addChildComponent(zone_);
    add_.setButtonText("+ Inserir plugin");
    add_.onClick = [this] {
        if (onAddMenu) {
            onAddMenu(track_, add_);
        }
    };
    content_.addChildComponent(add_);
    saveTimbre_.setParts({KeyButton::Part::ofIcon(Icon::timbre, 14.0f), KeyButton::Part::ofText("Salvar como timbre")});
    saveTimbre_.setTextPx(12.0f);
    saveTimbre_.setPadding(12);
    saveTimbre_.onClick = [this] {
        if (onSaveTimbre) {
            onSaveTimbre(track_);
        }
    };
    content_.addChildComponent(saveTimbre_);
    auto key = std::make_unique<TimbreKey>();
    key->onClick = [this] {
        if (onTimbreMenu) {
            onTimbreMenu(track_, *timbreIcon_, timbreIcon_->getLocalBounds());
        }
    };
    timbreIcon_ = std::move(key);
    addChildComponent(*timbreIcon_);
    risk_ = std::make_unique<Risk>();
    content_.addChildComponent(*risk_);
    startTimerHz(10);
}

void ChainView::timerCallback()
{
    retired_.clear();
    if (isShowing()) {
        rebuild();
    }
}

void ChainView::refresh()
{
    rebuild();
    repaint();
}

void ChainView::rebuild()
{
    if (resizing_) {
        return;
    }
    if (pieceDrag_) {  // a peça arrastada não pode sair da tela no meio do gesto
        return;
    }
    // faixa selecionada; sem seleção, a primeira
    std::optional<Id> chosen = timeline_.selectedRow();
    const auto tracks = backend_.tracks().list();
    TrackTag tag;
    if (chosen) {
        tag = trackTagOf(backend_, *chosen);
    }
    if (tag.track == 0 && tracks.ok() && !tracks.value().empty()) {
        tag = trackTagOf(backend_, tracks.value().front().id);
    }
    hasTrack_ = tag.track != 0;
    track_ = tag.track;
    std::vector<EffectInfo> effects;
    if (hasTrack_) {
        if (const auto list = backend_.effects().list(track_); list.ok()) {
            effects = list.value();
        }
    }
    std::string signature = std::to_string(track_) + tag.name.toStdString() + std::to_string(tag.fill.getARGB());
    midi_ = tracks.ok() && std::any_of(tracks.value().begin(), tracks.value().end(), [this](const auto& info) {
                return info.id == track_ && info.kind == TrackKind::midi;
            });
    const auto current = midi_ ? backend_.instruments().current(track_) : TrackInstrument{};
    const auto* load = midi_ && controller_ != nullptr ? controller_->loadOn(track_) : nullptr;
    // um VST abrindo toma o lugar do instrumento antigo, que segue tocando
    const auto instrument = hasTrack_ && load == nullptr ? backend_.instruments().on(track_) : std::nullopt;
    signature += "|i" + std::to_string(current.id) + current.name + (midi_ ? "m" : "");
    if (load != nullptr) {
        signature += "|l" + load->next.identifier + (load->failed ? "f" : load->slow(InstrumentController::now()) ? "s" : "c");
    }
    for (const auto& effect : effects) {
        signature += "|" + std::to_string(effect.id) + (fx::specOf(effect.kind) ? "" : effect.enabled ? "+" : "-");
    }
    // as marcas de timbre vêm da timeline (lidas pelo MainView quando o projeto muda, nunca aqui)
    const auto* mark = hasTrack_ ? timeline_.timbreMark(track_) : nullptr;
    if (mark != nullptr) {
        signature += "|t" + mark->name.toStdString() + std::to_string(mark->attached) + std::to_string(mark->modified)
                     + std::to_string(mark->missing) + std::to_string(mark->empty);
    }
    if (signature == signature_) {
        return;
    }
    signature_ = signature;
    trackNumber_ = tag.number;
    trackName_ = tag.name;
    trackColour_ = tag.fill;

    for (auto& piece : pieces_) {
        piece->setVisible(false);
        retired_.push_back(std::move(piece));
    }
    pieces_.clear();
    for (auto& handle : handles_) {
        handle->setVisible(false);
        retired_.push_back(std::move(handle));
    }
    handles_.clear();
    if (instrument_) {
        instrument_->setVisible(false);
        retired_.push_back(std::move(instrument_));
    }
    if (card_) {
        card_->setVisible(false);
        retired_.push_back(std::move(card_));
    }
    if (!instrument) {
        card_ = makeCard();
        if (card_) {
            content_.addAndMakeVisible(*card_);
        }
    }
    if (instrument) {
        instrument_ = makeInstrumentView(backend_, *instrument, false);
        if (instrument_) {
            instrument_->onStatus = [this](const daw::Status& status) {
                if (onStatus) {
                    onStatus(status);
                }
            };
            instrument_->onChanged = [this] {
                if (onChanged) {
                    onChanged();
                }
            };
            instrument_->onOpen = [this, id = *instrument] {
                if (onOpen) {
                    onOpen(id);
                }
            };
            instrument_->onSwap = [this](juce::Point<int> at) {
                if (onInstrumentMenu && instrument_) {
                    onInstrumentMenu(track_, *instrument_, at);
                }
            };
            content_.addAndMakeVisible(*instrument_);
        }
    }
    for (const auto& effect : effects) {
        std::unique_ptr<juce::Component> piece;
        if (const auto* spec = fx::specOf(effect.kind)) {
            auto view = std::make_unique<FxView>(backend_, effect.id, *spec, false);
            view->onStatus = [this](const daw::Status& status) {
                if (onStatus) {
                    onStatus(status);
                }
            };
            view->onChanged = [this] {
                if (onChanged) {
                    onChanged();
                }
            };
            view->onOpen = [this, id = effect.id] {
                if (onOpen) {
                    onOpen(id);
                }
            };
            view->onShift = [this, id = effect.id](int delta) { shift(id, delta); };
            view->onPieceDrag = [this, id = effect.id](int phase, juce::Point<int> at) { pieceDrag(id, phase, at); };
            view->setExtraWidth(extraWidth_.count(effect.id) > 0 ? extraWidth_[effect.id] : 0);
            piece = std::move(view);
        } else if (effect.kind == EffectKind::vst) {
            auto vst = std::make_unique<VstPiece>(juce::String::fromUTF8(effect.name.c_str()), effect.enabled);
            // o projeto muda dentro do clique: a peça antiga só morre no próximo tique (retired_)
            const auto done = [this](const daw::Status& status) {
                if (onStatus) {
                    onStatus(status);
                }
                rebuild();
                if (onChanged) {
                    onChanged();
                }
            };
            vst->onToggle = [this, done, id = effect.id, on = effect.enabled] { done(backend_.effects().setEnabled(id, !on)); };
            vst->onRemove = [this, done, id = effect.id] { done(backend_.effects().remove(id)); };
            vst->onOpen = [this, id = effect.id] {
                if (onOpen) {
                    onOpen(id);
                }
            };
            vst->onPieceDrag = [this, id = effect.id](int phase, juce::Point<int> at) { pieceDrag(id, phase, at); };
            piece = std::move(vst);
        } else {
            piece = std::make_unique<Stub>(juce::String::fromUTF8(effect.name.c_str()), effect.enabled);
        }
        piece->setComponentID(juce::String{static_cast<juce::int64>(effect.id)});
        content_.addAndMakeVisible(*piece);
        pieces_.push_back(std::move(piece));
        auto handle = std::make_unique<WidthHandle>();
        auto* view = dynamic_cast<FxView*>(pieces_.back().get());
        if (view != nullptr) {
            auto start = std::make_shared<int>(0);
            const auto apply = [this, view, id = effect.id](int delta) {
                view->setExtraWidth(0);
                extraWidth_[id] = std::clamp(delta, -view->preferredWidth() / 2, 800);
                view->setExtraWidth(std::max(extraWidth_[id], 0));
                layout();
                view->resized();
                view->repaint();
            };
            handle->onStart = [this, start, id = effect.id] {
                resizing_ = true;
                *start = extraWidth_[id];
            };
            handle->onDrag = [apply, start](int delta) { apply(*start + delta); };
            handle->onEnd = [this] { resizing_ = false; };
            handle->onReset = [apply] { apply(0); };
            content_.addAndMakeVisible(*handle);
        }
        handles_.push_back(std::move(handle));
    }
    add_.setVisible(hasTrack_);
    zone_.setVisible(hasTrack_);
    const bool attached = mark != nullptr && mark->attached;
    const bool chain = mark != nullptr && !mark->empty;
    // como no design: salvar aparece se há cadeia e ela não é igual à do timbre; o ícone, se há cadeia ou timbre
    saveTimbre_.setVisible(chain && !(attached && !mark->modified));
    timbreIcon_->setVisible(hasTrack_ && (chain || attached));
    if (mark != nullptr) {
        const auto ink = token(draw::relativeLuminance(trackColour_) > 0.179 ? "cor-texto-escuro" : "cor-texto-claro");
        static_cast<TimbreKey&>(*timbreIcon_).set(
            ink, mark->modified, mark->missing,
            juce::String::fromUTF8(timbres::trackTip(mark->name.toStdString(), mark->modified, mark->missing).c_str()));
    }
    layout();
    repaint();
}

std::unique_ptr<InstrumentCard> ChainView::makeCard()
{
    if (!midi_ || controller_ == nullptr) {
        return nullptr;
    }
    const auto current = backend_.instruments().current(track_);
    const auto* load = controller_->loadOn(track_);
    if (load == nullptr && current.source != InstrumentSource::none && current.source != InstrumentSource::vst) {
        return nullptr;
    }
    const auto mode = load != nullptr                         ? InstrumentCard::Mode::load
                      : current.source == InstrumentSource::vst ? InstrumentCard::Mode::vst
                                                                : InstrumentCard::Mode::empty;
    auto card = std::make_unique<InstrumentCard>(mode, current, load != nullptr ? *load : InstrumentLoad{},
                                                 InstrumentController::now());
    auto* const raw = card.get();
    const Id track = track_;
    card->onSwap = [this, track, raw](juce::Point<int> at) {
        if (onInstrumentMenu) {
            onInstrumentMenu(track, *raw, at);
        }
    };
    card->onPick = [this, track](const InstrumentChoice& choice) { controller_->choose(track, choice); };
    card->onCancel = [this, track] { controller_->cancel(track); };
    card->onRetry = [this, track] { controller_->retry(track); };
    card->onOpenWindow = [this, id = current.id] {
        const auto status = showPluginWindow(backend_, id);
        if (onStatus) {
            onStatus(status);
        }
    };
    return card;
}

juce::Component* ChainView::firstPiece() const
{
    return instrument_ ? static_cast<juce::Component*>(instrument_.get()) : card_.get();
}

int ChainView::firstPieceX() const
{
    const int width = instrument_ ? instrument_->preferredWidth() : card_ ? card_->preferredWidth() : 0;
    return width > 0 ? kLeft + width + kGap : kLeft;
}

void ChainView::layout()
{
    if (auto* first = firstPiece()) {
        first->setBounds(kLeft, 6, firstPieceX() - kLeft - kGap, InstrumentView::kCardHeight);
    }
    int x = firstPieceX();
    for (std::size_t i = 0; i < pieces_.size(); ++i) {
        auto* view = dynamic_cast<FxView*>(pieces_[i].get());
        const int width = view != nullptr                                  ? view->preferredWidth()
                          : dynamic_cast<VstPiece*>(pieces_[i].get()) != nullptr ? kVstW
                                                                                 : kStubW;
        pieces_[i]->setBounds(x, 6, width, FxView::kCardHeight);
        // mais estreita que o design: a peça inteira diminui na mesma proporção, sem deformar os botões
        float scale = 1.0f;
        if (view != nullptr) {
            const auto found = extraWidth_.find(view->effect());
            if (found != extraWidth_.end() && found->second < 0) {
                scale = static_cast<float>(width + found->second) / static_cast<float>(width);
            }
        }
        pieces_[i]->setTransform(scale < 1.0f ? juce::AffineTransform::scale(scale, scale, static_cast<float>(x), 6.0f)
                                              : juce::AffineTransform{});
        const int shown = juce::roundToInt(static_cast<float>(width) * scale);
        if (i < handles_.size() && view != nullptr) {
            handles_[i]->setBounds(x + shown - 2, 6, kGap, FxView::kCardHeight);
            handles_[i]->toFront(false);
        }
        x += shown + kGap;
    }
    content_.setSize(std::max(x + 230, viewport_.getWidth()), std::max(viewport_.getHeight(), 0));
    // fim da cadeia (mockup ListaPlugins): área tracejada até a borda, com o botão no meio
    zone_.setBounds(x, 6, content_.getWidth() - x - 8, FxView::kCardHeight);
    add_.setBounds(zone_.getBounds().getCentreX() - 55, 6 + 99, 110, 26);
    saveTimbre_.setBounds(zone_.getBounds().getCentreX() - 75, add_.getBottom() + 8, 150, 26);
}

void ChainView::paint(juce::Graphics& g)
{
    g.fillAll(token("superficie"));
    if (!hasTrack_) {
        draw::drawText(g, juce::String::fromUTF8("Crie uma faixa para adicionar efeitos"), getLocalBounds().toFloat(),
                       fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centred);
        return;
    }
    const juce::Rectangle<float> strip{8.0f, 6.0f, static_cast<float>(kStripW), static_cast<float>(FxView::kCardHeight)};
    g.setColour(trackColour_);
    g.fillRect(strip);
    const auto ink = token(draw::relativeLuminance(trackColour_) > 0.179 ? "cor-texto-escuro" : "cor-texto-claro");
    if (trackNumber_ > 0) {
        draw::drawText(g, juce::String{trackNumber_}, strip.withHeight(26.0f), fonts::text(12.0f, 700), ink,
                       juce::Justification::centred);
    }
    juce::Graphics::ScopedSaveState state{g};
    const juce::Point<float> centre{strip.getCentreX(), strip.getBottom() - 60.0f};
    g.addTransform(juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, centre.x, centre.y));
    draw::drawText(g, trackName_, juce::Rectangle<float>{100.0f, 20.0f}.withCentre(centre), fonts::text(12.0f, 700), ink,
                   juce::Justification::centred);
}

void ChainView::openTimbreMenu()
{
    if (timbreIcon_->isVisible()) {
        static_cast<TimbreKey&>(*timbreIcon_).onClick();
    }
}

void ChainView::pieceDrag(Id effect, int phase, juce::Point<int> at)
{
    if (phase == 0) {
        pieceFrom_ = -1;
        for (std::size_t i = 0; i < pieces_.size(); ++i) {
            if (pieces_[i]->getComponentID() == juce::String{static_cast<juce::int64>(effect)}) {
                pieceFrom_ = static_cast<int>(i);
            }
        }
        if (pieceFrom_ < 0) {
            return;
        }
        pieceDrag_ = true;
        pieceId_ = effect;
        pieceTo_ = pieceFrom_;
        pieceGrab_ = at.x - pieces_[static_cast<std::size_t>(pieceFrom_)]->getBoundsInParent().getX();
        pieces_[static_cast<std::size_t>(pieceFrom_)]->setAlpha(0.35f);  // a peça na mão apaga um pouco
        pieces_[static_cast<std::size_t>(pieceFrom_)]->toFront(false);
        risk_->setVisible(false);
        return;
    }
    if (!pieceDrag_) {
        return;
    }
    auto& piece = *pieces_[static_cast<std::size_t>(pieceFrom_)];
    if (phase == 1) {
        const float scale = piece.getTransform().mat00;
        piece.setTopLeftPosition(at.x - pieceGrab_, piece.getY());
        if (scale < 1.0f) {  // a redução gira em torno do canto da peça: acompanha o canto
            piece.setTransform(juce::AffineTransform::scale(scale, scale, static_cast<float>(piece.getX()),
                                                            static_cast<float>(piece.getY())));
        }
        std::vector<int> widths;
        for (const auto& other : pieces_) {
            widths.push_back(widthOf(*other));
        }
        const int centre = at.x - pieceGrab_ + widthOf(piece) / 2;
        const int to = chainorder::dropIndex(widths, kGap, firstPieceX(), pieceFrom_, centre);
        if (to >= 0) {
            pieceTo_ = to;
            showRisk(to);
        }
        return;
    }
    if (phase != 2 && phase != 3) {
        return;
    }
    // soltar (2) ou Esc (3): a peça volta ao lugar; só o soltar move, num passo de desfazer
    const int from = pieceFrom_;
    const int to = pieceTo_;
    pieceDrag_ = false;
    pieceFrom_ = -1;
    piece.setAlpha(1.0f);
    risk_->setVisible(false);
    if (phase == 2 && to >= 0 && to != from) {
        const auto status = backend_.effects().move(pieceId_, to);
        if (onStatus) {
            onStatus(status);
        }
        rebuild();
        if (onChanged) {
            onChanged();
        }
    }
    layout();
}

void ChainView::showRisk(int to)
{
    std::vector<int> widths;
    for (const auto& piece : pieces_) {
        widths.push_back(widthOf(*piece));
    }
    const int x = chainorder::riskX(widths, kGap, firstPieceX(), pieceFrom_, to);
    if (x == -1) {  // nada muda
        risk_->setVisible(false);
        return;
    }
    risk_->setBounds(std::max(0, x), 6, 3, FxView::kCardHeight);
    risk_->setVisible(true);
    risk_->toFront(false);
}

void ChainView::resized()
{
    viewport_.setBounds(getLocalBounds().withTrimmedLeft(8 + kStripW));
    timbreIcon_->setBounds(8, 6 + 30, kStripW, 44);
    layout();
}

void ChainView::shift(Id effect, int delta)
{
    const auto list = backend_.effects().list(track_);
    if (!list.ok()) {
        return;
    }
    for (std::size_t i = 0; i < list.value().size(); ++i) {
        const int to = static_cast<int>(i) + delta;
        if (list.value()[i].id != effect || to < 0 || to >= static_cast<int>(list.value().size())) {
            continue;
        }
        const auto status = backend_.effects().move(effect, to);
        if (onStatus) {
            onStatus(status);
        }
        rebuild();
        if (onChanged) {
            onChanged();
        }
        return;
    }
}
}  // namespace daw::ui
