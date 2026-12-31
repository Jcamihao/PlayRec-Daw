#include "ui/drum/DrumView.h"

#include "engine/Backend.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

namespace daw::ui {
namespace {
using instrument::noteName;

const fx::Control kKnobs[3] = {
    {"volume", "Volume", fx::Unit::db, -40.0, 12.0, 0.0, 0.0, false, true},
    {"pan", "Pan", fx::Unit::pan, -50.0, 50.0, 0.0, 0.0, false, true},
    {"tune", "Tom", fx::Unit::semitones, -24.0, 24.0, 0.0, 0.0, false, true},
};

juce::String sampleName(const PadInfo& pad)
{
    const auto utf8 = pad.file.u8string();
    const auto text = juce::String::fromUTF8(reinterpret_cast<const char*>(utf8.data()), static_cast<int>(utf8.size()));
    return juce::File::createFileWithoutCheckingPath(text).getFileName();
}

juce::String padTitle(int pad) { return "Pad " + juce::String(pad + 1) + ", " + juce::String(noteName(kDrumBaseNote + pad)); }

void speaker(juce::Graphics& g, juce::Point<float> at, juce::Colour colour)
{
    juce::Path p;
    p.startNewSubPath(at.x, at.y + 4.0f);
    p.lineTo(at.x + 2.0f, at.y + 4.0f);
    p.lineTo(at.x + 5.0f, at.y + 1.0f);
    p.lineTo(at.x + 5.0f, at.y + 10.0f);
    p.lineTo(at.x + 2.0f, at.y + 7.0f);
    p.lineTo(at.x, at.y + 7.0f);
    p.closeSubPath();
    p.startNewSubPath(at.x + 8.0f, at.y + 4.0f);
    p.lineTo(at.x + 11.5f, at.y + 8.0f);
    p.startNewSubPath(at.x + 11.5f, at.y + 4.0f);
    p.lineTo(at.x + 8.0f, at.y + 8.0f);
    g.setColour(colour);
    g.strokePath(p, juce::PathStrokeType{1.4f});
}
}  // namespace

DrumView::DrumView(Backend& backend, Id id, bool window)
    : InstrumentView(backend, id, window, kCardWidth, "Drum rack")
{
    for (std::size_t i = 0; i < knobs_.size(); ++i) {
        knobs_[i] = makeKnob(kKnobs[i]);
        knobs_[i]->onSet = [this, i](double value, bool continuing) {
            report(backend_.instruments().setPad(id_, selected_, kKnobs[i].key, value, continuing));
        };
    }
    setSize(preferredWidth(), window ? kWindowHeight : kCardHeight);
    refresh();
    // abre no pad com aviso; sem aviso, no primeiro com sample
    const auto first = [this](auto matches) {
        const auto found = std::find_if(info_.pads.begin(), info_.pads.end(), matches);
        return found == info_.pads.end() ? -1 : static_cast<int>(found - info_.pads.begin());
    };
    const int missing = first([](const PadInfo& p) { return p.missing; });
    const int filled = first([](const PadInfo& p) { return !p.file.empty(); });
    if (missing >= 0 || filled >= 0) {
        select(missing >= 0 ? missing : filled);
    }
}

void DrumView::select(int pad)
{
    selected_ = juce::jlimit(0, kDrumPads - 1, pad);
    refreshBody();
    repaint();
}

juce::Rectangle<float> DrumView::padArea(int pad) const
{
    const int column = pad % 4;
    const int row = 3 - pad / 4;
    return window_ ? juce::Rectangle<float>{8.0f + column * 132.0f, 68.0f + row * 97.0f, 126.0f, 91.0f}
                   : juce::Rectangle<float>{3.0f + column * 75.0f, 30.0f + row * 49.0f, 72.0f, 46.0f};
}

int DrumView::padUnder(juce::Point<float> p) const
{
    for (int pad = 0; pad < kDrumPads; ++pad) {
        if (padArea(pad).contains(p)) {
            return pad;
        }
    }
    return -1;
}

juce::Rectangle<float> DrumView::sampleBox() const
{
    return window_ ? juce::Rectangle<float>{537.0f, 68.0f, 354.0f, 48.0f} : juce::Rectangle<float>{303.0f, 30.0f, 222.0f, 56.0f};
}

juce::Rectangle<float> DrumView::waveArea() const
{
    return window_ ? juce::Rectangle<float>{537.0f, 122.0f, 354.0f, 218.0f} : juce::Rectangle<float>{303.0f, 89.0f, 222.0f, 36.0f};
}

juce::Rectangle<float> DrumView::muteButton() const
{
    if (window_) {
        return {waveArea().getRight() - 78.0f, waveArea().getY() + 6.0f, 72.0f, 26.0f};
    }
    return {sampleBox().getRight() - 126.0f, sampleBox().getBottom() - 26.0f, 45.0f, 22.0f};
}

juce::Rectangle<float> DrumView::swapButton() const
{
    const auto box = sampleBox();
    if (window_) {
        const bool empty = chosen().file.empty();
        const float width = empty ? 112.0f : chosen().missing ? 76.0f : 58.0f;
        const float right = empty ? box.getRight() - 9.0f : emptyButton().getX() - 11.0f;
        return {right - width, box.getY() + 11.0f, width, 26.0f};
    }
    const float width = chosen().missing ? 56.0f : 48.0f;
    return {emptyButton().getX() - 3.0f - width, box.getBottom() - 26.0f, width, 22.0f};
}

juce::Rectangle<float> DrumView::emptyButton() const
{
    const auto box = sampleBox();
    return window_ ? juce::Rectangle<float>{box.getRight() - 9.0f - 87.0f, box.getY() + 11.0f, 87.0f, 26.0f}
                   : juce::Rectangle<float>{box.getRight() - 26.0f, box.getBottom() - 26.0f, 22.0f, 22.0f};
}

void DrumView::layoutBody()
{
    for (int i = 0; i < 3; ++i) {
        const auto k = static_cast<std::size_t>(i);
        if (window_) {
            knobs_[k]->setBounds(537 + i * 120, 346, 114, 106);
        } else {
            knobs_[k]->setBounds(303 + i * 75, 128, 72, 96);
        }
    }
}

void DrumView::refreshBody()
{
    const auto& pad = chosen();
    const bool usable = !pad.file.empty();
    const double values[3] = {pad.volume, pad.pan, pad.tune};
    for (std::size_t i = 0; i < knobs_.size(); ++i) {
        knobs_[i]->setValue(usable ? values[i] : kKnobs[i].def);
        knobs_[i]->setOn(info_.enabled);
        knobs_[i]->setDead(!usable);
    }
    if (selected_ != wavePad_ || pad.revision != waveRevision_) {
        wavePad_ = selected_;
        waveRevision_ = pad.revision;
        wave_ = backend_.instruments().padWave(id_, selected_, window_ ? 177 : 108);
        if (wave_.empty() && usable && !pad.missing) {
            wavePad_ = -1;  // ainda carregando: tenta no próximo tique
        }
    }
}

void DrumView::paintPad(juce::Graphics& g, int pad) const
{
    const auto& info = info_.pads[static_cast<std::size_t>(pad)];
    const auto r = padArea(pad);
    const bool empty = info.file.empty();
    const bool target = pad == target_;
    const bool missing = !empty && info.missing;
    const bool playing = !empty && !info.mute && !missing && playing_[static_cast<std::size_t>(kDrumBaseNote + pad)];
    const bool dim = empty || info.mute || !info_.enabled;
    g.setColour(token(target ? "controle-ativo" : missing ? "aviso-fundo" : playing ? "lampada" : dim ? "campo" : "controle"));
    g.fillRoundedRectangle(r, 2.0f);
    const auto ink = token(target ? "texto" : playing ? "visor" : dim ? "texto-apoio" : "texto");
    if (target) {
        paintDashed(g, r, token("selecao"), 2.0f);
    } else if (pad == selected_) {
        g.setColour(token("selecao"));
        g.drawRoundedRectangle(r.reduced(1.0f), 2.0f, 2.0f);
    } else if (empty) {
        paintDashed(g, r, token("controle-ativo"));
    }
    auto inner = r.reduced(window_ ? 10.0f : 6.0f, window_ ? 8.0f : 5.0f);
    const auto nameFont = fonts::text(window_ ? 13.0f : 11.0f, 600);
    const juce::String name = target ? juce::String{"Soltar aqui"}
                              : empty ? juce::String{"Vazio"}
                                      : sampleName(info).upToLastOccurrenceOf(".", false, false);
    const float lineH = window_ ? 16.0f : 12.0f;
    // nome em até duas linhas, quebrando depois de "_" como no design
    juce::String first = name, second;
    if (nameFont.getStringWidthFloat(name) > inner.getWidth()) {
        int cut = 0;
        for (int i = 0; i < name.length(); ++i) {
            if ((name[i] == '_' || name[i] == ' ' || name[i] == '-')
                && nameFont.getStringWidthFloat(name.substring(0, i + 1)) <= inner.getWidth()) {
                cut = i + 1;
            }
        }
        if (cut > 0) {
            first = name.substring(0, cut);
            second = name.substring(cut);
        }
    }
    draw::drawText(g, first, inner.withHeight(lineH), nameFont, ink, juce::Justification::centredLeft);
    if (second.isNotEmpty()) {
        draw::drawText(g, second, inner.withHeight(lineH).translated(0.0f, lineH), nameFont, ink, juce::Justification::centredLeft);
    }
    const auto foot = inner.removeFromBottom(window_ ? 13.0f : 11.0f);
    draw::drawText(g, noteName(kDrumBaseNote + pad), foot, fonts::text(11.0f, 500), ink, juce::Justification::centredLeft);
    if (missing && !target) {
        juce::Path warn;
        const juce::Rectangle<float> box{foot.getRight() - 12.0f, foot.getCentreY() - 6.0f, 12.0f, 11.0f};
        warn.addTriangle(box.getCentreX(), box.getY(), box.getRight(), box.getBottom(), box.getX(), box.getBottom());
        warn.startNewSubPath(box.getCentreX(), box.getY() + 4.0f);
        warn.lineTo(box.getCentreX(), box.getY() + 7.5f);
        g.setColour(token("aviso"));
        g.strokePath(warn, juce::PathStrokeType{1.4f});
    } else if (playing) {
        const float heights[5] = {2.0f, 6.0f, 10.0f, 5.0f, 2.0f};
        g.setColour(ink);
        for (int i = 0; i < 5; ++i) {
            g.fillRect(foot.getRight() - 12.0f + i * 2.6f, foot.getCentreY() - heights[i] / 2.0f, 1.5f, heights[i]);
        }
    } else if (!empty && info.mute && !target) {
        if (window_) {
            draw::drawText(g, "Mudo", foot, fonts::text(11.0f, 500), ink, juce::Justification::centredRight);
            speaker(g, {foot.getRight() - 46.0f, foot.getY() + 1.0f}, ink);
        } else {
            speaker(g, {foot.getRight() - 12.0f, foot.getY()}, ink);
        }
    }
}

void DrumView::paintSample(juce::Graphics& g) const
{
    const auto box = sampleBox();
    const auto& pad = chosen();
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(box, 1.5f);
    if (pad.file.empty()) {
        if (window_) {
            draw::drawText(g, "Pad vazio", {box.getX() + 13.0f, box.getY() + 7.0f, 180.0f, 17.0f}, fonts::text(14.0f, 600),
                           token("texto"), juce::Justification::centredLeft);
            draw::drawText(g, padTitle(selected_), {box.getX() + 13.0f, box.getY() + 26.0f, 180.0f, 15.0f}, fonts::text(12.0f, 400),
                           token("texto-apoio"), juce::Justification::centredLeft);
            paintButton(g, swapButton(), "Escolher sample");
        } else {
            g.setColour(token("controle"));
            g.fillRoundedRectangle(box, 1.5f);
            paintDashed(g, box, token("texto-apoio"));
            draw::drawText(g, "Escolher sample", box.withTrimmedTop(11.0f).withHeight(18.0f), fonts::text(13.0f, 600), token("texto"),
                           juce::Justification::centred);
            draw::drawText(g, padTitle(selected_) + ", vazio", box.withTrimmedTop(31.0f).withHeight(14.0f), fonts::text(11.0f, 400),
                           token("texto-apoio"), juce::Justification::centred);
        }
        return;
    }
    if (window_) {
        const float right = swapButton().getX() - 8.0f;
        const float x = box.getX() + 13.0f;
        draw::drawText(g, sampleName(pad), {x, box.getY() + 7.0f, right - x, 17.0f}, fonts::text(14.0f, 600), token("texto"),
                       juce::Justification::centredLeft);
        draw::drawText(g, padTitle(selected_), {x, box.getY() + 26.0f, right - x, 15.0f}, fonts::text(12.0f, 400),
                       token("texto-apoio"), juce::Justification::centredLeft);
    } else {
        draw::drawText(g, sampleName(pad), {box.getX() + 9.0f, box.getY() + 4.0f, box.getWidth() - 13.0f, 22.0f},
                       fonts::text(13.0f, 600), token("texto"), juce::Justification::centredLeft);
        draw::drawText(g, pad.missing ? juce::String{"Ausente"} : padTitle(selected_),
                       {box.getX() + 9.0f, box.getBottom() - 26.0f, muteButton().getX() - box.getX() - 11.0f, 22.0f},
                       fonts::text(11.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    }
    paintButton(g, swapButton(), pad.missing ? "Procurar" : "Trocar", pad.missing);
    const auto remove = emptyButton();
    paintButton(g, remove, {});
    const auto cross = (window_ ? remove.withWidth(27.0f) : remove).withSizeKeepingCentre(7.0f, 7.0f);
    g.setColour(token("texto"));
    g.drawLine({cross.getTopLeft(), cross.getBottomRight()}, 1.6f);
    g.drawLine({cross.getTopRight(), cross.getBottomLeft()}, 1.6f);
    if (window_) {
        draw::drawText(g, "Esvaziar", remove.withTrimmedLeft(22.0f).withTrimmedRight(6.0f), fonts::text(12.0f, 600),
                       token("texto"), juce::Justification::centred);
    }
}

void DrumView::paintWave(juce::Graphics& g) const
{
    const auto area = waveArea();
    const auto& pad = chosen();
    g.setColour(token("visor"));
    g.fillRect(area);
    const auto message = [&](const char* title, const char* body) {
        const auto middle = area.withSizeKeepingCentre(area.getWidth() - 20.0f, 40.0f);
        draw::drawText(g, utf8(title), middle.withHeight(18.0f), fonts::text(14.0f, 600), token("texto"), juce::Justification::centred);
        draw::drawText(g, utf8(body), middle.withTrimmedTop(23.0f), fonts::text(12.0f, 400), token("texto-apoio"),
                       juce::Justification::centred);
    };
    if (pad.file.empty()) {
        if (window_) {
            message("Sem sample", "Arraste um arquivo para o pad.");
        }
        return;
    }
    if (pad.missing) {
        if (window_) {
            message("Arquivo n\xc3\xa3o encontrado", "O pad fica em sil\xc3\xaancio. Os ajustes est\xc3\xa3o guardados.");
        } else {
            draw::drawText(g, utf8("Arquivo n\xc3\xa3o encontrado"), area, fonts::text(11.0f, 600), token("texto"),
                           juce::Justification::centred);
        }
        return;
    }
    if (window_) {
        g.setColour(token("grade-forte"));
        g.fillRect(area.getX(), area.getCentreY(), area.getWidth(), 1.0f);
    }
    if (wave_.empty()) {
        return;
    }
    // subir o tom encurta o som: a onda ocupa 1/razão da largura
    const double ratio = std::pow(2.0, pad.tune / 12.0);
    const auto inner = area.reduced(window_ ? 0.0f : 3.0f, window_ ? 8.0f : 3.0f);
    const float width = static_cast<float>(inner.getWidth() / std::max(1.0, ratio));
    const float step = width / static_cast<float>(wave_.size());
    juce::Path path;
    const float middle = inner.getCentreY();
    const float half = inner.getHeight() * 0.5f;
    path.startNewSubPath(inner.getX(), middle);
    for (std::size_t i = 0; i < wave_.size(); ++i) {
        path.lineTo(inner.getX() + static_cast<float>(i) * step, middle - std::max(0.01f, wave_[i]) * half);
    }
    for (std::size_t i = wave_.size(); i-- > 0;) {
        path.lineTo(inner.getX() + static_cast<float>(i) * step, middle + std::max(0.01f, wave_[i]) * half);
    }
    path.closeSubPath();
    g.setColour(token(pad.mute || !info_.enabled ? "texto-desabilitado" : "lampada"));
    g.fillPath(path);
}

void DrumView::paintBody(juce::Graphics& g)
{
    for (int pad = 0; pad < kDrumPads; ++pad) {
        paintPad(g, pad);
    }
    paintSample(g);
    paintWave(g);
    const auto& pad = chosen();
    if (!pad.file.empty()) {
        const auto mute = muteButton();
        g.setColour(token(pad.mute ? "ligado" : "controle"));
        g.fillRoundedRectangle(mute, 1.5f);
        if (pad.mute) {
            g.setColour(token("lampada"));
            g.fillRect(mute.withTop(mute.getBottom() - 2.0f));
        }
        const auto ink = token(pad.mute ? "ligado-texto" : "texto");
        if (window_) {
            speaker(g, {mute.getX() + 11.0f, mute.getCentreY() - 6.0f}, ink);
        }
        draw::drawText(g, "Mudo", window_ ? mute.withTrimmedLeft(24.0f) : mute, fonts::text(12.0f, 600), ink,
                       juce::Justification::centred);
    }
}

bool DrumView::bodyMouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position;
    if (const int pad = padUnder(p); pad >= 0) {
        select(pad);
        if (!e.mods.isPopupMenu()) {
            pressed_ = kDrumBaseNote + pad;
            backend_.instruments().preview(id_, pressed_, true);
        }
        return true;
    }
    const auto& pad = chosen();
    if (pad.file.empty()) {
        if ((window_ ? swapButton() : sampleBox()).contains(p)) {
            chooseFile();
            return true;
        }
        return sampleBox().contains(p);
    }
    if (muteButton().contains(p)) {
        report(backend_.instruments().setPad(id_, selected_, "mute", pad.mute ? 0.0 : 1.0));
        changed();
        return true;
    }
    if (swapButton().contains(p)) {
        chooseFile();
        return true;
    }
    if (emptyButton().contains(p)) {
        report(backend_.instruments().setPadSample(id_, selected_, {}));
        changed();
        return true;
    }
    return false;
}

void DrumView::bodyMouseUp()
{
    if (pressed_ >= 0) {
        backend_.instruments().preview(id_, pressed_, false);
        pressed_ = -1;
    }
}

bool DrumView::acceptsFile(const juce::File& file) const { return file.hasFileExtension("wav;aif;aiff;flac;ogg"); }

void DrumView::dragOver(juce::Point<int> at)
{
    const int target = padUnder(at.toFloat());
    if (target != target_) {
        target_ = target;
        repaint();
    }
}

void DrumView::dragEnd()
{
    target_ = -1;
    repaint();
}

void DrumView::dropFile(const juce::File& file, juce::Point<int> at)
{
    const int pad = padUnder(at.toFloat());
    setSample(pad >= 0 ? pad : selected_, file);
}

void DrumView::setSample(int pad, const juce::File& file)
{
    const auto text = file.getFullPathName().toStdString();
    const auto status = backend_.instruments().setPadSample(id_, pad, std::filesystem::path{std::u8string(text.begin(), text.end())});
    report(status);
    if (status.ok()) {
        select(pad);
        changed();
    }
}

void DrumView::chooseFile()
{
    chooser_ = std::make_unique<juce::FileChooser>("Escolher sample", juce::File{}, "*.wav;*.aif;*.aiff;*.flac;*.ogg", true);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<DrumView>(this), pad = selected_](const juce::FileChooser& chosen) {
                              const auto file = chosen.getResult();
                              if (safe != nullptr && file != juce::File{}) {
                                  safe->setSample(pad, file);
                              }
                          });
}

juce::String DrumView::footerText() const
{
    return "Clique toca e escolhe o pad. Arraste um sample para um pad para trocar.";
}

juce::String DrumView::footerSide() const
{
    const auto count = std::count_if(info_.pads.begin(), info_.pads.end(), [](const PadInfo& p) { return !p.file.empty(); });
    return juce::String(static_cast<int>(count)) + " de 16 pads";
}
}  // namespace daw::ui
