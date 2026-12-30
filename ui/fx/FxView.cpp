#include "ui/fx/FxView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "ui/fx/AmpModels.h"

namespace daw::ui {
namespace {
constexpr int kWindowWidth = 720;
constexpr int kKnobRowH = 180;   // linha de botões na janela
constexpr int kKnobGap = 6;
constexpr int kWindowTop = 71;   // primeira linha sem desenho grande
constexpr int kGraphTop = 279;   // primeira linha abaixo do desenho
constexpr int kWindowFoot = 37;  // dica no rodapé
constexpr float kCardHeader = 27.0f;
constexpr float kWindowHeader = 31.0f;
constexpr int kCellW = 72;
constexpr int kCellH = 96;
constexpr int kCardGraphW = 236;

juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }

// Botões Figura / ms na janela do delay: 3 linhas de 24 px com 6 px de folga.
constexpr int kFigureH = 90;
constexpr float kFigureRow = 24.0f;
constexpr float kFigureGap = 4.0f;
const char* const kFigureBases[6] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32"};
const char* const kFigureVariations[3] = {"", ".", "T"};
const char* const kFigureVariationNames[3] = {"Reta", "Pontuada", "Tercina"};

int figureTop(const fx::Spec& spec)
{
    return (spec.graph == fx::Graph::none ? kWindowTop : kGraphTop) + fx::windowRows(spec) * (kKnobRowH + kKnobGap);
}

// Botões da banda escolhida (EQ 8, janela), na mesma faixa dos botões Figura / ms.
// Linha 0: 8 bandas; linha 1: 6 tipos; linha 2: 3 inclinações e a liga.
constexpr float kBandRow = 24.0f;
constexpr float kBandRowStep = 30.0f;
constexpr int kBandTypeOrder[6] = {3, 1, 0, 5, 2, 4};  // Corta-baixas, Shelf grave, Sino, Notch, Shelf agudo, Corta-altas
constexpr int kBandSlopes[3] = {12, 24, 48};

juce::Rectangle<float> bandCell(int top, int row, int col)
{
    const int cols = row == 0 ? fx::kEqBands : (row == 1 ? 6 : 4);
    const float gap = 4.0f;
    const float cell = (static_cast<float>(kWindowWidth) - 18.0f - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    return {9.0f + static_cast<float>(col) * (cell + gap), static_cast<float>(top) + static_cast<float>(row) * kBandRowStep, cell,
            kBandRow};
}

// Botões Overdrive / Distortion: uma linha de 24 px acima do desenho (janela do overdrive).
constexpr float kTypeRow = 24.0f;
const char* const kTypeNames[2] = {"Overdrive", "Distortion"};
juce::Rectangle<float> typeButton(int i) { return {9.0f + static_cast<float>(i) * 128.0f, 67.0f, 120.0f, kTypeRow}; }

struct FigureLayout {
    juce::Rectangle<float> mode[2], figs[6], vars[3], text, livre, snap;
};

FigureLayout figureLayout(int top, int width)
{
    FigureLayout l;
    const float y = static_cast<float>(top);
    const float w = static_cast<float>(width) - 18.0f;  // margem de 9 px dos dois lados
    const float x0 = 9.0f;
    l.mode[0] = {x0, y, 116.0f, kFigureRow};
    l.mode[1] = {x0 + 120.0f, y, 60.0f, kFigureRow};
    l.text = {x0 + 192.0f, y, w - 192.0f, kFigureRow};
    const float cell = (w - 5.0f * kFigureGap) / 6.0f;
    for (int i = 0; i < 6; ++i) {
        l.figs[i] = {x0 + static_cast<float>(i) * (cell + kFigureGap), y + 30.0f, cell, kFigureRow};
    }
    for (int j = 0; j < 3; ++j) {
        l.vars[j] = {x0 + static_cast<float>(j) * (cell + kFigureGap), y + 60.0f, cell, kFigureRow};
    }
    l.livre = {x0, y + 30.0f, w - 170.0f, kFigureRow};
    l.snap = {x0 + w - 160.0f, y + 30.0f, 160.0f, kFigureRow};
    return l;
}
// Controles na peça: a ordem da peça (cardOrder) pode ser um subconjunto da janela.
int shownCount(const fx::Spec& spec)
{
    return spec.cardOrder.empty() ? static_cast<int>(spec.controls.size()) : static_cast<int>(spec.cardOrder.size());
}
}  // namespace

// Aplica o padrão ou o preset de tipo, inclinação e ligada das 8 bandas do EQ 8.
void applyBandSettings(Backend& backend, Id effect, bool preset, bool continuing)
{
    const auto ajuste = preset ? fx::eq8Preset() : fx::eq8Padrao();
    for (int b = 0; b < fx::kEqBands; ++b) {
        const auto& a = ajuste[static_cast<std::size_t>(b)];
        backend.effects().setParam(effect, fx::bandKey(b, "type"), a.type, continuing);
        backend.effects().setParam(effect, fx::bandKey(b, "slope"), a.slope, continuing);
        backend.effects().setParam(effect, fx::bandKey(b, "on"), a.on ? 1 : 0, continuing);
    }
}

FxView::FxView(Backend& backend, Id effect, const fx::Spec& spec, bool window)
    : backend_(backend), effect_(effect), spec_(spec), window_(window)
{
    setWantsKeyboardFocus(true);
    for (std::size_t i = 0; i < spec.controls.size(); ++i) {
        // Botão grande só quando a janela tem poucas colunas (EQ 8 usa 8 colunas: botões pequenos).
        auto knob = std::make_unique<FxKnob>(spec.controls[i], window && fx::windowColumns(spec) <= 5);
        knob->onSet = [this, i](double shown, bool continuing) { set(static_cast<int>(i), shown, continuing); };
        knob->onGestureEnd = [this] { changed(); };
        addAndMakeVisible(*knob);
        knobs_.push_back(std::move(knob));
    }
    setSize(preferredWidth(), preferredHeight());
    refresh();
    startTimerHz(30);
}

int FxView::preferredWidth() const
{
    if (window_) {
        return kWindowWidth;
    }
    const int cells = shownCount(spec_) + (spec_.meter ? 1 : 0);
    const int graph = spec_.graph == fx::Graph::none ? 0 : kCardGraphW + 3;
    // Cabeçalho (nome, predefinição, ícones) precisa de 3 colunas de células, senão se sobrepõe.
    const int cellsW = std::max((cells + 1) / 2, 3) * (kCellW + 3);
    return 3 + graph + cellsW;
}

int FxView::preferredHeight() const
{
    if (!window_) {
        return kCardHeight;
    }
    return figureTop(spec_) - kKnobGap + kWindowFoot + ((spec_.figureButtons || spec_.bandButtons) ? kFigureH : 0);
}

void FxView::setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink)
{
    trackLabel_ = label;
    trackFill_ = fill;
    trackInk_ = ink;
    repaint();
}

double FxView::valueOf(const char* key) const
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        if (std::strcmp(spec_.controls[i].key, key) == 0) {
            return knobs_[i]->value();
        }
    }
    return 0.0;
}

bool FxView::refresh()
{
    const auto params = backend_.effects().params(effect_);
    if (!params.ok()) {
        return false;
    }
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        for (const auto& info : params.value()) {
            if (info.key == spec_.controls[i].key) {
                knobs_[i]->setValue(fx::fromEngine(spec_.controls[i].map, info.value));
            }
        }
    }
    for (const auto& info : params.value()) {
        if (info.key == "type") {
            driveType_ = static_cast<int>(info.value + 0.5);
        }
        for (int b = 0; b < fx::kEqBands; ++b) {
            auto& band = bands_[static_cast<std::size_t>(b)];
            if (info.key == fx::bandKey(b, "type")) {
                band.type = static_cast<int>(info.value + 0.5);
            } else if (info.key == fx::bandKey(b, "slope")) {
                band.slope = static_cast<int>(info.value + 0.5);
            } else if (info.key == fx::bandKey(b, "on")) {
                band.on = info.value >= 0.5;
            }
        }
    }
    if (spec_.graph == fx::Graph::file || spec_.graph == fx::Graph::amp) {
        if (const auto ir = backend_.effects().ir(effect_); ir.ok()) {
            irPath_ = ir.value().path;
            irError_ = ir.value().error;
            irDetail_ = ir.value().detail;
            const bool exists = juce::File{juce::String::fromUTF8(irPath_.c_str())}.existsAsFile();
            irState_ = fx::irStateOf(irPath_, ir.value().loaded, exists);
        }
    }
    showKnobState();
    repaint();
    return true;
}

// Botões apagados com o efeito desligado e no amp sem modelo (o som passa limpo).
void FxView::showKnobState()
{
    const bool silent = spec_.graph == fx::Graph::amp && irState_ != fx::IrState::loaded;
    for (auto& knob : knobs_) {
        knob->setOn(on_ && !silent);
    }
}

void FxView::timerCallback()
{
    if (!isShowing()) {
        return;
    }
    // ligado/desligado pode vir do undo ou do console
    bool found = false;
    if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            if (const auto effects = backend_.effects().list(track.id); effects.ok()) {
                for (const auto& info : effects.value()) {
                    if (info.id == effect_) {
                        found = true;
                        on_ = info.enabled;
                    }
                }
            }
        }
    }
    if (!found || !refresh()) {
        if (onClose) {
            onClose();
        }
        return;
    }
    if (const auto meter = backend_.effects().meter(effect_); meter.ok()) {
        // blocos parados = transporte parado: os medidores caem
        const bool live = meter.value().blocks != meter_.blocks;
        meter_ = meter.value();
        if (!live) {
            meter_.inDb = meter_.outDb = -100.0;
            meter_.reductionDb = 0.0;
        }
        history_.push(static_cast<float>(meter_.inDb), static_cast<float>(meter_.outDb));
    }
}

void FxView::set(int index, double shown, bool continuing)
{
    const auto& control = spec_.controls[static_cast<std::size_t>(index)];
    const auto params = backend_.effects().params(effect_);
    if (!params.ok()) {
        return;
    }
    for (const auto& info : params.value()) {
        if (info.key == control.key) {
            const double value = std::clamp(fx::toEngine(control.map, shown), info.min, info.max);
            const auto status = backend_.effects().setParam(effect_, control.key, value, continuing);
            if (!status.ok() && onStatus) {
                onStatus(status);
            }
        }
    }
    repaint();
}

void FxView::apply(bool preset)
{
    preset_ = preset;
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        const auto& control = spec_.controls[i];
        const double shown = preset ? control.preset : control.def;
        knobs_[i]->setValue(shown);
        set(static_cast<int>(i), shown, i > 0);
    }
    if (spec_.bandButtons) {
        applyBandSettings(backend_, effect_, preset, true);
    }
    changed();
}

bool FxView::matches(bool preset) const
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        const auto& control = spec_.controls[i];
        if (std::abs(fx::toNorm(control, knobs_[i]->value()) - fx::toNorm(control, preset ? control.preset : control.def)) >
            0.004) {
            return false;
        }
    }
    if (spec_.bandButtons) {
        const auto ajuste = preset ? fx::eq8Preset() : fx::eq8Padrao();
        for (std::size_t b = 0; b < ajuste.size(); ++b) {
            if (bands_[b].type != ajuste[b].type || bands_[b].slope != ajuste[b].slope || bands_[b].on != ajuste[b].on) {
                return false;
            }
        }
    }
    return true;
}

void FxView::changed()
{
    if (onChanged) {
        onChanged();
    }
}

void FxView::toggle()
{
    const auto status = backend_.effects().setEnabled(effect_, !on_);
    if (status.ok()) {
        on_ = !on_;
        showKnobState();
        repaint();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

void FxView::remove()
{
    const auto status = backend_.effects().remove(effect_);
    if (onStatus) {
        onStatus(status);
    }
    changed();
}

void FxView::showPresets()
{
    juce::PopupMenu menu;
    menu.addItem(1, utf8("Padr\xc3\xa3o"));
    menu.addItem(2, utf8(spec_.presetName));
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxView>(this)](int id) {
        if (safe != nullptr && id > 0) {
            safe->apply(id == 2);
        }
    });
}

void FxView::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, utf8("Voltar ao padr\xc3\xa3o"));
    if (!window_) {
        menu.addItem(2, "Mover para a esquerda");
        menu.addItem(3, "Mover para a direita");
    }
    menu.addItem(4, "Remover efeito");
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxView>(this)](int id) {
        if (safe == nullptr) {
            return;
        }
        if (id == 1) {
            safe->apply(false);
        } else if ((id == 2 || id == 3) && safe->onShift) {
            safe->onShift(id == 2 ? -1 : 1);
        } else if (id == 4) {
            safe->remove();
        }
    });
}

FxView::Areas FxView::areas() const
{
    const auto w = static_cast<float>(getWidth());
    Areas a;
    if (window_) {
        a.header = {0.0f, 0.0f, w, kWindowHeader};
        a.close = {w - 30.0f, 4.0f, 24.0f, 24.0f};
        a.power = {9.0f, 37.0f, 98.0f, 24.0f};
        a.previous = {125.0f, 37.0f, 26.0f, 24.0f};
        a.preset = {157.0f, 37.0f, 208.0f, 24.0f};
        a.next = {371.0f, 37.0f, 26.0f, 24.0f};
        a.menu = {w - 37.0f, 37.0f, 28.0f, 24.0f};
    } else {
        a.header = {0.0f, 0.0f, w, kCardHeader};
        a.power = {4.0f, 3.0f, 20.0f, 21.0f};
        const float nameW = fonts::text(13.0f, 700).getStringWidthFloat(utf8(spec_.title));
        a.preset = {30.0f + nameW + 8.0f, 3.0f, 84.0f, 21.0f};
        a.menu = {w - 26.0f, 3.0f, 22.0f, 21.0f};
        a.openWindow = {w - 52.0f, 3.0f, 22.0f, 21.0f};
    }
    return a;
}

void FxView::paint(juce::Graphics& g)
{
    const auto a = areas();
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(token(window_ ? "superficie" : "visor"));
    g.fillRect(bounds);
    const bool defaults = matches(false);
    const juce::String presetName = defaults || !preset_ ? utf8("Padr\xc3\xa3o") : utf8(spec_.presetName);
    const bool altered = !matches(preset_) && !defaults;
    const auto button = [&g](juce::Rectangle<float> r, const juce::String& text) {
        g.setColour(token("controle"));
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(token("controle-ativo"));
        g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, 1.0f);
        draw::drawText(g, text, r, fonts::text(13.0f, 700), token("texto"), juce::Justification::centred);
    };
    const auto chevron = [&g](juce::Point<float> c, juce::Colour colour) {
        juce::Path path;
        path.startNewSubPath(c.x - 3.0f, c.y - 1.5f);
        path.lineTo(c.x, c.y + 1.5f);
        path.lineTo(c.x + 3.0f, c.y - 1.5f);
        g.setColour(colour);
        g.strokePath(path, juce::PathStrokeType{1.5f});
    };
    const juce::String ellipsis = utf8("\xc2\xb7\xc2\xb7\xc2\xb7");
    g.setColour(token(window_ ? "controle" : "controle-ativo"));
    g.fillRect(a.header);
    if (window_) {
        const auto chipFont = fonts::text(12.0f, 700);
        const float chipW = chipFont.getStringWidthFloat(trackLabel_) + 14.0f;
        const juce::Rectangle<float> chip{9.0f, 6.0f, chipW, 20.0f};
        g.setColour(trackFill_);
        g.fillRect(chip);
        draw::drawText(g, trackLabel_, chip, chipFont, trackInk_, juce::Justification::centred);
        draw::drawText(g, utf8(spec_.title), {chip.getRight() + 9.0f, 0.0f, 300.0f, kWindowHeader}, fonts::title(15.0f),
                       token("texto"), juce::Justification::centredLeft);
        draw::drawText(g, utf8("\xc3\x97"), a.close, fonts::text(18.0f, 700), token("texto"),
                       juce::Justification::centred);

        g.setColour(token(on_ ? "ligado" : "controle"));
        g.fillRoundedRectangle(a.power, 2.0f);
        g.setColour(token(on_ ? "lampada" : "controle-ativo"));
        g.fillRect(a.power.withTop(a.power.getBottom() - 2.0f));
        const auto ink = token(on_ ? "ligado-texto" : "texto");
        g.setColour(ink);
        const juce::Rectangle<float> dot{a.power.getX() + 22.0f, a.power.getCentreY() - 5.0f, 10.0f, 10.0f};
        on_ ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(0.5f), 1.5f);
        draw::drawText(g, on_ ? "Ligado" : "Desligado", a.power.withTrimmedLeft(38.0f), fonts::text(12.0f, 700), ink,
                       juce::Justification::centredLeft);
        g.setColour(token("borda"));
        g.fillRect(116.0f, 39.0f, 1.0f, 20.0f);
        button(a.previous, utf8("\xe2\x80\xb9"));
        button(a.next, utf8("\xe2\x80\xba"));
        button(a.preset, {});
        draw::drawText(g, presetName + (altered ? " (alterado)" : ""), a.preset.withTrimmedLeft(9.0f),
                       fonts::text(12.0f, 700), token("texto"), juce::Justification::centredLeft);
        chevron({a.preset.getRight() - 12.0f, a.preset.getCentreY()}, token("texto"));
        button(a.menu, ellipsis);

        const auto meterIn = meter_.inDb;
        if (spec_.graph == fx::Graph::compressor) {
            const double threshold = valueOf("threshold");
            fxgraph::compressorCurve(g, {9.0f, 67.0f, 204.0f, 204.0f}, threshold, valueOf("ratio"), on_, meterIn, false);
            fxgraph::levelHistory(g, {221.0f, 67.0f, 356.0f, 204.0f}, history_, threshold, on_);
            fxgraph::compressorMeters(g, {585.0f, 67.0f, 126.0f, 204.0f}, meter_, on_);
        }
        else if (spec_.graph == fx::Graph::drive) {
            fxgraph::driveWave(g, {9.0f, 99.0f, 702.0f, 172.0f}, driveType_, valueOf("drive"), on_, false);
        }
        else if (spec_.graph == fx::Graph::file) {
            paintFile(g);
        }
        else if (spec_.graph == fx::Graph::amp) {
            paintAmp(g);
        }
        if (spec_.typeButtons) {
            paintTypes(g);
        }
        if (spec_.figureButtons) {
            paintFigures(g);
        }
        if (spec_.bandButtons) {
            paintBands(g);
        }
        draw::drawText(g,
                       utf8("Arraste para cima ou para baixo. Shift: ajuste fino. Duplo clique: volta ao padr\xc3\xa3o."),
                       {11.0f, bounds.getBottom() - 24.0f, bounds.getWidth() - 22.0f, 20.0f}, fonts::text(11.0f, 400),
                       token("texto-apoio"), juce::Justification::centredLeft);
        g.setColour(token("controle-ativo"));
        g.drawRect(bounds, 1.0f);
        return;
    }

    g.setColour(token(on_ ? "lampada" : "texto-apoio"));
    const juce::Rectangle<float> dot{8.0f, 7.5f, 12.0f, 12.0f};
    on_ ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(0.5f), 1.5f);
    draw::drawText(g, utf8(spec_.title), {30.0f, 0.0f, 200.0f, kCardHeader}, fonts::text(13.0f, 700), token("texto"),
                   juce::Justification::centredLeft);
    const auto presetFont = fonts::text(12.0f, 600);
    const juce::String shown = on_ ? presetName + (altered ? " *" : "") : juce::String{"Desligado"};
    draw::drawText(g, shown, a.preset, presetFont, token("texto"), juce::Justification::centredLeft);
    if (on_) {
        chevron({a.preset.getX() + std::min(presetFont.getStringWidthFloat(shown), 72.0f) + 9.0f, a.preset.getCentreY()},
                token("texto"));
    }
    g.setColour(token("texto"));
    const auto icon = a.openWindow.withSizeKeepingCentre(12.0f, 10.0f);
    g.drawRect(icon, 1.3f);
    g.fillRect(icon.withHeight(3.0f));
    draw::drawText(g, ellipsis, a.menu, fonts::text(13.0f, 700), token("texto"), juce::Justification::centred);

    if (spec_.graph == fx::Graph::compressor) {
        fxgraph::compressorCurve(g, {3.0f, 30.0f, static_cast<float>(kCardGraphW), 195.0f}, valueOf("threshold"),
                                 valueOf("ratio"), on_, meter_.inDb, true);
    }
    if (spec_.graph == fx::Graph::drive) {
        fxgraph::driveWave(g, {3.0f, 30.0f, static_cast<float>(kCardGraphW), 195.0f}, driveType_, valueOf("drive"), on_, true);
    }
    if (spec_.graph == fx::Graph::file) {
        paintFile(g);
    }
    if (spec_.graph == fx::Graph::amp) {
        paintAmp(g);
    }
    if (spec_.meter) {
        const int slot = shownCount(spec_);
        const int columns = (slot + 2) / 2;
        const float x = static_cast<float>(getWidth() - (columns - slot % columns) * (kCellW + 3));
        fxgraph::reductionCell(g, {x, 30.0f + (slot / columns) * (kCellH + 3.0f), static_cast<float>(kCellW),
                                   static_cast<float>(kCellH)},
                               meter_.reductionDb, on_);
    }
    g.setColour(token("controle-ativo"));
    g.drawRect(bounds, 1.0f);
}

void FxView::setType(int type)
{
    const auto status = backend_.effects().setParam(effect_, "type", type, false);
    if (status.ok()) {
        driveType_ = type;
        repaint();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

bool FxView::typeClick(juce::Point<float> p)
{
    for (int i = 0; i < 2; ++i) {
        if (typeButton(i).contains(p)) {
            if (i != driveType_) {
                setType(i);
            }
            return true;
        }
    }
    return false;
}

void FxView::paintTypes(juce::Graphics& g)
{
    for (int i = 0; i < 2; ++i) {
        const auto r = typeButton(i);
        const bool active = driveType_ == i;
        g.setColour(token(active ? (on_ ? "ligado" : "controle-ativo") : "controle"));
        g.fillRoundedRectangle(r, 2.0f);
        if (active) {
            g.setColour(token(on_ ? "lampada" : "texto-apoio"));
            g.fillRect(r.withTop(r.getBottom() - 2.0f));
        }
        draw::drawText(g, utf8(kTypeNames[i]), r, fonts::text(12.0f, 600),
                       token(active && on_ ? "ligado-texto" : "texto"), juce::Justification::centred);
    }
}

int FxView::lengthIndex() const
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        if (std::strcmp(spec_.controls[i].key, "length") == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

double FxView::currentBpm()
{
    const auto tempo = backend_.transport().tempo();
    return tempo.ok() ? tempo.value().value() : 120.0;
}

void FxView::paintFigures(juce::Graphics& g)
{
    const auto lay = figureLayout(figureTop(spec_), getWidth());
    const auto& list = fx::figureList();
    const double bpm = currentBpm();
    const double ms = valueOf("length");
    const int current = fx::figureAt(ms, bpm);
    const auto& ref = list[static_cast<std::size_t>(current >= 0 ? current : fx::nearestFigure(ms, bpm))];
    const auto button = [&g, this](juce::Rectangle<float> r, const juce::String& text, bool active) {
        g.setColour(token(active ? (on_ ? "ligado" : "controle-ativo") : "controle"));
        g.fillRoundedRectangle(r, 2.0f);
        if (active) {
            g.setColour(token(on_ ? "lampada" : "texto-apoio"));
            g.fillRect(r.withTop(r.getBottom() - 2.0f));
        }
        draw::drawText(g, text, r, fonts::text(12.0f, 600), token(active && on_ ? "ligado-texto" : "texto"),
                       juce::Justification::centred);
    };
    button(lay.mode[0], utf8("Figura"), current >= 0);
    button(lay.mode[1], utf8("ms"), current < 0);
    if (current >= 0) {
        const std::string bpmText = fx::decimal(bpm, bpm == std::floor(bpm) ? 0 : 2);
        const std::string equivale =
            fx::format(fx::Unit::ms, static_cast<double>(std::lround(ms))) + " em " + bpmText + " BPM";
        draw::drawText(g, utf8(equivale.c_str()), lay.text, fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredLeft);
        for (int i = 0; i < 6; ++i) {
            button(lay.figs[i], utf8(kFigureBases[i]), fx::figureBase(ref.name) == kFigureBases[i]);
        }
        for (int j = 0; j < 3; ++j) {
            button(lay.vars[j], utf8(kFigureVariationNames[j]), fx::figureVariation(ref.name) == kFigureVariations[j]);
        }
    } else {
        const std::string perto = std::string("Figura mais próxima: ") + ref.name + ", " +
                                  fx::format(fx::Unit::ms, static_cast<double>(std::lround(fx::figureMs(ref, bpm))));
        draw::drawText(g, utf8(perto.c_str()), lay.text, fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredLeft);
        draw::drawText(g, utf8("Tempo livre. Não muda quando você troca o BPM."), lay.livre, fonts::text(12.0f, 400),
                       token("texto-apoio"), juce::Justification::centredLeft);
        button(lay.snap, utf8("Encaixar na figura"), false);
    }
}

bool FxView::figureClick(juce::Point<float> p)
{
    const int index = lengthIndex();
    if (index < 0) {
        return false;
    }
    const auto lay = figureLayout(figureTop(spec_), getWidth());
    const auto& list = fx::figureList();
    const double bpm = currentBpm();
    const double ms = valueOf("length");
    const int current = fx::figureAt(ms, bpm);
    const auto& ref = list[static_cast<std::size_t>(current >= 0 ? current : fx::nearestFigure(ms, bpm))];
    const auto setMs = [this, index](double shown) {
        set(index, shown, false);
        changed();
    };
    if (lay.mode[0].contains(p)) {
        if (current < 0) {
            setMs(static_cast<double>(std::lround(fx::figureMs(ref, bpm))));
        }
        return true;
    }
    if (lay.mode[1].contains(p)) {
        if (current >= 0) {
            setMs(static_cast<double>(std::lround(ms)) + 1.0);  // sai da figura: 1 ms a mais
        }
        return true;
    }
    if (current < 0) {
        if (lay.snap.contains(p)) {
            setMs(static_cast<double>(std::lround(fx::figureMs(ref, bpm))));
            return true;
        }
        return false;
    }
    for (int i = 0; i < 6; ++i) {
        if (lay.figs[i].contains(p)) {
            const int target = fx::figureIndex(kFigureBases[i], fx::figureVariation(ref.name));
            if (target >= 0) {
                setMs(static_cast<double>(std::lround(fx::figureMs(list[static_cast<std::size_t>(target)], bpm))));
            }
            return true;
        }
    }
    for (int j = 0; j < 3; ++j) {
        if (lay.vars[j].contains(p)) {
            const int target = fx::figureIndex(fx::figureBase(ref.name), kFigureVariations[j]);
            if (target >= 0) {
                setMs(static_cast<double>(std::lround(fx::figureMs(list[static_cast<std::size_t>(target)], bpm))));
            }
            return true;
        }
    }
    return false;
}

void FxView::paintBands(juce::Graphics& g)
{
    const int top = figureTop(spec_);
    const auto button = [&g, this](juce::Rectangle<float> r, const juce::String& text, bool active, bool enabled) {
        g.setColour(token(active ? (on_ ? "ligado" : "controle-ativo") : "controle"));
        g.fillRoundedRectangle(r, 2.0f);
        if (active) {
            g.setColour(token(on_ ? "lampada" : "texto-apoio"));
            g.fillRect(r.withTop(r.getBottom() - 2.0f));
        }
        const char* ink = !enabled ? "texto-apoio" : (active && on_ ? "ligado-texto" : "texto");
        draw::drawText(g, text, r, fonts::text(12.0f, 600), token(ink), juce::Justification::centred);
    };
    const auto band = bands_[static_cast<std::size_t>(bandSel_)];
    for (int i = 0; i < fx::kEqBands; ++i) {
        const std::string name = "Banda " + std::to_string(i + 1);
        button(bandCell(top, 0, i), utf8(name.c_str()), i == bandSel_, bands_[static_cast<std::size_t>(i)].on);
    }
    for (int j = 0; j < 6; ++j) {
        button(bandCell(top, 1, j), utf8(fx::eq8TypeName(kBandTypeOrder[j])), band.type == kBandTypeOrder[j], true);
    }
    for (int j = 0; j < 3; ++j) {
        const std::string name = std::to_string(kBandSlopes[j]) + " dB por oitava";
        button(bandCell(top, 2, j), utf8(name.c_str()), band.slope == kBandSlopes[j], fx::eq8IsCut(band.type));
    }
    button(bandCell(top, 2, 3), utf8(band.on ? "Ligada" : "Desligada"), band.on, true);
}

bool FxView::bandClick(juce::Point<float> p)
{
    const int top = figureTop(spec_);
    for (int i = 0; i < fx::kEqBands; ++i) {
        if (bandCell(top, 0, i).contains(p)) {
            bandSel_ = i;
            repaint();
            return true;
        }
    }
    const auto band = bands_[static_cast<std::size_t>(bandSel_)];
    for (int j = 0; j < 6; ++j) {
        if (bandCell(top, 1, j).contains(p)) {
            if (kBandTypeOrder[j] != band.type) {
                setBand(bandSel_, "type", kBandTypeOrder[j]);
            }
            return true;
        }
    }
    for (int j = 0; j < 3; ++j) {
        if (bandCell(top, 2, j).contains(p)) {
            // inclinação só vale nos cortes: fora deles o botão está apagado
            if (fx::eq8IsCut(band.type) && kBandSlopes[j] != band.slope) {
                setBand(bandSel_, "slope", kBandSlopes[j]);
            }
            return true;
        }
    }
    if (bandCell(top, 2, 3).contains(p)) {
        setBand(bandSel_, "on", band.on ? 0 : 1);
        return true;
    }
    return false;
}

void FxView::setBand(int band, const char* suffix, int value)
{
    const auto status = backend_.effects().setParam(effect_, fx::bandKey(band, suffix), value, false);
    if (status.ok()) {
        refresh();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

juce::Rectangle<float> FxView::fileArea() const
{
    if (window_) {
        return {9.0f, 67.0f, 702.0f, 204.0f};
    }
    return {3.0f, 30.0f, static_cast<float>(kCardGraphW), 195.0f};
}

void FxView::paintFile(juce::Graphics& g) const
{
    const auto r = fileArea();
    const bool bad = irState_ == fx::IrState::missing || irState_ == fx::IrState::invalid;
    g.setColour(token("visor"));
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(token(bad ? "aviso" : "controle-ativo"));
    g.drawRoundedRectangle(r.reduced(0.5f), 2.0f, bad ? 2.0f : 1.0f);

    // A área inteira é o botão de escolher: caixa tracejada em cima, título e motivo embaixo.
    const auto box = r.reduced(6.0f).withHeight(52.0f);
    juce::Path frame;
    frame.addRectangle(box);
    juce::Path dashed;
    const float dashes[] = {4.0f, 3.0f};
    juce::PathStrokeType{1.0f}.createDashedStroke(dashed, frame, dashes, 2);
    g.setColour(token(bad ? "aviso" : "controle-ativo"));
    g.fillPath(dashed);

    juce::String button;
    juce::String title;
    juce::String body;
    switch (irState_) {
        case fx::IrState::empty:
            button = utf8("Escolher arquivo .wav");
            title = utf8("Sem arquivo");
            body = utf8("O som passa limpo. Escolha ou solte um .wav aqui.");
            break;
        case fx::IrState::loaded:
            button = juce::File{juce::String::fromUTF8(irPath_.c_str())}.getFileName();
            title = utf8("Carregado");
            body = utf8("Solte outro .wav aqui para trocar.");
            break;
        case fx::IrState::missing:
            button = utf8("Procurar arquivo .wav");
            title = utf8("Arquivo n\xc3\xa3o encontrado");
            body = utf8("O som passa limpo. Os ajustes est\xc3\xa3o guardados.");
            break;
        case fx::IrState::invalid:
            button = utf8("Escolher outro .wav");
            title = utf8("Arquivo inv\xc3\xa1lido");
            body = utf8(irError_.c_str());
            break;
    }
    g.setColour(token("texto"));
    g.setFont(fonts::text(12.0f, 600));
    g.drawFittedText(button, box.toNearestInt(), juce::Justification::centred, 1);

    const auto low = juce::Rectangle<float>{r.getX() + 18.0f, box.getBottom() + 12.0f, r.getWidth() - 36.0f,
                                            r.getBottom() - box.getBottom() - 20.0f};
    g.setColour(token(bad ? "aviso" : "texto"));
    g.setFont(fonts::text(15.0f, 600));
    g.drawFittedText(title, low.withHeight(24.0f).toNearestInt(), juce::Justification::centred, 1);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(12.0f, 400));
    g.drawFittedText(body, low.withTrimmedTop(30.0f).toNearestInt(), juce::Justification::centred, 3);
}

void FxView::chooseFile()
{
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    const auto start = current.getParentDirectory().isDirectory() ? current.getParentDirectory() : juce::File{};
    const bool amp = spec_.graph == fx::Graph::amp;
    chooser_ = std::make_unique<juce::FileChooser>(utf8(amp ? "Escolher modelo do amp" : "Escolher arquivo do gabinete IR"),
                                                   start, amp ? "*.nam" : "*.wav", true);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<FxView>(this)](const juce::FileChooser& chosen) {
                              const auto file = chosen.getResult();
                              if (safe != nullptr && file != juce::File{}) {
                                  safe->setFile(file);
                              }
                          });
}

void FxView::setFile(const juce::File& file)
{
    // Arquivo inválido: o motor recusa e o caminho antigo continua; o erro vai para a barra de status.
    const auto status = backend_.effects().setIr(effect_, file.getFullPathName().toStdString());
    if (status.ok()) {
        refresh();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

const char* FxView::fileExtension() const
{
    return spec_.graph == fx::Graph::amp ? "nam" : (spec_.graph == fx::Graph::file ? "wav" : nullptr);
}

bool FxView::isInterestedInFileDrag(const juce::StringArray& files)
{
    const auto* extension = fileExtension();
    return extension != nullptr && std::any_of(files.begin(), files.end(), [extension](const juce::String& name) {
               return juce::File{name}.hasFileExtension(extension);
           });
}

void FxView::filesDropped(const juce::StringArray& files, int, int)
{
    for (const auto& name : files) {
        const juce::File file{name};
        if (const auto* extension = fileExtension(); extension != nullptr && file.hasFileExtension(extension)) {
            setFile(file);
            return;
        }
    }
}

// Modelo do amp: caixa do arquivo (nome, setas, carregar), resposta do tom e medidor de entrada.
FxView::AmpAreas FxView::ampAreas() const
{
    const auto r = fileArea();
    AmpAreas a;
    a.box = r.withHeight(56.0f);
    a.graph = {r.getX(), a.box.getBottom() + 3.0f, r.getWidth(), r.getHeight() - 56.0f - 33.0f - 6.0f};
    a.meter = r.withTop(r.getBottom() - 33.0f);
    a.name = a.box.withHeight(28.0f);
    const float right = a.box.getRight();
    const float y = a.box.getY() + 30.0f;
    a.previous = {right - 116.0f, y, 22.0f, 22.0f};
    a.next = {right - 91.0f, y, 22.0f, 22.0f};
    a.load = {right - 66.0f, y, 62.0f, 22.0f};
    return a;
}

// Os .nam da mesma pasta do modelo atual, em ordem de nome.
// Pasta de modelos do amp: Documentos/PlayRec DAW/Modelos.
static juce::File ampLibrary()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(nam::kLibraryFolder);
}

// Lista das setas e do menu: a biblioteca inteira (sem modelo, ou modelo dentro dela); fora dela, os .nam da pasta do modelo.
juce::Array<juce::File> FxView::siblingModels() const
{
    juce::Array<juce::File> files;
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    const juce::File library = ampLibrary();
    if (irPath_.empty() || current.isAChildOf(library)) {
        const auto root = library.getFullPathName().toStdString();
        std::vector<nam::ModelItem> items;
        for (const auto& file : library.findChildFiles(juce::File::findFiles, true, "*.nam")) {
            if (const auto item = nam::makeItem(root, file.getFullPathName().toStdString())) {
                items.push_back(*item);
            }
        }
        for (const auto& item : nam::ordered(items)) {
            files.add(juce::File{juce::String::fromUTF8(item.path.c_str())});
        }
    } else if (current.getParentDirectory().isDirectory()) {
        files = current.getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.nam");
        files.sort();
    }
    return files;
}

// Menu dos modelos: com subpastas, cada grupo tem um título; o modelo atual vem marcado.
void FxView::showModelMenu(const juce::Array<juce::File>& files)
{
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    const auto root = ampLibrary().getFullPathName().toStdString();
    const auto groupOf = [&root](const juce::File& file) {
        const auto item = nam::makeItem(root, file.getFullPathName().toStdString());
        return item ? item->group : std::string{};
    };
    bool grouped = false;
    for (const auto& file : files) {
        grouped = grouped || !groupOf(file).empty();
    }
    juce::PopupMenu menu;
    std::string shown;
    for (int i = 0; i < files.size(); ++i) {
        const std::string group = groupOf(files[i]);
        if (grouped && group != shown) {
            if (!group.empty()) {
                menu.addSectionHeader(juce::String::fromUTF8(group.c_str()));
            }
            shown = group;
        }
        menu.addItem(i + 1, files[i].getFileName(), true, files[i] == current);
    }
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxView>(this), files](int id) {
        if (safe != nullptr && id > 0) {
            safe->setFile(files[id - 1]);
        }
    });
}

bool FxView::ampClick(juce::Point<float> p)
{
    const auto a = ampAreas();
    if (irState_ == fx::IrState::empty) {
        if (!a.box.contains(p)) {
            return false;
        }
        if (a.load.contains(p) && !siblingModels().isEmpty()) {  // botão "Lista": a biblioteca
            showModelMenu(siblingModels());
            return true;
        }
        chooseFile();
        return true;
    }
    if (a.load.contains(p)) {
        chooseFile();
        return true;
    }
    const auto files = siblingModels();
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    if (irState_ == fx::IrState::loaded && (a.previous.contains(p) || a.next.contains(p))) {
        if (const int count = files.size(); count > 1) {
            const int step = a.next.contains(p) ? 1 : count - 1;
            setFile(files[(std::max(0, files.indexOf(current)) + step) % count]);
        }
        return true;
    }
    if (a.name.contains(p) && !files.isEmpty()) {
        showModelMenu(files);
        return true;
    }
    return false;
}

void FxView::paintAmp(juce::Graphics& g) const
{
    const auto a = ampAreas();
    const bool empty = irState_ == fx::IrState::empty;
    const bool loaded = irState_ == fx::IrState::loaded;
    const bool bad = !empty && !loaded;
    const auto button = [&g](juce::Rectangle<float> r, const juce::String& text) {
        g.setColour(token("controle"));
        g.fillRoundedRectangle(r, 2.0f);
        draw::drawText(g, text, r, fonts::text(12.0f, 700), token("texto"), juce::Justification::centred);
    };
    // ícone do modelo (um amplificador): caixa com a faixa dos botões em cima
    const auto icon = [&g](float x, float y) {
        g.setColour(token("texto"));
        g.drawRect(juce::Rectangle<float>{x, y, 13.0f, 11.0f}, 1.2f);
        g.fillRect(x, y + 3.0f, 13.0f, 1.0f);
    };

    g.setColour(token(empty ? "visor" : "superficie"));
    g.fillRoundedRectangle(a.box, 2.0f);
    if (empty) {
        juce::Path frame;
        frame.addRectangle(a.box.reduced(0.5f));
        juce::Path dashed;
        const float dashes[] = {4.0f, 3.0f};
        juce::PathStrokeType{1.0f}.createDashedStroke(dashed, frame, dashes, 2);
        g.setColour(token("controle-ativo"));
        g.fillPath(dashed);
        icon(a.box.getX() + 16.0f, a.box.getCentreY() - 5.5f);
        draw::drawText(g, "Carregar .nam", a.box.withTrimmedLeft(37.0f).withTrimmedRight(78.0f), fonts::text(13.0f, 700),
                       token("texto"), juce::Justification::centredLeft);
        button(a.load, "Lista");
    } else {
        if (bad) {
            g.setColour(token("aviso"));
            g.drawRoundedRectangle(a.box.reduced(0.5f), 2.0f, 1.5f);
        }
        icon(a.box.getX() + 10.0f, a.box.getY() + 10.0f);
        draw::drawText(g, juce::File{juce::String::fromUTF8(irPath_.c_str())}.getFileName(),
                       a.name.withTrimmedLeft(31.0f).withTrimmedRight(28.0f), fonts::text(13.0f, 700), token("texto"),
                       juce::Justification::centredLeft);
        juce::Path chevron;
        const juce::Point<float> at{a.name.getRight() - 15.0f, a.name.getCentreY()};
        chevron.startNewSubPath(at.x - 4.0f, at.y - 2.0f);
        chevron.lineTo(at.x, at.y + 2.0f);
        chevron.lineTo(at.x + 4.0f, at.y - 2.0f);
        g.setColour(token("texto"));
        g.strokePath(chevron, juce::PathStrokeType{1.5f});
        const juce::String detail = loaded ? juce::String::fromUTF8(irDetail_.c_str())
                                           : utf8(irState_ == fx::IrState::missing ? "N\xc3\xa3o encontrado" : "Arquivo inv\xc3\xa1lido");
        const float textRight = loaded ? a.previous.getX() : a.load.getX();
        draw::drawText(g, detail, {a.box.getX() + 10.0f, a.load.getY(), textRight - a.box.getX() - 14.0f, a.load.getHeight()},
                       fonts::text(11.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
        if (loaded) {
            button(a.previous, utf8("\xe2\x80\xb9"));
            button(a.next, utf8("\xe2\x80\xba"));
        }
        button(a.load, loaded ? "Carregar" : "Procurar");
    }

    if (loaded) {
        fxgraph::ampResponse(g, a.graph, valueOf("bass"), valueOf("mid"), valueOf("treble"), on_);
    } else {
        g.setColour(token("visor"));
        g.fillRect(a.graph);
        const auto title = empty ? utf8("Sem modelo")
                                 : utf8(irState_ == fx::IrState::missing ? "Modelo n\xc3\xa3o encontrado" : "Modelo inv\xc3\xa1lido");
        const auto body = utf8(empty ? "O som passa limpo. Carregue um .nam ou solte um aqui."
                                     : "O som passa limpo. Os ajustes est\xc3\xa3o guardados.");
        const auto text = a.graph.reduced(14.0f, 0.0f);
        g.setColour(token("texto"));
        g.setFont(fonts::text(14.0f, 700));
        g.drawFittedText(title, text.withTrimmedTop(a.graph.getHeight() * 0.5f - 34.0f).withHeight(22.0f).toNearestInt(),
                         juce::Justification::centred, 1);
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(body, text.withTrimmedTop(a.graph.getHeight() * 0.5f - 8.0f).withHeight(40.0f).toNearestInt(),
                         juce::Justification::centred, 2);
    }
    fxgraph::ampInput(g, a.meter, meter_.inDb, valueOf("gate"));
}

void FxView::resized()
{
    const int count = static_cast<int>(knobs_.size());
    if (count == 0) {
        return;
    }
    if (window_) {
        const int columns = fx::windowColumns(spec_);
        const int width = (kWindowWidth - 18 - kKnobGap * (columns - 1)) / columns;
        const int top = spec_.graph == fx::Graph::none ? kWindowTop : kGraphTop;
        for (int i = 0; i < count; ++i) {
            knobs_[static_cast<std::size_t>(i)]->setBounds(9 + (i % columns) * (width + kKnobGap),
                                                           top + (i / columns) * (kKnobRowH + kKnobGap), width, kKnobRowH);
        }
        return;
    }
    const int shown = shownCount(spec_);
    const int slots = shown + (spec_.meter ? 1 : 0);
    const int columns = (slots + 1) / 2;
    const int left = (spec_.graph == fx::Graph::none ? 0 : kCardGraphW + 3) + 3;  // células logo após o desenho
    for (auto& knob : knobs_) {
        knob->setVisible(false);  // na peça só aparecem os de cardOrder
    }
    for (int slot = 0; slot < shown; ++slot) {
        const auto at = static_cast<std::size_t>(slot);
        const auto index = spec_.cardOrder.empty() ? at : static_cast<std::size_t>(spec_.cardOrder[at]);
        knobs_[index]->setVisible(true);
        knobs_[index]->setBounds(left + (slot % columns) * (kCellW + 3), 30 + (slot / columns) * (kCellH + 3), kCellW,
                                 kCellH);
    }
}

void FxView::mouseDown(const juce::MouseEvent& e)
{
    const auto a = areas();
    const auto p = e.position;
    dragging_ = false;
    if (a.close.contains(p)) {
        if (onClose) {
            onClose();
        }
    } else if (a.power.contains(p)) {
        toggle();
    } else if (a.previous.contains(p) || a.next.contains(p)) {
        apply(!preset_);  // só há dois: padrão e o do efeito
    } else if (a.preset.contains(p)) {
        showPresets();
    } else if (a.menu.contains(p)) {
        showMenu();
    } else if (a.openWindow.contains(p)) {
        if (onOpen) {
            onOpen();
        }
    } else if (window_ && spec_.figureButtons && figureClick(p)) {
        // botão Figura / ms tratado
    } else if (window_ && spec_.typeButtons && typeClick(p)) {
        // botão Overdrive / Distortion tratado
    } else if (window_ && spec_.bandButtons && bandClick(p)) {
        // botão da banda escolhida tratado
    } else if (spec_.graph == fx::Graph::amp && ampClick(p)) {
        // nome, setas ou botão do modelo
    } else if (spec_.graph == fx::Graph::file && fileArea().contains(p)) {
        chooseFile();
    } else if (window_ && a.header.contains(p)) {
        dragging_ = true;
        dragger_.startDraggingComponent(this, e);
    }
}

void FxView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging_) {
        juce::ComponentBoundsConstrainer limits;
        limits.setMinimumOnscreenAmounts(static_cast<int>(kWindowHeader), 100, 40, 100);
        dragger_.dragComponent(this, e, &limits);
    }
}

void FxView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const auto a = areas();
    if (!window_ && a.header.contains(e.position) && !a.power.contains(e.position) && !a.menu.contains(e.position) && onOpen) {
        onOpen();
    }
}

bool FxView::keyPressed(const juce::KeyPress& key)
{
    if (window_ && key == juce::KeyPress::escapeKey && onClose) {
        onClose();
        return true;
    }
    return false;
}
}  // namespace daw::ui
