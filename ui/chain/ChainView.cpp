#include "ui/chain/ChainView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineView.h"

namespace daw::ui {
namespace {
constexpr int kStripW = 28;
constexpr int kGap = 12;
constexpr int kStubW = 32;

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

ChainView::ChainView(Backend& backend, TimelineView& timeline) : backend_(backend), timeline_(timeline)
{
    viewport_.setViewedComponent(&content_, false);
    viewport_.setScrollBarsShown(false, true);
    viewport_.setScrollBarThickness(8);
    addAndMakeVisible(viewport_);
    add_.setButtonText("+ Adicionar efeito");
    add_.onClick = [this] { showAddMenu(); };
    content_.addChildComponent(add_);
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
    for (const auto& effect : effects) {
        signature += "|" + std::to_string(effect.id) + (fx::specOf(effect.kind) ? "" : effect.enabled ? "+" : "-");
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
            piece = std::move(view);
        } else {
            piece = std::make_unique<Stub>(juce::String::fromUTF8(effect.name.c_str()), effect.enabled);
        }
        content_.addAndMakeVisible(*piece);
        pieces_.push_back(std::move(piece));
    }
    add_.setVisible(hasTrack_);
    layout();
    repaint();
}

void ChainView::layout()
{
    int x = 4;
    for (auto& piece : pieces_) {
        auto* view = dynamic_cast<FxView*>(piece.get());
        const int width = view != nullptr ? view->preferredWidth() : kStubW;
        piece->setBounds(x, 6, width, FxView::kCardHeight);
        x += width + kGap;
    }
    add_.setBounds(x + 8, 6 + FxView::kCardHeight / 2 - 13, 150, 26);
    content_.setSize(std::max(x + 170, viewport_.getWidth()), std::max(viewport_.getHeight() - 8, 0));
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

void ChainView::resized()
{
    viewport_.setBounds(getLocalBounds().withTrimmedLeft(8 + kStripW));
    layout();
}

void ChainView::showAddMenu()
{
    closeAddMenu();
    auto menu = std::make_unique<AddMenu>();
    menu->onPick = [safe = juce::Component::SafePointer<ChainView>(this)](EffectKind kind) {
        if (safe != nullptr) {
            safe->closeAddMenu();
            safe->addEffect(kind);
        }
    };
    menu->onDismiss = [safe = juce::Component::SafePointer<ChainView>(this)] {
        if (safe != nullptr) {
            safe->closeAddMenu();
        }
    };
    if (auto* top = getTopLevelComponent()) {
        menu->showOver(*top, top->getLocalArea(&add_, add_.getLocalBounds()).getPosition());
        addMenu_ = std::move(menu);
    }
}

void ChainView::closeAddMenu()
{
    if (addMenu_ == nullptr) {
        return;
    }
    // quem chamou pode estar dentro do menu: sai da tela agora e morre no próximo tique
    addMenu_->setVisible(false);
    retired_.push_back(std::move(addMenu_));
}

void ChainView::addEffect(EffectKind kind)
{
    const auto added = backend_.effects().add(track_, kind);
    if (!added.ok()) {
        if (onStatus) {
            onStatus(daw::Status{added.error()});
        }
        return;
    }
    // o efeito nasce com os padrões do design, no mesmo passo de desfazer
    if (const auto* spec = fx::specOf(kind)) {
        for (const auto& control : spec->controls) {
            backend_.effects().setParam(added.value(), control.key, fx::toEngine(control.map, control.def), true);
        }
        if (spec->bandButtons) {
            applyBandSettings(backend_, added.value(), false, true);
        }
    }
    rebuild();
    if (onChanged) {
        onChanged();
    }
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
