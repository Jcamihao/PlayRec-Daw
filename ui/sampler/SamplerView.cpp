#include "ui/sampler/SamplerView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
namespace {
using instrument::isBlackKey;
using instrument::noteName;

// na ordem de core::kSfzControls
const fx::Control kKnobs[7] = {
    {"attack", "Ataque", fx::Unit::ms, 1.0, 5000.0, 1.0, 0.0, true, false},
    {"decay", "Queda", fx::Unit::ms, 1.0, 10000.0, 1000.0, 0.0, true, false},
    {"sustain", "Sustenta", fx::Unit::percent, 0.0, 100.0, 100.0, 0.0, false, false},
    {"release", "Soltura", fx::Unit::ms, 1.0, 10000.0, 300.0, 0.0, true, false},
    {"tune", "Afina\xc3\xa7\xc3\xa3o", fx::Unit::semitones, -24.0, 24.0, 0.0, 0.0, false, true},
    {"fine", "Aj. fino", fx::Unit::cents, -100.0, 100.0, 0.0, 0.0, false, true},
    {"volume", "Volume", fx::Unit::db, -40.0, 12.0, 0.0, 0.0, false, true},
};
constexpr int kFine = 5;
constexpr int kBlackWidthPercent = 62;

void cross(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
{
    g.setColour(colour);
    g.drawLine({r.getTopLeft(), r.getBottomRight()}, 1.6f);
    g.drawLine({r.getTopRight(), r.getBottomLeft()}, 1.6f);
}

void pianoIcon(juce::Graphics& g, juce::Point<float> at, juce::Colour colour)
{
    g.setColour(colour);
    g.drawRect(juce::Rectangle<float>{at.x, at.y, 15.0f, 13.0f}, 1.3f);
    for (const float x : {4.0f, 8.5f}) {
        g.fillRect(at.x + x, at.y, 2.5f, 7.5f);
    }
}
}  // namespace

SamplerView::SamplerView(Backend& backend, Id id, bool window)
    : InstrumentView(backend, id, window, kCardWidth, "Sampler SFZ")
{
    for (std::size_t i = 0; i < 7; ++i) {
        knobs_.push_back(makeKnob(kKnobs[i]));
        knobs_[i]->onSet = [this, i](double value, bool continuing) {
            report(backend_.instruments().setValue(id_, kKnobs[i].key, value, continuing));
            refresh();
        };
        knobs_[i]->setVisible(window || static_cast<int>(i) != kFine);
    }
    setSize(preferredWidth(), window ? kWindowHeight : kCardHeight);
    refresh();
}

juce::File SamplerView::file() const
{
    const auto utf8 = info_.sfz.u8string();
    const auto text = juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.data()), static_cast<int>(utf8.size()));
    return text.isEmpty() ? juce::File{} : juce::File{text};
}

juce::Rectangle<float> SamplerView::fileBox() const
{
    return window_ ? juce::Rectangle<float>{8.0f, 68.0f, 884.0f, 48.0f} : juce::Rectangle<float>{3.0f, 30.0f, 236.0f, 56.0f};
}

juce::Rectangle<float> SamplerView::envelopeArea() const
{
    return window_ ? juce::Rectangle<float>{8.0f, 122.0f, 330.0f, 136.0f} : juce::Rectangle<float>{3.0f, 89.0f, 236.0f, 74.0f};
}

juce::Rectangle<float> SamplerView::keyboardBox() const
{
    return window_ ? juce::Rectangle<float>{8.0f, 264.0f, 884.0f, 188.0f} : juce::Rectangle<float>{3.0f, 166.0f, 236.0f, 59.0f};
}

juce::Rectangle<float> SamplerView::keysArea() const
{
    const auto box = keyboardBox();
    return window_ ? juce::Rectangle<float>{box.getX() + 10.0f, box.getY() + 36.0f, box.getWidth() - 20.0f, 142.0f}
                   : juce::Rectangle<float>{box.getX() + 6.0f, box.getY() + 20.0f, box.getWidth() - 12.0f, 35.0f};
}

bool SamplerView::canStep() const { return info_.state == SfzState::ok || info_.state == SfzState::invalid; }

juce::Rectangle<float> SamplerView::removeButton() const
{
    if (!window_ || info_.state == SfzState::empty || info_.state == SfzState::loading) {
        return {};
    }
    return {fileBox().getRight() - 97.0f, fileBox().getY() + 11.0f, 88.0f, 26.0f};
}

juce::Rectangle<float> SamplerView::loadButton() const
{
    const auto box = fileBox();
    if (window_) {
        const float right = removeButton().isEmpty() ? box.getRight() - 9.0f : removeButton().getX() - 11.0f;
        return {right - 72.0f, box.getY() + 11.0f, 72.0f, 26.0f};
    }
    return {box.getRight() - 68.0f, box.getBottom() - 26.0f, 64.0f, 22.0f};
}

juce::Rectangle<float> SamplerView::stepButton(bool next) const
{
    if (!canStep()) {
        return {};
    }
    const auto load = loadButton();
    if (window_) {
        return {load.getX() - (next ? 37.0f : 74.0f), load.getY(), 26.0f, 26.0f};
    }
    return {load.getX() - (next ? 25.0f : 50.0f), load.getY(), 22.0f, 22.0f};
}

juce::Rectangle<float> SamplerView::octaveButton(bool next) const
{
    const auto box = keyboardBox();
    return {box.getRight() - (next ? 36.0f : 70.0f), box.getY() + 6.0f, 26.0f, 22.0f};
}

void SamplerView::layoutBody()
{
    for (int i = 0; i < 7; ++i) {
        auto& knob = *knobs_[static_cast<std::size_t>(i)];
        if (window_) {
            knob.setBounds(346 + i * 78, 122, 72, 136);
        } else if (i != kFine) {
            const int slot = i > kFine ? i - 1 : i;
            knob.setBounds(242 + (slot % 3) * 75, 30 + (slot / 3) * 99, 72, 96);
        }
    }
}

void SamplerView::refreshBody()
{
    for (std::size_t i = 0; i < knobs_.size(); ++i) {
        knobs_[i]->setValue(info_.values[i]);
        knobs_[i]->setOn(info_.enabled);
    }
}

void SamplerView::paintFile(juce::Graphics& g) const
{
    const auto box = fileBox();
    const auto state = info_.state;
    g.setColour(token(state == SfzState::empty && !window_ ? "controle" : "superficie-2"));
    g.fillRoundedRectangle(box, 1.5f);
    if (state == SfzState::empty) {
        if (!window_) {
            paintDashed(g, box, token("texto-apoio"));
            const juce::String label = "Carregar instrumento .sfz";
            const auto font = fonts::text(13.0f, 600);
            const float width = font.getStringWidthFloat(label) + 24.0f;
            const float x = box.getCentreX() - width / 2.0f;
            pianoIcon(g, {x, box.getCentreY() - 6.5f}, token("texto"));
            draw::drawText(g, label, {x + 24.0f, box.getY(), width, box.getHeight()}, font, token("texto"),
                           juce::Justification::centredLeft);
            return;
        }
    }
    const bool warn = state == SfzState::missing || state == SfzState::partial;
    const bool bad = state == SfzState::invalid;
    if (warn || bad) {
        g.setColour(token(warn ? "aviso" : "gravacao"));
        g.drawRoundedRectangle(box.reduced(0.5f), 1.5f, 1.0f);
    }
    const auto size = instrument::memoryText(info_.bytes);
    const auto keys = std::to_string(info_.keys) + " teclas";
    const auto range = instrument::missingRange(info_.zones);
    const auto missing = instrument::missingText(info_.missingSamples);
    juce::String brief, full;
    switch (state) {
        case SfzState::empty: full = "Nenhum arquivo carregado."; break;
        case SfzState::loading:
            brief = info_.bytes > 0 ? utf8(size) : juce::String{"Carregando"};
            full = "Carregando, " + juce::String(info_.progress) + "%";
            break;
        case SfzState::ok:
            brief = utf8(keys + ", " + size);
            full = utf8(keys + ", " + std::to_string(info_.layers) + (info_.layers == 1 ? " camada" : " camadas") + " de for\xc3\xa7" "a, "
                        + size + " na mem\xc3\xb3ria.");
            break;
        case SfzState::partial:
            brief = utf8(missing);
            full = utf8(missing + (range.empty() ? std::string{} : ", " + range) + ". O resto toca.");
            break;
        case SfzState::missing:
            brief = utf8("N\xc3\xa3o encontrado");
            full = utf8("N\xc3\xa3o est\xc3\xa1 mais em ") + file().getParentDirectory().getFullPathName();
            break;
        case SfzState::invalid:
            brief = utf8("N\xc3\xa3o abriu");
            full = utf8("O arquivo n\xc3\xa3o \xc3\xa9 um .sfz que o app consiga ler.");
            break;
    }
    const auto name = state == SfzState::empty ? juce::String{"Sem instrumento"} : file().getFileName();
    const float iconX = box.getX() + (window_ ? 13.0f : 9.0f);
    const float iconY = window_ ? box.getCentreY() - 6.5f : box.getY() + 8.0f;
    if (warn) {
        juce::Path triangle;
        triangle.addTriangle(iconX + 7.0f, iconY, iconX + 14.0f, iconY + 12.0f, iconX, iconY + 12.0f);
        g.setColour(token("aviso"));
        g.strokePath(triangle, juce::PathStrokeType{1.5f});
        g.fillRect(iconX + 6.3f, iconY + 4.5f, 1.4f, 4.0f);
    } else if (bad) {
        g.setColour(token("gravacao"));
        g.drawEllipse(iconX, iconY, 14.0f, 14.0f, 1.6f);
        cross(g, juce::Rectangle<float>{iconX + 4.5f, iconY + 4.5f, 5.0f, 5.0f}, token("gravacao"));
    } else {
        pianoIcon(g, {iconX, iconY}, token("texto"));
    }
    const auto ink = token(info_.enabled ? "texto" : "texto-apoio");
    if (window_) {
        const float x = box.getX() + 40.0f;
        const float right = (canStep() ? stepButton(false).getX() : loadButton().getX()) - 10.0f;
        draw::drawText(g, name, {x, box.getY() + 7.0f, right - x, 17.0f}, fonts::text(14.0f, 600), ink, juce::Justification::centredLeft);
        draw::drawText(g, full, {x, box.getY() + 26.0f, right - x, 15.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredLeft);
    } else {
        draw::drawText(g, name, {box.getX() + 31.0f, box.getY() + 4.0f, box.getWidth() - 35.0f, 22.0f}, fonts::text(13.0f, 600), ink,
                       juce::Justification::centredLeft);
        const float right = (canStep() ? stepButton(false).getX() : loadButton().getX()) - 4.0f;
        draw::drawText(g, brief, {box.getX() + 9.0f, loadButton().getY(), right - box.getX() - 9.0f, 22.0f}, fonts::text(11.0f, 400),
                       token("texto-apoio"), juce::Justification::centredLeft);
    }
    if (canStep()) {
        for (const bool next : {false, true}) {
            paintButton(g, stepButton(next), {});
            paintChevron(g, stepButton(next), next);
        }
    }
    const bool find = state == SfzState::missing || state == SfzState::partial;
    paintButton(g, loadButton(), state == SfzState::loading ? "Cancelar" : find ? "Procurar" : "Carregar", find || bad);
    if (const auto remove = removeButton(); !remove.isEmpty()) {
        paintButton(g, remove, {});
        cross(g, juce::Rectangle<float>{remove.getX() + 11.0f, remove.getCentreY() - 3.5f, 7.0f, 7.0f}, token("texto"));
        draw::drawText(g, "Remover", remove.withTrimmedLeft(22.0f).withTrimmedRight(6.0f), fonts::text(12.0f, 600), token("texto"),
                       juce::Justification::centred);
    }
    if (state == SfzState::loading) {
        const auto bar = box.withTop(box.getBottom() - 3.0f);
        g.setColour(token("visor"));
        g.fillRect(bar);
        g.setColour(token("lampada"));
        g.fillRect(bar.withWidth(bar.getWidth() * static_cast<float>(info_.progress) / 100.0f));
    }
}

void SamplerView::paintEnvelope(juce::Graphics& g) const
{
    const auto area = envelopeArea();
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto label = fonts::text(11.0f, 400);
    draw::drawText(g, "Envelope", {area.getX() + 9.0f, area.getY() + 7.0f, 90.0f, 13.0f}, label, token("texto-apoio"),
                   juce::Justification::centredLeft);
    if (!info_.enabled) {
        draw::drawText(g, "Desligado", {area.getRight() - 90.0f, area.getY() + 7.0f, 81.0f, 13.0f}, fonts::text(11.0f, 600),
                       token("visor-texto"), juce::Justification::centredRight);
    }
    if (info_.state != SfzState::ok && info_.state != SfzState::partial) {
        return;  // o aviso ocupa o lugar da curva
    }
    const auto plot = area.withTrimmedTop(window_ ? 32.0f : 27.0f).withTrimmedBottom(window_ ? 12.0f : 6.0f);
    const auto e = instrument::envelope(info_.values[0], info_.values[1], info_.values[2], info_.values[3]);
    const auto x = [&](double n) { return plot.getX() + static_cast<float>(n) * plot.getWidth(); };
    const auto y = [&](double level) { return plot.getBottom() - static_cast<float>(level) * plot.getHeight(); };
    juce::Path path;
    path.startNewSubPath(x(0.0), y(0.0));
    path.lineTo(x(e.attackEnd), y(1.0));
    path.quadraticTo(x(e.attackEnd + (e.decayEnd - e.attackEnd) * 0.3), y(e.sustain), x(e.decayEnd), y(e.sustain));
    path.lineTo(x(e.holdEnd), y(e.sustain));
    path.quadraticTo(x(e.holdEnd + (e.releaseEnd - e.holdEnd) * 0.3), y(0.0), x(e.releaseEnd), y(0.0));
    path.lineTo(x(1.0), y(0.0));
    auto fill = path;
    fill.closeSubPath();
    const auto colour = token(info_.enabled ? "lampada" : "texto-desabilitado");
    g.setColour(colour.withAlpha(0.2f));
    g.fillPath(fill);
    g.setColour(token("grade-forte"));
    for (const double n : {e.attackEnd, e.decayEnd, e.holdEnd}) {
        g.fillRect(x(n), plot.getY() - 4.0f, 1.0f, plot.getHeight() + 4.0f);
    }
    g.setColour(colour);
    if (info_.enabled) {
        g.strokePath(path, juce::PathStrokeType{2.0f});
        g.setColour(token("texto"));
        for (const auto& point : {juce::Point<float>{x(e.attackEnd), y(1.0)}, juce::Point<float>{x(e.decayEnd), y(e.sustain)},
                                  juce::Point<float>{x(e.holdEnd), y(e.sustain)}}) {
            g.fillEllipse(juce::Rectangle<float>{9.0f, 9.0f}.withCentre(point));
        }
    } else {
        juce::Path dashed;
        const float dashes[] = {4.0f, 3.0f};
        juce::PathStrokeType{2.0f}.createDashedStroke(dashed, path, dashes, 2);
        g.fillPath(dashed);
    }
}

juce::Rectangle<float> SamplerView::keyBounds(int note) const
{
    const auto area = keysArea();
    const int whites = instrument::whiteKeysBefore(firstNote(), lastNote() + 1);
    const float width = area.getWidth() / static_cast<float>(whites);
    const float x = area.getX() + width * static_cast<float>(instrument::whiteKeysBefore(firstNote(), note));
    if (!isBlackKey(note)) {
        return {x, area.getY(), width, area.getHeight()};
    }
    const float black = width * kBlackWidthPercent / 100.0f;
    return {x - black / 2.0f, area.getY(), black, area.getHeight() * 0.62f};
}

int SamplerView::keyUnder(juce::Point<float> p) const
{
    for (const bool black : {true, false}) {
        for (int note = firstNote(); note <= lastNote(); ++note) {
            if (isBlackKey(note) == black && keyBounds(note).contains(p)) {
                return note;
            }
        }
    }
    return -1;
}

void SamplerView::paintKeyboard(juce::Graphics& g) const
{
    const auto box = keyboardBox();
    g.setColour(token("visor"));
    g.fillRect(box);
    juce::String names;
    for (int note = 0; note < 128; ++note) {
        if (playing_[static_cast<std::size_t>(note)]) {
            names << (names.isEmpty() ? "" : window_ ? " " : "  ") << juce::String(noteName(note));
        }
    }
    const bool ready = info_.enabled && (info_.state == SfzState::ok || info_.state == SfzState::partial);
    const float top = box.getY() + (window_ ? 7.0f : 4.0f);
    const float labelX = box.getX() + (window_ ? 10.0f : 7.0f);
    const auto label = names.isEmpty() ? juce::String{window_ && !ready ? "" : utf8("Em sil\xc3\xaancio")} : juce::String{"Tocando"};
    const auto labelFont = fonts::text(window_ ? 12.0f : 11.0f, 400);
    draw::drawText(g, label, {labelX, top, 110.0f, window_ ? 20.0f : 13.0f}, labelFont, token("texto-apoio"),
                   juce::Justification::centredLeft);
    const float namesX = labelX + labelFont.getStringWidthFloat(label) + 8.0f;
    draw::drawText(g, names, window_ ? juce::Rectangle<float>{namesX, top, 400.0f, 20.0f}
                                     : juce::Rectangle<float>{box.getX(), top, box.getWidth() - 7.0f, 13.0f},
                   fonts::text(window_ ? 14.0f : 11.0f, 600), token("visor-texto"),
                   window_ ? juce::Justification::centredLeft : juce::Justification::centredRight);
    if (window_) {
        draw::drawText(g, utf8("Oitavas " + noteName(firstNote()) + " a " + noteName(lastNote())),
                       {octaveButton(false).getX() - 170.0f, top, 160.0f, 20.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centredRight);
        for (const bool next : {false, true}) {
            paintButton(g, octaveButton(next), {});
            paintChevron(g, octaveButton(next), next);
        }
    }
    const bool loading = info_.state == SfzState::loading;
    for (const bool black : {false, true}) {
        for (int note = firstNote(); note <= lastNote(); ++note) {
            if (isBlackKey(note) != black) {
                continue;
            }
            const auto r = keyBounds(note);
            const auto zone = info_.zones[static_cast<std::size_t>(note)];
            const bool down = playing_[static_cast<std::size_t>(note)];
            const bool outside = (info_.state == SfzState::ok || info_.state == SfzState::partial) && zone == KeyZone::outside;
            auto colour = black ? token("tecla-preta") : token("tecla-branca");
            if (loading || !info_.enabled || info_.state == SfzState::empty || info_.state == SfzState::missing
                || info_.state == SfzState::invalid || outside) {
                colour = token(black ? "controle" : "texto-apoio");
            }
            if (down) {
                colour = token("lampada");
            }
            g.setColour(colour);
            g.fillRect(r.reduced(0.5f, 0.0f));
            const auto foot = juce::Rectangle<float>{r.getX(), r.getBottom() - (window_ ? 34.0f : 11.0f), r.getWidth(), window_ ? 20.0f : 10.0f};
            if (down) {
                const float d = window_ ? 9.0f : 4.0f;
                g.setColour(token("visor"));
                g.fillEllipse(juce::Rectangle<float>{d, d}.withCentre(foot.getCentre()));
            } else if (zone == KeyZone::missingSample && info_.state == SfzState::partial) {
                const float d = window_ ? 8.0f : 3.5f;
                cross(g, juce::Rectangle<float>{d, d}.withCentre(foot.getCentre()), token("aviso"));
            }
            if (window_ && note % 12 == 0) {
                draw::drawText(g, noteName(note), {r.getX(), r.getBottom() - 17.0f, r.getWidth(), 14.0f}, fonts::text(11.0f, 600),
                               token("visor"), juce::Justification::centred);
            }
        }
    }
}

void SamplerView::paintBody(juce::Graphics& g)
{
    paintFile(g);
    paintEnvelope(g);
    paintKeyboard(g);
    const char* title = nullptr;
    const char* body = "";
    juce::String progress;
    switch (info_.state) {
        case SfzState::empty: title = "Sem instrumento"; body = "A faixa fica em sil\xc3\xaancio. Carregue um arquivo .sfz."; break;
        case SfzState::loading:
            progress = "Carregando, " + juce::String(info_.progress) + "%";
            title = "";
            body = "A faixa toca quando terminar.";
            break;
        case SfzState::missing:
            title = "Arquivo n\xc3\xa3o encontrado";
            body = "A faixa fica em sil\xc3\xaancio. Notas e ajustes est\xc3\xa3o guardados.";
            break;
        case SfzState::invalid: title = "Arquivo inv\xc3\xa1lido"; body = "O app n\xc3\xa3o conseguiu ler este .sfz."; break;
        default: break;
    }
    if (title == nullptr) {
        return;
    }
    // aviso por cima do envelope
    const auto area = envelopeArea().withTrimmedTop(22.0f);
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto middle = area.reduced(8.0f, 0.0f);
    draw::drawText(g, progress.isNotEmpty() ? progress : utf8(title), middle.withHeight(window_ ? 40.0f : 18.0f).withTrimmedTop(window_ ? 20.0f : 0.0f),
                   fonts::text(window_ ? 14.0f : 12.0f, 600), token("texto"), juce::Justification::centred);
    g.setColour(token("texto-apoio"));
    g.setFont(fonts::text(window_ ? 12.0f : 11.0f, 400));
    g.drawFittedText(utf8(body), middle.withTrimmedTop(window_ ? 48.0f : 19.0f).withHeight(window_ ? 40.0f : 30.0f).toNearestInt(),
                     juce::Justification::centredTop, 2);
}

bool SamplerView::bodyMouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position;
    const auto state = info_.state;
    if (state == SfzState::empty && !window_ && fileBox().contains(p)) {
        chooseFile();
        return true;
    }
    if (loadButton().contains(p)) {
        if (state == SfzState::loading) {
            report(backend_.instruments().cancelLoad(id_));
            changed();
        } else {
            chooseFile();
        }
        return true;
    }
    if (removeButton().contains(p)) {
        report(backend_.instruments().setSfz(id_, {}));
        changed();
        return true;
    }
    for (const bool next : {false, true}) {
        if (stepButton(next).contains(p)) {
            step(next ? 1 : -1);
            return true;
        }
    }
    if (window_) {
        for (const bool next : {false, true}) {
            if (octaveButton(next).contains(p)) {
                octave_ = juce::jlimit(1, 4, octave_ + (next ? 1 : -1));  // de C1 até C4..C8
                repaint();
                return true;
            }
        }
        if (const int note = keyUnder(p); note >= 0) {  // na cadeia o teclado só mostra
            pressed_ = note;
            backend_.instruments().preview(id_, note, true);
            return true;
        }
    }
    return false;
}

void SamplerView::bodyMouseUp()
{
    if (pressed_ >= 0) {
        backend_.instruments().preview(id_, pressed_, false);
        pressed_ = -1;
    }
}

bool SamplerView::acceptsFile(const juce::File& dropped) const { return dropped.hasFileExtension("sfz"); }

void SamplerView::dropFile(const juce::File& dropped, juce::Point<int>) { load(dropped); }

void SamplerView::load(const juce::File& chosen)
{
    const auto text = chosen.getFullPathName().toStdString();
    report(backend_.instruments().setSfz(id_, std::filesystem::path{std::u8string(text.begin(), text.end())}));
    changed();
}

// As setas passam pelos .sfz da mesma pasta, em ordem de nome, dando a volta.
void SamplerView::step(int delta)
{
    auto files = file().getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.sfz");
    files.sort();
    if (files.isEmpty()) {
        return;
    }
    const int at = files.indexOf(file());
    load(files[(at + delta + files.size()) % files.size()]);
}

void SamplerView::chooseFile()
{
    const auto current = file().getParentDirectory();
    chooser_ = std::make_unique<juce::FileChooser>("Carregar instrumento .sfz",
                                                   current.isDirectory() ? current : juce::File{}, "*.sfz", true);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<SamplerView>(this)](const juce::FileChooser& picked) {
                              const auto result = picked.getResult();
                              if (safe != nullptr && result != juce::File{}) {
                                  safe->load(result);
                              }
                          });
}

juce::String SamplerView::footerText() const
{
    return utf8("Clique numa tecla para ouvir. Arraste os bot\xc3\xb5" "es para cima ou para baixo.");
}

juce::String SamplerView::footerSide() const { return utf8("C4 \xc3\xa9 a nota 60."); }
}  // namespace daw::ui
