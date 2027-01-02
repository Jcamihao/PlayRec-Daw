#include "ui/footer/FooterBar.h"

#include "engine/Backend.h"
#include "ui/footer/FooterModel.h"
#include "ui/mixer/MixerRows.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"
#include "ui/timeline/TimelineView.h"

#include <algorithm>

namespace daw::ui {
using draw::drawText;

namespace {
constexpr float kGap = 8.0f;
constexpr float kRowH = 22.0f;
constexpr int kWide = 1440;  // abaixo disso somem as miniaturas e o nome da placa
}  // namespace

FooterBar::FooterBar(Backend& backend, TimelineView& timeline) : backend_(backend), timeline_(timeline) {}

void FooterBar::refresh(const Panel& panel)
{
    panel_ = panel;
    device_ = demoDevice_.isNotEmpty() ? demoDevice_ : juce::String::fromUTF8(backend_.devices().status().input.c_str());
    readSelection();
    repaint();
}

void FooterBar::setJob(const juce::String& label, int percent)
{
    if (label != jobLabel_ || percent != jobPercent_) {
        jobLabel_ = label;
        jobPercent_ = percent;
        repaint();
    }
}

void FooterBar::readSelection()
{
    title_ = "Nada selecionado";
    fields_.clear();
    minis_.clear();
    clip_ = {};
    trackTint_.reset();
    trackNumber_.clear();
    trackName_ = "Sem faixa";

    const auto tracks = backend_.tracks().list();
    const auto clips = backend_.clips().list();
    if (!tracks.ok() || !clips.ok() || tracks.value().empty()) {
        return;
    }
    const ClipInfo* clip = nullptr;
    for (const auto& info : clips.value()) {
        if (timeline_.selectedClip() && info.id == *timeline_.selectedClip()) {
            clip = &info;
        }
    }
    const auto wanted = clip != nullptr ? std::optional<Id>{clip->track} : timeline_.selectedRow();
    const TrackInfo* track = nullptr;
    int number = 0;
    int trackNumber = 0;
    for (const auto& info : tracks.value()) {
        if (info.kind != TrackKind::group) {
            ++number;
        }
        if (wanted && info.id == *wanted) {
            track = &info;
            trackNumber = info.kind == TrackKind::group ? 0 : number;
        }
    }
    const bool selected = track != nullptr;
    if (track == nullptr) {
        track = &tracks.value().front();
        trackNumber = 1;
    }
    const auto name = juce::String::fromUTF8(track->name.c_str());
    trackName_ = name;
    trackNumber_ = trackNumber > 0 ? juce::String(trackNumber) : juce::String{};
    trackTint_ = track->colour ? tintOfHex(track->colour->hex()) : tintOfToken("faixa", (std::max(1, trackNumber) - 1) % 8 + 1);

    // cadeia da faixa: instrumento, efeitos e plugins
    const bool midi = track->kind == TrackKind::midi;
    juce::String instrument;
    if (midi) {
        const auto current = backend_.instruments().current(track->id);
        if (current.source != InstrumentSource::none) {
            instrument = juce::String::fromUTF8(current.name.c_str());
            minis_.push_back({true, current.missing});
        }
    }
    int plugins = 0;
    if (const auto effects = backend_.effects().list(track->id); effects.ok()) {
        for (std::size_t i = 0; i < effects.value().size(); ++i, ++plugins) {
            minis_.push_back({false, juce::String::fromUTF8(effects.value()[i].name.c_str()).endsWith(kMissing)});
        }
    }
    minis_.resize(std::min<std::size_t>(minis_.size(), 6));

    if (clip != nullptr) {
        const auto bpm = backend_.transport().tempo();
        title_ = "Clipe " + juce::String::fromUTF8(clip->name.c_str());
        const double start = clip->start.value;
        const double length = clip->length.value;
        if (!panel_.session) {
            fields_.push_back({juce::String::fromUTF8("In\xc3\xad" "cio"), footer::positionText(start)});
            fields_.push_back({"Fim", footer::positionText(start + length)});
        }
        fields_.push_back({juce::String::fromUTF8("Dura\xc3\xa7\xc3\xa3o"), footer::lengthText(length)});
        if (bpm.ok()) {
            fields_.push_back({"Tempo", footer::clockText(length, bpm.value().value())});
        }
        // desenho do clipe MIDI pelas notas; o de áudio fica com a linha do meio
        clip_.colour = clip->colour ? tintOfHex(clip->colour->hex()).bg : trackTint_->bg;
        if (const auto notes = backend_.notes().list(clip->id); midi && notes.ok() && !notes.value().empty() && length > 0.0) {
            int low = 127;
            int high = 0;
            for (const auto& note : notes.value()) {
                low = std::min(low, static_cast<int>(note.pitch.value()));
                high = std::max(high, static_cast<int>(note.pitch.value()));
            }
            for (const auto& note : notes.value()) {
                const auto range = static_cast<float>(std::max(1, high - low));
                clip_.notes.push_back({static_cast<float>(note.start.value / length),
                                       0.85f * (1.0f - static_cast<float>(static_cast<int>(note.pitch.value()) - low) / range),
                                       static_cast<float>(note.length.value / length), 0.12f});
            }
        } else {
            clip_.notes.push_back({0.0f, 0.45f, 1.0f, 0.1f});
        }
    } else if (selected) {
        title_ = "Faixa " + (trackNumber_.isEmpty() ? juce::String{} : trackNumber_ + " ") + name;
        const auto count = std::count_if(clips.value().begin(), clips.value().end(),
                                         [track](const ClipInfo& info) { return info.track == track->id && !info.scene; });
        fields_.push_back({"Clipes", juce::String(static_cast<int>(count))});
        fields_.push_back({"Plugins", juce::String(plugins)});
        if (midi) {
            fields_.push_back({"Instrumento", instrument.isNotEmpty() ? instrument : juce::String{"nenhum"}});
        }
        fields_.push_back({"Volume", draw::dbLabel(track->gain.value(), true) + " dB"});
    }
}

void FooterBar::paint(juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const bool wide = getTopLevelComponent()->getWidth() >= kWide;
    g.fillAll(token("fundo"));
    g.setColour(token("borda"));
    g.fillRect(area.withHeight(1.0f));

    auto row = area.withTrimmedTop(1.0f).reduced(8.0f, 0.0f).withSizeKeepingCentre(area.getWidth() - 16.0f, kRowH);
    const auto info = row.removeFromLeft(22.0f).withSizeKeepingCentre(15.0f, 15.0f);
    row.removeFromLeft(kGap);
    g.setColour(token("texto-apoio"));
    g.fillEllipse(info);
    g.setColour(token("fundo"));
    g.fillRoundedRectangle(info.getCentreX() - 1.0f, info.getY() + 6.5f, 2.0f, 6.0f, 1.0f);
    g.fillEllipse(info.getCentreX() - 1.0f, info.getY() + 2.8f, 2.0f, 2.0f);

    // da direita para a esquerda: tela cheia, Mixer, Plugins, Clipe e a placa; o resto é a barra de estado
    fullArea_ = row.removeFromRight(26.0f);
    row.removeFromRight(kGap);
    g.setColour(token(panel_.full ? "ligado" : "controle"));
    g.fillRoundedRectangle(fullArea_, 1.0f);
    draw::drawSvg(g, fullArea_.withSizeKeepingCentre(13.0f, 13.0f), 14.0f, 14.0f, draw::kStroke + draw::strokeWidth(1.7f),
                  panel_.full ? "<path d=\"M5.5 1.5v4h-4M8.5 12.5v-4h4M5.5 5.5 1.5 1.5M8.5 8.5l4 4\"/>"
                              : "<path d=\"M8.5 1.5h4v4M5.5 12.5h-4v-4M12.5 1.5 8.5 5.5M1.5 12.5l4-4\"/>",
                  token(panel_.full ? "ligado-texto" : "texto"));

    const auto font = fonts::text(12.0f, 600);
    // botão com o quadrado da seta: fundo, quadrado e rótulo; extra é o que vai depois do rótulo
    const auto button = [&](const char* label, bool on, bool off, float extra) {
        const float labelW = font.getStringWidthFloat(juce::String{label});
        const float width = 22.0f + 7.0f + labelW + (extra > 0.0f ? extra + 7.0f : 0.0f) + 7.0f;
        const auto box = row.removeFromRight(width);
        row.removeFromRight(kGap);
        if (!off) {
            g.setColour(token(on ? "controle-ativo" : "controle"));
            g.fillRoundedRectangle(box, 1.0f);
        }
        auto inner = box;
        const auto square = inner.removeFromLeft(22.0f);
        g.setColour(token(off ? "superficie-2" : on ? "destaque" : "controle-ativo"));
        g.fillRect(square);
        const auto ink = token(off ? "texto-desabilitado" : "texto");
        juce::Path arrow;
        const auto c = square.getCentre();
        const float up = on ? -1.0f : 1.0f;
        arrow.addTriangle(c.x, c.y - 3.25f * up, c.x + 4.5f, c.y + 3.25f * up, c.x - 4.5f, c.y + 3.25f * up);
        g.setColour(token(off ? "texto-desabilitado" : on ? "destaque-texto" : "texto"));
        g.fillPath(arrow);
        inner.removeFromLeft(7.0f);
        drawText(g, label, inner.removeFromLeft(labelW + 1.0f), font, ink, juce::Justification::centredLeft);
        inner.removeFromLeft(6.0f);
        return std::pair{box, inner.removeFromLeft(extra)};
    };

    const bool bottom = panel_.open && !panel_.full;
    mixerArea_ = button("Mixer", panel_.full || (bottom && !panel_.plugins && !panel_.clip), false, 0.0f).first;

    // Plugins: a faixa mostrada e uma miniatura por item da cadeia
    const auto chipFont = fonts::text(11.0f, 700);
    const juce::String chip = trackNumber_.isEmpty() ? trackName_ : trackNumber_ + "  " + trackName_;
    // nome longo (faixa criada a partir de um arquivo) sai com reticências; o botão não cresce com ele
    const float chipW = std::min(chipFont.getStringWidthFloat(chip) + 12.0f, 132.0f);
    float minisW = 0.0f;
    for (const auto& mini : minis_) {
        minisW += (mini.instrument ? 46.0f : 34.0f) + 2.0f;
    }
    const auto plugins = button("Plugins", bottom && panel_.plugins, false,
                                chipW + (wide && !minis_.empty() ? 7.0f + minisW - 2.0f : 0.0f));
    pluginsArea_ = plugins.first;
    auto extra = plugins.second;
    const auto chipBox = extra.removeFromLeft(chipW).withSizeKeepingCentre(chipW, 16.0f);
    g.setColour(trackTint_ ? trackTint_->bg : token("controle"));
    g.fillRoundedRectangle(chipBox, 2.0f);
    drawText(g, chip, chipBox.reduced(6.0f, 0.0f), chipFont, trackTint_ ? trackTint_->ink : token("texto-apoio"), juce::Justification::centred);
    if (wide) {
        extra.removeFromLeft(7.0f);
        for (const auto& mini : minis_) {
            auto box = extra.removeFromLeft(mini.instrument ? 46.0f : 34.0f).withSizeKeepingCentre(mini.instrument ? 46.0f : 34.0f, 16.0f);
            extra.removeFromLeft(2.0f);
            g.setColour(token(mini.missing ? "aviso-fundo" : "campo"));
            g.fillRoundedRectangle(box, 1.0f);
            box = box.reduced(2.0f);
            g.setColour(token(mini.missing ? "aviso" : "controle-ativo"));
            g.fillRect(box.removeFromLeft(9.0f));
            box.removeFromLeft(2.0f);
            g.setColour(token(mini.missing ? "aviso" : "lampada"));
            for (float x = box.getX() + 1.5f; x + 1.5f < box.getRight(); x += 6.0f) {
                for (float y = box.getY() + 1.5f; y + 1.5f < box.getBottom(); y += 6.0f) {
                    g.fillEllipse(x, y, 3.0f, 3.0f);
                }
            }
        }
    }

    // Clipe: abre o editor; a prévia é o desenho do clipe escolhido
    const auto clip = button("Clipe", bottom && panel_.clip, false, wide ? 132.0f : 0.0f);
    clipArea_ = clip.first;
    if (wide) {
        const auto box = clip.second.withSizeKeepingCentre(132.0f, 16.0f);
        g.setColour(token("campo"));
        g.fillRect(box);
        g.setColour(clip_.colour);
        for (const auto& note : clip_.notes) {
            g.fillRect(juce::Rectangle<float>{box.getX() + note.getX() * box.getWidth(), box.getY() + note.getY() * box.getHeight(),
                                              std::max(1.0f, note.getWidth() * box.getWidth() - 1.0f),
                                              note.getHeight() * box.getHeight()});
        }
    }

    const bool connected = device_.isNotEmpty();
    const juce::String device = connected ? device_ : juce::String::fromUTF8("Sem entrada de áudio");
    const auto deviceFont = fonts::text(12.0f);
    const bool named = wide || !connected;
    const float deviceW = 17.0f + (named ? 7.0f + deviceFont.getStringWidthFloat(device) : 0.0f);
    deviceArea_ = row.removeFromRight(deviceW);
    row.removeFromRight(kGap);
    g.setColour(token(connected ? "ok" : "aviso"));
    g.fillEllipse(deviceArea_.getX() + 5.0f, deviceArea_.getCentreY() - 3.5f, 7.0f, 7.0f);
    if (named) {
        drawText(g, device, deviceArea_.withTrimmedLeft(19.0f), deviceFont, token(connected ? "texto-apoio" : "texto"),
                 juce::Justification::centredLeft);
    }

    // separação de stems: rótulo, barra de 64 px e porcentagem; o clique reabre a janela
    jobArea_ = {};
    if (jobLabel_.isNotEmpty()) {
        const float labelW = font.getStringWidthFloat(jobLabel_);
        jobArea_ = row.removeFromRight(8.0f + labelW + 8.0f + 64.0f + 8.0f + 30.0f + 8.0f);
        row.removeFromRight(kGap);
        g.setColour(token("controle"));
        g.fillRoundedRectangle(jobArea_, 1.0f);
        auto inner = jobArea_.reduced(8.0f, 0.0f);
        drawText(g, jobLabel_, inner.removeFromLeft(labelW + 1.0f), font, token("texto"), juce::Justification::centredLeft);
        inner.removeFromLeft(7.0f);
        const auto track = inner.removeFromLeft(64.0f).withSizeKeepingCentre(64.0f, 6.0f);
        g.setColour(token("campo"));
        g.fillRoundedRectangle(track, 2.0f);
        g.setColour(token("visor-texto"));
        g.fillRoundedRectangle(track.withWidth(64.0f * static_cast<float>(jobPercent_) / 100.0f), 2.0f);
        drawText(g, juce::String{jobPercent_} + "%", inner, font, token("texto"), juce::Justification::centredRight);
    }

    g.setColour(token("campo"));
    g.fillRoundedRectangle(row, 1.0f);
    auto status = row.reduced(9.0f, 0.0f);
    const auto take = [&status](const juce::String& text, const juce::Font& f, juce::Graphics& graphics, juce::Colour colour) {
        const float width = std::min(status.getWidth(), f.getStringWidthFloat(text) + 1.0f);
        drawText(graphics, text, status.removeFromLeft(width), f, colour, juce::Justification::centredLeft);
    };
    take(title_, font, g, token("texto"));
    for (const auto& field : fields_) {
        status.removeFromLeft(16.0f);
        take(field.key, fonts::text(12.0f), g, token("texto-apoio"));
        status.removeFromLeft(5.0f);
        take(field.value, fonts::number(16.0f, 500), g, token("visor-texto"));
    }
}

void FooterBar::mouseDown(const juce::MouseEvent& e)
{
    const auto run = [&](const juce::Rectangle<float>& area, const std::function<void()>& action) {
        if (area.contains(e.position) && action) {
            action();
        }
    };
    run(jobArea_, onJob);
    run(clipArea_, onClip);
    run(pluginsArea_, onPlugins);
    run(mixerArea_, onMixer);
    run(fullArea_, onFull);
    run(deviceArea_, onDevices);
}
}  // namespace daw::ui
