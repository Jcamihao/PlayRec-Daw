#include "ui/dialogs/ExportWindow.h"

#include "engine/Backend.h"
#include "ui/shell/ProjectsFolder.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/Icons.h"
#include "ui/widgets/Text.h"

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
using exporting::Format;
using exporting::Origin;
using exporting::Range;

constexpr int kTitle = 32;
constexpr int kFooter = 55;
constexpr int kSide = 20;
constexpr int kInner = ExportWindow::kWidth - 2 - 2 * kSide;
constexpr int kTickMs = 15;

juce::String utf8(const char* text)
{
    return juce::String::fromUTF8(text);
}

juce::String text(const std::string& value)
{
    return juce::String::fromUTF8(value.data(), static_cast<int>(value.size()));
}

std::string bytes(const juce::String& value)
{
    return value.toStdString();
}

std::filesystem::path toPath(const juce::File& file)
{
    const auto path = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{path.begin(), path.end()}};
}

void drawLine(juce::Graphics& g, const juce::String& value, float px, int weight, const juce::String& colour,
              juce::Rectangle<int> area, juce::Justification justification = juce::Justification::centredLeft)
{
    g.setColour(token(colour));
    g.setFont(fonts::text(px, weight));
    g.drawText(value, area, justification, true);
}

float wrappedHeight(const juce::String& value, float px, float width)
{
    juce::Image scratch(juce::Image::ARGB, 1, 1, true);
    juce::Graphics g(scratch);
    return drawWrapped(g, value, fonts::text(px, 400), juce::Colours::black, {0.0f, 0.0f, width, 200.0f}, 1.4f);
}

void setButton(KeyButton& button, const juce::String& label, int padding)
{
    button.setTextPx(12.0f);
    button.setPadding(padding);
    button.setParts({KeyButton::Part::ofText(label)});
}
}  // namespace

// ---------- controles ----------

// Escolha entre poucas opções (role="group" do mockup).
class ExportWindow::Segmented : public juce::Component {
public:
    Segmented(juce::StringArray options, std::function<void(int)> onPick)
        : options_(std::move(options)), onPick_(std::move(onPick))
    {
    }

    void setSelected(int index)
    {
        selected_ = index;
        repaint();
    }

    int preferredWidth() const
    {
        int width = 4 + 2 * (options_.size() - 1);
        for (int i = 0; i < options_.size(); ++i) {
            width += optionWidth(i);
        }
        return width;
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(token("campo"));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 2.0f);
        for (int i = 0; i < options_.size(); ++i) {
            const auto area = optionBounds(i);
            const bool on = i == selected_;
            const bool off = options_[i] == "Desligado";
            if (on) {
                g.setColour(token(off ? "controle-ativo" : "ligado"));
                g.fillRoundedRectangle(area.toFloat(), 1.0f);
                if (!off) {
                    g.setColour(token("lampada"));
                    g.fillRect(area.withTrimmedTop(area.getHeight() - 3));
                }
            }
            drawLine(g, options_[i], 12.0f, 600, on ? (off ? "texto" : "ligado-texto") : "texto-apoio", area,
                     juce::Justification::centred);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        for (int i = 0; i < options_.size(); ++i) {
            if (optionBounds(i).contains(e.getPosition()) && i != selected_) {
                onPick_(i);
                return;
            }
        }
    }

private:
    int optionWidth(int index) const
    {
        return std::max(52, static_cast<int>(fonts::text(12.0f, 600).getStringWidthFloat(options_[index]) + 0.5f) + 20);
    }

    juce::Rectangle<int> optionBounds(int index) const
    {
        int x = 2;
        for (int i = 0; i < index; ++i) {
            x += optionWidth(i) + 2;
        }
        return {x, 2, optionWidth(index), 24};
    }

    juce::StringArray options_;
    std::function<void(int)> onPick_;
    int selected_ = 0;
};

// Campo que abre uma lista (aria-haspopup="listbox" do mockup).
class ExportWindow::Select : public juce::Button {
public:
    explicit Select(const juce::String& label) : juce::Button(label) { setWantsKeyboardFocus(false); }

    juce::StringArray options;
    int selected = 0;
    std::function<void(int)> onPick;
    bool open = false;

    void paintButton(juce::Graphics& g, bool, bool) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour(token("campo"));
        g.fillRoundedRectangle(area, 2.0f);
        g.setColour(token(open ? "foco" : "borda"));
        g.drawRoundedRectangle(area.reduced(0.5f), 2.0f, 1.0f);
        drawLine(g, options[selected], 13.0f, 500, "texto", getLocalBounds().withTrimmedLeft(10).withTrimmedRight(26));
        drawIcon(g, Icon::chevron, {area.getRight() - 18.0f, area.getCentreY() - 5.0f, 10.0f, 10.0f}, token("texto"));
    }
};

class ExportWindow::Options : public juce::Component {
public:
    static constexpr int kRow = 26;

    Options(juce::StringArray options, int selected, std::function<void(int)> onPick)
        : rows_(std::move(options), selected, std::move(onPick))
    {
        viewport_.setViewedComponent(&rows_, false);
        viewport_.setScrollBarsShown(true, false);
        viewport_.setScrollBarThickness(8);
        viewport_.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, token("borda"));
        addAndMakeVisible(viewport_);
    }

    int preferredWidth(int minimum) const
    {
        float width = 0.0f;
        for (const auto& option : rows_.options) {
            width = std::max(width, fonts::text(13.0f, 500).getStringWidthFloat(option));
        }
        return std::min(kWidth - 40, std::max(minimum, static_cast<int>(width) + 54));
    }

    int preferredHeight() const { return std::min(218, rows_.height() + 10); }

    void paint(juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(area, 2.0f);
        g.setColour(token("texto-apoio"));
        g.drawRoundedRectangle(area.reduced(0.5f), 2.0f, 1.0f);
    }

    void resized() override
    {
        viewport_.setBounds(getLocalBounds().reduced(5));
        const bool scroll = rows_.height() > viewport_.getHeight();
        rows_.setSize(viewport_.getWidth() - (scroll ? 8 : 0), rows_.height());
        viewport_.setViewPosition(0, std::max(0, rows_.selected * (kRow + 1) - viewport_.getHeight() / 2));
    }

private:
    struct Rows : juce::Component {
        Rows(juce::StringArray o, int s, std::function<void(int)> p)
            : options(std::move(o)), selected(s), pick(std::move(p))
        {
        }

        int height() const { return options.size() * (kRow + 1) - 1; }

        void paint(juce::Graphics& g) override
        {
            for (int i = 0; i < options.size(); ++i) {
                const juce::Rectangle<int> row{0, i * (kRow + 1), getWidth(), kRow};
                if (i == selected || i == hovered) {
                    g.setColour(token(i == selected ? "controle-ativo" : "controle-hover"));
                    g.fillRoundedRectangle(row.toFloat(), 1.0f);
                }
                if (i == selected) {
                    drawIcon(g, Icon::check, {8.0f, row.getY() + 7.0f, 12.0f, 12.0f}, token("texto"));
                }
                drawLine(g, options[i], 13.0f, 500, "texto", row.withTrimmedLeft(28).withTrimmedRight(4));
            }
        }

        void mouseMove(const juce::MouseEvent& e) override
        {
            hovered = e.y / (kRow + 1);
            repaint();
        }

        void mouseExit(const juce::MouseEvent&) override
        {
            hovered = -1;
            repaint();
        }

        void mouseUp(const juce::MouseEvent& e) override
        {
            const int index = e.y / (kRow + 1);
            if (index >= 0 && index < options.size() && e.getDistanceFromDragStart() < 8) {
                pick(index);
            }
        }

        juce::StringArray options;
        int selected;
        std::function<void(int)> pick;
        int hovered = -1;
    };

    Rows rows_;
    juce::Viewport viewport_;
};

// ---------- meio da janela ----------

class ExportWindow::Body : public juce::Component {
public:
    explicit Body(ExportWindow& window)
        : window_(window),
          origin("Origem"),
          range({"Projeto inteiro", utf8("Região do loop"), "Escolher"}, [this](int i) { pick([i](auto& s) { s.range = static_cast<Range>(i); }); }),
          tail({"Desligado", "Ligado"}, [this](int i) { pick([i](auto& s) { s.tail = i == 1; }); }),
          format({"WAV", "FLAC", "MP3"}, [this](int i) { pick([i](auto& s) { s.format = static_cast<Format>(i); }); }),
          bits("Profundidade"),
          kbps("Qualidade"),
          rate("Taxa de amostragem"),
          dither({"Desligado", "Ligado"}, [this](int i) { pick([i](auto& s) { s.dither = i == 1; }); }),
          channels({utf8("Estéreo"), "Mono"}, [this](int i) { pick([i](auto& s) { s.mono = i == 1; }); }),
          normalise({"Desligado", "Ligado"}, [this](int i) { pick([i](auto& s) { s.normalise = i == 1; }); }),
          folderButton("Trocar pasta")
    {
        for (juce::Component* child : std::initializer_list<juce::Component*>{
                 &origin, &range, &from, &to, &tail, &format, &bits, &kbps, &rate, &dither, &channels, &normalise, &name,
                 &folderButton}) {
            addAndMakeVisible(child);
        }
        for (auto* select : {&origin, &bits, &kbps, &rate}) {
            select->onClick = [this, select] { window_.openList(*select); };
        }
        origin.onPick = [this](int i) {
            const auto marked = !window_.data_.marked.empty();
            if (i == 2 && !marked) {
                return;  // "(nenhuma)" não escolhe
            }
            pick([i, this](auto& s) {
                s.origin = i < 3 ? static_cast<Origin>(i) : Origin::track;
                s.track = i < 3 ? 0 : window_.data_.tracks[static_cast<std::size_t>(i - 3)].id;
            });
        };
        bits.onPick = [this](int i) { pick([i](auto& s) { s.bits = i == 0 ? 16 : i == 1 ? 24 : 32; }); };
        kbps.onPick = [this](int i) {
            if (!window_.s_.mono) {
                pick([i](auto& s) { s.kbps = i == 0 ? 320 : i == 1 ? 256 : 192; });
            }
        };
        rate.onPick = [this](int i) {
            pick([i](auto& s) { s.sampleRate = i == 0 ? 44100 : i == 1 ? 48000 : i == 2 ? 88200 : 96000; });
        };
        for (auto* editor : {&from, &to, &name}) {
            editor->setMultiLine(false);
            editor->setSelectAllWhenFocused(editor != &name);
            editor->onEscapeKey = [this] { window_.escape(); };
        }
        from.setJustification(juce::Justification::centred);
        to.setJustification(juce::Justification::centred);
        from.onTextChange = [this] { window_.s_.from = bytes(from.getText()); window_.changed(); };
        to.onTextChange = [this] { window_.s_.to = bytes(to.getText()); window_.changed(); };
        name.onTextChange = [this] { window_.s_.name = bytes(name.getText()); window_.forcedExisting_.reset(); window_.changed(); };
        name.setInputRestrictions(120);
        setButton(folderButton, "Trocar pasta", 12);
        folderButton.onClick = [this] { window_.chooseFolder(); };
    }

    // Posiciona os controles e guarda o que pintar; devolve a altura.
    int arrange()
    {
        const auto& s = window_.s_;
        const auto& data = window_.data_;
        marks_.clear();
        y_ = 12;

        section("O que exportar");
        juce::StringArray origins{utf8("Master: a música toda"), "Todas as faixas, uma por arquivo",
                                  utf8("Só as faixas marcadas ")
                                      + (data.marked.empty() ? utf8("(nenhuma)")
                                                             : "(" + juce::String{static_cast<int>(data.marked.size())} + ")")};
        int chosen = static_cast<int>(s.origin);
        for (std::size_t i = 0; i < data.tracks.size(); ++i) {
            origins.add(juce::String{data.tracks[i].number} + " " + data.tracks[i].name);
            if (s.origin == Origin::track && data.tracks[i].id == s.track) {
                chosen = static_cast<int>(i) + 3;
            }
        }
        select(origin, origins, std::min(chosen, origins.size() - 1));
        row("Origem", {}, origin, 236, 26);
        range.setSelected(static_cast<int>(s.range));
        row("Trecho", {}, range, range.preferredWidth(), 28);
        arrangeRange();
        tail.setSelected(s.tail ? 1 : 0);
        row("Esperar o fim dos efeitos", "Deixa reverb e delay terminarem depois do fim.", tail, tail.preferredWidth(), 28);
        endSection();

        section("Formato");
        const auto e = window_.encoding();
        const bool mp3 = s.format == Format::mp3;
        format.setSelected(static_cast<int>(s.format));
        row("Tipo de arquivo", {}, format, format.preferredWidth(), 28);
        bits.setVisible(!mp3);
        kbps.setVisible(mp3);
        if (mp3) {
            if (s.mono) {
                select(kbps, {"128 kbps"}, 0);  // o codificador do Windows não passa disso em mono
            } else {
                select(kbps, {"320 kbps", "256 kbps", "192 kbps"}, e.kbps == 320 ? 0 : e.kbps == 256 ? 1 : 2);
            }
            row("Qualidade", s.mono ? juce::String{"Em mono, o MP3 do Windows vai até 128 kbps."} : juce::String{}, kbps, 236, 26);
        } else {
            juce::StringArray depths{"16 bits", "24 bits"};
            if (s.format == Format::wav) {
                depths.add("32 bits flutuante");
            }
            select(bits, depths, e.bits == 16 ? 0 : e.bits == 24 ? 1 : 2);
            row("Profundidade", {}, bits, 236, 26);
        }
        juce::StringArray rates{"44,1 kHz", "48 kHz"};
        if (!mp3) {
            rates.add("88,2 kHz");
            rates.add("96 kHz");
        }
        select(rate, rates, e.sampleRate == 44100 ? 0 : e.sampleRate == 48000 ? 1 : e.sampleRate == 88200 ? 2 : 3);
        juce::String note;
        if (e.sampleRate != data.sampleRate) {
            note = utf8("O projeto está em ") + juce::String{data.sampleRate / 1000.0}.replace(".", ",").trimCharactersAtEnd("0").trimCharactersAtEnd(",")
                   + utf8(" kHz. O app converte ao exportar.");
        }
        row("Taxa de amostragem", note, rate, 236, 26);
        const bool sixteen = !mp3 && e.bits == 16;
        dither.setVisible(sixteen);
        if (sixteen) {
            dither.setSelected(s.dither ? 1 : 0);
            row("Dither", utf8("Disfarça a perda de detalhe ao passar para 16 bits."), dither, dither.preferredWidth(), 28);
        }
        channels.setSelected(s.mono ? 1 : 0);
        row("Canais", {}, channels, channels.preferredWidth(), 28);
        normalise.setSelected(s.normalise ? 1 : 0);
        row("Normalizar", utf8("Ajusta o volume para o pico ficar em \xE2\x88\x92" "1,0 dB."), normalise,
            normalise.preferredWidth(), 28);
        endSection();

        section("Arquivo");
        const int nameTop = y_;
        marks_.push_back({Mark::label, "Nome", {kSide, nameTop, 100, 40}});
        name.setBounds(kSide + kInner - 320, nameTop + 7, 274, 26);
        marks_.push_back({Mark::small, exporting::extension(s.format), {kSide + kInner - 40, nameTop, 40, 40}});
        y_ += 40 + 4;
        row("Pasta", window_.folder().getFullPathName(), folderButton, folderButton.preferredWidth(), 26);
        endSection();

        style(name);
        style(from);
        style(to);
        repaint();
        return y_ - 12 + 16;
    }

    void paint(juce::Graphics& g) override
    {
        for (const auto& mark : marks_) {
            switch (mark.kind) {
                case Mark::section: {
                    drawLine(g, mark.value, 13.0f, 700, "texto", mark.area);
                    const int x = mark.area.getX()
                        + static_cast<int>(fonts::text(13.0f, 700).getStringWidthFloat(mark.value)) + 10;
                    g.setColour(token("borda"));
                    g.fillRect(x, mark.area.getCentreY(), kSide + kInner - x, 1);
                    break;
                }
                case Mark::label: drawLine(g, mark.value, 13.0f, 500, "texto", mark.area); break;
                case Mark::note:
                    drawWrapped(g, mark.value, fonts::text(12.0f, 400), token("texto-apoio"), mark.area.toFloat(), 1.4f);
                    break;
                case Mark::small: drawLine(g, mark.value, 12.0f, 400, "texto-apoio", mark.area); break;
                case Mark::box:
                    g.setColour(token("visor"));
                    g.fillRoundedRectangle(mark.area.toFloat(), 2.0f);
                    drawLine(g, mark.value, 13.0f, 500, "visor-texto", mark.area, juce::Justification::centred);
                    break;
            }
        }
    }

    Select origin;
    Segmented range, tail, format;
    Select bits, kbps, rate;
    Segmented dither, channels, normalise;
    juce::TextEditor from, to, name;
    KeyButton folderButton;

private:
    struct Mark {
        enum Kind { section, label, note, small, box };
        Kind kind;
        juce::String value;
        juce::Rectangle<int> area;
    };

    void pick(const std::function<void(exporting::Settings&)>& change)
    {
        change(window_.s_);
        window_.forcedExisting_.reset();
        window_.changed();
        window_.refresh();
    }

    static void select(Select& control, juce::StringArray options, int selected)
    {
        control.options = std::move(options);
        control.selected = selected;
        control.repaint();
    }

    void section(const char* title)
    {
        marks_.push_back({Mark::section, utf8(title), {kSide, y_, kInner, 24}});
        y_ += 24 + 4;
    }

    void endSection() { y_ += 12 - 4; }

    void row(const char* label, const juce::String& note, juce::Component& control, int width, int height)
    {
        const int labelWidth = kInner - width - 20;
        int noteHeight = 0;
        if (note.isNotEmpty()) {
            noteHeight = static_cast<int>(std::ceil(wrappedHeight(note, 12.0f, static_cast<float>(labelWidth))));
        }
        const int content = 16 + (noteHeight > 0 ? 3 + noteHeight : 0);
        const int rowHeight = std::max(34, content) + 6;  // CSS: altura mínima 34 mais 3 de folga
        const int top = y_ + (rowHeight - content) / 2;
        marks_.push_back({Mark::label, utf8(label), {kSide, top, labelWidth, 16}});
        if (noteHeight > 0) {
            marks_.push_back({Mark::note, note, {kSide, top + 19, labelWidth, noteHeight + 4}});
        }
        control.setBounds(kSide + kInner - width, y_ + (rowHeight - height) / 2, width, height);
        y_ += rowHeight + 4;
    }

    void arrangeRange()
    {
        const bool custom = window_.s_.range == Range::custom;
        const int top = y_;
        int x = kSide + kInner;
        const auto place = [this, &x, top, custom](juce::TextEditor& editor, const char* label, const std::string& value) {
            x -= 74;
            editor.setVisible(custom);
            if (custom) {
                editor.setBounds(x, top + 4, 74, 26);
            } else {
                marks_.push_back({Mark::box, text(value), {x, top + 4, 74, 26}});
            }
            const int width = static_cast<int>(fonts::text(12.0f, 400).getStringWidthFloat(utf8(label))) + 2;
            x -= 8 + width;
            marks_.push_back({Mark::small, utf8(label), {x, top, width, 34}});
            x -= 8;
        };
        place(to, "Fim", exporting::formatPosition(window_.toBeats()));
        place(from, utf8("Início").toRawUTF8(), exporting::formatPosition(window_.fromBeats()));
        marks_.push_back({Mark::small, utf8("Duração ") + text(exporting::formatDuration(window_.seconds())),
                          {kSide, top, x - kSide, 34}});
        y_ += 34 + 4;
    }

    static void style(juce::TextEditor& editor)
    {
        editor.setColour(juce::TextEditor::backgroundColourId, token("campo"));
        editor.setColour(juce::TextEditor::textColourId, token("texto"));
        editor.setColour(juce::TextEditor::outlineColourId, token("borda"));
        editor.setColour(juce::TextEditor::focusedOutlineColourId, token("foco"));
        editor.setColour(juce::TextEditor::highlightColourId, token("controle-ativo"));
        editor.setColour(juce::TextEditor::highlightedTextColourId, token("texto"));
        editor.setColour(juce::CaretComponent::caretColourId, token("texto"));
        editor.setFont(fonts::text(13.0f, 400));
        editor.applyFontToAllText(fonts::text(13.0f, 400));
        editor.applyColourToAllText(token("texto"));
    }

    ExportWindow& window_;
    std::vector<Mark> marks_;
    int y_ = 0;
};

// ---------- janela ----------

ExportWindow::Data ExportWindow::read(Backend& backend, const juce::String& projectName, const std::set<Id>& marked)
{
    Data data;
    data.projectName = projectName;
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        int number = 0;
        for (const auto& track : tracks.value()) {
            if (track.kind == TrackKind::group) {
                continue;
            }
            data.tracks.push_back({track.id, ++number, text(track.name)});
            if (marked.count(track.id) > 0) {
                data.marked.insert(track.id);
            }
        }
    }
    if (const auto source = backend.exporter().source(); source.ok()) {
        data.endBeats = source.value().endBeats;
        data.sampleRate = source.value().sampleRate;
    }
    if (const auto loop = backend.transport().loop(); loop.ok()) {
        data.loopFrom = loop.value().from.value;
        data.loopTo = loop.value().to.value;
    }
    if (const auto tempo = backend.transport().tempo(); tempo.ok()) {
        data.tempo = tempo.value().value();
    }
    if (const auto folder = backend.project().exportFolder(); folder.ok()) {
        const auto utf = folder.value().u8string();
        data.folder = juce::File{text(std::string{utf.begin(), utf.end()})};
    } else {
        data.folder = projectsFolder().getChildFile(utf8("Exportações"));  // projeto ainda sem pasta
    }
    data.settings = exporting::fromText(backend.exporter().settings());
    return data;
}

ExportWindow::ExportWindow(Data data, IExporter* exporter)
    : data_(std::move(data)), s_(data_.settings), exporter_(exporter), close_(Icon::close, "Fechar"),
      cancel_("Cancelar"), export_("Exportar"), stop_("Cancelar"), again_("Ajustar e exportar de novo"),
      reveal_("Abrir pasta"), finish_("Concluir")
{
    // o que foi lembrado pode não valer mais
    const auto exists = [this](Id id) {
        return std::any_of(data_.tracks.begin(), data_.tracks.end(), [id](const Track& t) { return t.id == id; });
    };
    if ((s_.origin == Origin::marked && data_.marked.empty()) || (s_.origin == Origin::track && !exists(s_.track))) {
        s_.origin = Origin::master;
    }
    if (s_.name.empty()) {
        s_.name = bytes(data_.projectName);
    }
    if (s_.to.empty()) {
        s_.to = exporting::formatPosition(std::ceil(data_.endBeats / 4.0) * 4.0);
    }

    body_ = std::make_unique<Body>(*this);
    body_->name.setText(text(s_.name), false);
    body_->from.setText(text(s_.from), false);
    body_->to.setText(text(s_.to), false);
    viewport_.setViewedComponent(body_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(8);
    viewport_.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, token("borda"));
    addAndMakeVisible(viewport_);
    addAndMakeVisible(close_);
    close_.onClick = [this] {
        if (stage_ == Stage::running) {
            cancelExport();
        } else if (onClose) {
            onClose();
        }
    };
    setButton(cancel_, "Cancelar", 12);
    setButton(export_, "Exportar", 18);
    setButton(stop_, "Cancelar", 12);
    setButton(again_, "Ajustar e exportar de novo", 12);
    setButton(reveal_, "Abrir pasta", 12);
    setButton(finish_, "Concluir", 12);
    export_.setRole(KeyButton::Role::solid);
    finish_.setRole(KeyButton::Role::solid);
    cancel_.onClick = [this] { if (onClose) onClose(); };
    export_.onClick = [this] { startExport(); };
    stop_.onClick = [this] { cancelExport(); };
    again_.onClick = [this] {
        stage_ = Stage::setup;
        refresh();
    };
    reveal_.onClick = [this] {
        if (!running_.empty()) {
            const auto path = running_.front().file.u8string();
            juce::File{text(std::string{path.begin(), path.end()})}.revealToUser();
        }
        if (onClose) {
            onClose();
        }
    };
    finish_.onClick = [this] { if (onClose) onClose(); };
    for (auto* button : {&cancel_, &export_, &stop_, &again_, &reveal_, &finish_}) {
        addChildComponent(*button);
    }
    setWantsKeyboardFocus(true);
    setSize(kWidth, 700);
    refresh();
}

ExportWindow::~ExportWindow()
{
    abort();
}

double ExportWindow::fromBeats() const
{
    switch (s_.range) {
        case Range::project: return 0.0;
        case Range::loop: return data_.loopFrom;
        case Range::custom: break;
    }
    return exporting::parsePosition(s_.from).value_or(0.0);
}

double ExportWindow::toBeats() const
{
    switch (s_.range) {
        case Range::project: return data_.endBeats;
        case Range::loop: return data_.loopTo;
        case Range::custom: break;
    }
    return exporting::parsePosition(s_.to).value_or(0.0);
}

double ExportWindow::seconds() const
{
    return std::max(0.0, toBeats() - fromBeats()) * 60.0 / data_.tempo;
}

exporting::Encoding ExportWindow::encoding() const
{
    exporting::Encoding e;
    e.format = s_.format;
    e.bits = s_.bits;
    e.kbps = s_.kbps;
    e.sampleRate = s_.sampleRate != 0 ? s_.sampleRate : data_.sampleRate;
    e.mono = s_.mono;
    e.dither = s_.dither;
    return exporting::sanitised(e);
}

juce::File ExportWindow::folder() const
{
    const auto chosen = text(s_.folder);
    return juce::File::isAbsolutePath(chosen) ? juce::File{chosen} : data_.folder;
}

juce::String ExportWindow::name() const
{
    return text(exporting::safeName(s_.name));
}

std::vector<ExportItem> ExportWindow::items() const
{
    std::vector<ExportItem> out;
    const auto target = folder();
    if (s_.origin == Origin::master) {
        out.push_back({std::nullopt, toPath(target.getChildFile(text(exporting::fileName(s_.name, s_.format))))});
        return out;
    }
    for (const auto& track : data_.tracks) {
        const bool wanted = s_.origin == Origin::allTracks
            || (s_.origin == Origin::marked && data_.marked.count(track.id) > 0)
            || (s_.origin == Origin::track && track.id == s_.track);
        if (wanted) {
            const auto file = exporting::trackFileName(s_.name, track.number, bytes(track.name), s_.format);
            out.push_back({track.id, toPath(target.getChildFile(text(file)))});
        }
    }
    return out;
}

int ExportWindow::existing() const
{
    if (forcedExisting_) {
        return *forcedExisting_;
    }
    int count = 0;
    for (const auto& item : items()) {
        const auto path = item.file.u8string();
        count += juce::File{text(std::string{path.begin(), path.end()})}.exists() ? 1 : 0;
    }
    return count;
}

bool ExportWindow::ready() const
{
    return name().isNotEmpty() && seconds() > 0.0 && !items().empty() && data_.endBeats > 0.0;
}

juce::String ExportWindow::status() const
{
    if (error_.isNotEmpty()) {
        return error_;
    }
    if (data_.endBeats <= 0.0) {
        return utf8("A timeline está vazia.");
    }
    if (name().isEmpty()) {
        return utf8("Dê um nome ao arquivo.");
    }
    if (seconds() <= 0.0) {
        return utf8("O fim precisa vir depois do início.");
    }
    const int files = static_cast<int>(items().size());
    if (files == 0) {
        return utf8("Não há faixas para exportar.");
    }
    if (const int found = existing(); found > 0) {
        return found == 1 ? utf8("Já existe um arquivo com este nome nesta pasta.")
                          : utf8("Já existem ") + juce::String{found} + " arquivos com estes nomes nesta pasta.";
    }
    const auto size = exporting::formatMegabytes(exporting::estimatedMegabytes(encoding(), seconds(), files));
    return (files > 1 ? juce::String{files} + " arquivos, " : juce::String{})
           + text(exporting::formatDuration(seconds()) + ", cerca de " + size);
}

void ExportWindow::changed()
{
    error_.clear();
    body_->arrange();  // duração, extensão e pasta acompanham o que se digita
    refresh();
}

void ExportWindow::refresh()
{
    const bool setup = stage_ == Stage::setup;
    viewport_.setVisible(setup);
    cancel_.setVisible(setup);
    export_.setVisible(setup);
    stop_.setVisible(stage_ == Stage::running);
    again_.setVisible(stage_ == Stage::done);
    reveal_.setVisible(stage_ == Stage::done);
    finish_.setVisible(stage_ == Stage::done);
    if (setup) {
        const int height = body_->arrange();
        body_->setSize(kWidth - 2, height);
        const auto label = existing() > 0 ? juce::String{"Substituir"} : juce::String{"Exportar"};
        export_.setParts({KeyButton::Part::ofText(label)});
        export_.setRole(ready() ? KeyButton::Role::solid : KeyButton::Role::disabled);
    }
    if (auto* parent = getParentComponent()) {
        parent->resized();  // a altura muda com o conteúdo
    } else {
        fit(10000);
    }
    resized();
    repaint();
}

void ExportWindow::fit(int maxHeight)
{
    int wanted = kTitle + 2;
    switch (stage_) {
        case Stage::setup: wanted += body_->getHeight() + kFooter; break;
        case Stage::running: wanted += 126; break;
        case Stage::done: wanted += progress_.overPoints > 0 ? 169 : 119; break;
    }
    setSize(kWidth, std::min(wanted, std::max(240, maxHeight)));
}

void ExportWindow::openList(Select& select)
{
    closeList();
    select.open = true;
    select.repaint();
    struct Catcher : juce::Component {
        std::function<void()> down;
        void mouseDown(const juce::MouseEvent&) override { down(); }
    };
    auto catcher = std::make_unique<Catcher>();
    catcher->down = [safe = juce::Component::SafePointer<ExportWindow>{this}] {
        juce::MessageManager::callAsync([safe] {
            if (safe != nullptr) {
                safe->closeList();
            }
        });
    };
    catcher_ = std::move(catcher);
    addAndMakeVisible(*catcher_);
    catcher_->setBounds(getLocalBounds());
    list_ = std::make_unique<Options>(select.options, select.selected,
                                      [safe = juce::Component::SafePointer<ExportWindow>{this}, &select](int index) {
                                          // a lista se apaga: fora do próprio clique
                                          juce::MessageManager::callAsync([safe, &select, index] {
                                              if (safe != nullptr) {
                                                  safe->closeList();
                                                  select.onPick(index);
                                              }
                                          });
                                      });
    const auto anchor = getLocalArea(&select, select.getLocalBounds());
    const int width = list_->preferredWidth(anchor.getWidth());
    const int height = list_->preferredHeight();
    int y = anchor.getBottom() + 4;
    if (y + height > getHeight() - 4) {
        y = std::max(4, anchor.getY() - 4 - height);
    }
    addAndMakeVisible(*list_);
    list_->setBounds(anchor.getRight() - width, y, width, height);
}

void ExportWindow::closeList()
{
    list_.reset();
    catcher_.reset();
    for (auto* select : {&body_->origin, &body_->bits, &body_->kbps, &body_->rate}) {
        select->open = false;
        select->repaint();
    }
}

void ExportWindow::chooseFolder()
{
    const auto start = folder().isDirectory() ? folder() : folder().getParentDirectory();
    chooser_ = std::make_unique<juce::FileChooser>(utf8("Pasta da exportação"), start);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this](const juce::FileChooser& chosen) {
                              const auto picked = chosen.getResult();
                              if (picked == juce::File{}) {
                                  return;
                              }
                              s_.folder = picked == data_.folder ? std::string{} : bytes(picked.getFullPathName());
                              changed();
                          });
}

void ExportWindow::startExport()
{
    if (exporter_ == nullptr || !ready()) {
        return;
    }
    closeList();
    ExportRequest request;
    request.items = items();
    request.overwrite = existing() > 0;  // o botão dizia "Substituir"
    request.tail = s_.tail;
    request.normalise = s_.normalise;
    request.encoding = encoding();
    request.fromBeat = fromBeats();
    if (s_.range != Range::project) {
        request.toBeat = toBeats();
    }

    // lembrados no projeto; o nome igual ao do projeto continua acompanhando o projeto
    auto remembered = s_;
    if (remembered.name == bytes(data_.projectName)) {
        remembered.name.clear();
    }
    exporter_->setSettings(exporting::toText(remembered));

    const auto target = folder();
    const bool created = !target.isDirectory() && target.createDirectory().wasOk();
    const auto started = exporter_->start(request);
    if (!started.ok()) {
        if (created) {
            target.deleteFile();  // só se vazia
        }
        error_ = text(started.error().message);
        refresh();
        return;
    }
    running_ = std::move(request.items);
    progress_ = {};
    progress_.state = ExportProgress::State::running;
    startedAt_ = juce::Time::getMillisecondCounter();
    error_.clear();
    stage_ = Stage::running;
    refresh();
    grabKeyboardFocus();
    startTimer(kTickMs);
}

void ExportWindow::timerCallback()
{
    stopTimer();
    if (stage_ != Stage::running || exporter_ == nullptr) {
        return;
    }
    const auto progress = exporter_->step();
    if (progress.state == ExportProgress::State::running) {
        progress_ = progress;
        repaint();
        startTimer(kTickMs);  // contado a partir daqui: a janela atende cliques entre um passo e outro
        return;
    }
    finished(progress);
}

void ExportWindow::finished(const ExportProgress& progress)
{
    progress_ = progress;
    if (progress.state == ExportProgress::State::done) {
        stage_ = Stage::done;
    } else {
        stage_ = Stage::setup;
        error_ = text(progress.error.empty() ? std::string{"exportação interrompida"} : progress.error);
    }
    forcedExisting_.reset();
    refresh();
}

void ExportWindow::cancelExport()
{
    abort();
    stage_ = Stage::setup;
    refresh();
}

void ExportWindow::abort()
{
    stopTimer();
    if (stage_ == Stage::running && exporter_ != nullptr) {
        exporter_->cancel();
        stage_ = Stage::setup;
    }
}

void ExportWindow::escape()
{
    if (list_ != nullptr) {
        closeList();
    } else if (stage_ == Stage::running) {
        cancelExport();
    } else if (onClose) {
        onClose();
    }
}

void ExportWindow::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie"));
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour(token("controle"));
    g.fillRect(getLocalBounds().removeFromTop(kTitle + 1));
    g.setColour(token("texto"));
    g.setFont(fonts::title(15.0f));
    const char* title = stage_ == Stage::setup ? "Exportar áudio" : stage_ == Stage::running ? "Exportando" : "Exportação pronta";
    g.drawText(utf8(title), 13, 1, getWidth() - 60, kTitle, juce::Justification::centredLeft, false);

    const int width = getWidth() - 2 - 2 * kSide;
    const int left = 1 + kSide;
    if (stage_ == Stage::setup) {
        const juce::Rectangle<int> footer{1, getHeight() - kFooter, getWidth() - 2, kFooter - 1};
        g.setColour(token("superficie-2"));
        g.fillRect(footer);
        g.setColour(token("borda"));
        g.fillRect(footer.withHeight(1));
        int x = left;
        const bool warn = error_.isNotEmpty() || existing() > 0;
        if (warn) {
            drawIcon(g, Icon::warning, {static_cast<float>(x), footer.getCentreY() - 7.0f, 14.0f, 14.0f}, token("aviso"));
            x += 22;
        }
        const int right = cancel_.getX() - 8;
        juce::Rectangle<int> area{x, footer.getY() + 1, right - x, footer.getHeight() - 1};
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(status(), area, juce::Justification::centredLeft, 3, 1.0f);
    } else if (stage_ == Stage::running) {
        const int top = kTitle + 22;
        const int index = juce::jlimit(0, std::max(0, static_cast<int>(running_.size()) - 1), progress_.item);
        juce::String current;
        if (!running_.empty()) {
            const auto path = running_[static_cast<std::size_t>(index)].file.filename().u8string();
            current = text(std::string{path.begin(), path.end()});
        }
        const int percent = juce::roundToInt(progress_.fraction * 100.0);
        drawLine(g, current, 14.0f, 600, "texto", {left, top, width - 80, 24});
        drawLine(g, juce::String{percent} + "%", 20.0f, 600, "texto", {left + width - 80, top, 80, 24},
                 juce::Justification::centredRight);
        const juce::Rectangle<float> bar{static_cast<float>(left), static_cast<float>(top + 36), static_cast<float>(width), 8.0f};
        g.setColour(token("campo"));
        g.fillRoundedRectangle(bar, 2.0f);
        g.setColour(token("lampada"));
        g.fillRect(bar.withWidth(bar.getWidth() * static_cast<float>(progress_.fraction)));
        juce::String remaining = "Calculando o tempo";
        if (running_.size() > 1) {
            remaining = "Arquivo " + juce::String{index + 1} + " de " + juce::String{static_cast<int>(running_.size())};
        } else if (progress_.fraction > 0.05) {
            const double elapsed = (juce::Time::getMillisecondCounter() - startedAt_) / 1000.0;
            const auto left_ = juce::roundToInt(elapsed * (1.0 - progress_.fraction) / progress_.fraction);
            remaining = "Faltam cerca de " + juce::String{std::max(1, left_)} + " s";
        }
        drawLine(g, remaining, 13.0f, 400, "texto-apoio", {left, top + 56, width - 120, 30});
    } else {
        const int top = kTitle + 20;
        juce::String made;
        juce::String where;
        if (!running_.empty()) {
            const auto path = running_.front().file.u8string();
            const juce::File first{text(std::string{path.begin(), path.end()})};
            where = first.getParentDirectory().getFullPathName();
            made = running_.size() > 1
                ? juce::String{static_cast<int>(running_.size())} + " arquivos exportados"
                : first.getFileName() + ", " + text(exporting::formatMegabytes(static_cast<double>(progress_.bytes) / 1e6));
        }
        drawIcon(g, Icon::check, {static_cast<float>(left), top + 9.0f, 22.0f, 22.0f}, token("ok"));
        drawLine(g, made, 14.0f, 600, "texto", {left + 34, top, width - 34, 20});
        drawLine(g, where, 12.0f, 400, "texto-apoio", {left + 34, top + 23, width - 34, 18});
        if (progress_.overPoints > 0) {
            const juce::Rectangle<int> box{left, top + 50, width, 36};
            g.setColour(token("aviso-fundo"));
            g.fillRoundedRectangle(box.toFloat(), 2.0f);
            drawIcon(g, Icon::warning, {box.getX() + 11.0f, box.getCentreY() - 7.0f, 14.0f, 14.0f}, token("aviso"));
            const auto points = juce::String{progress_.overPoints} + (progress_.overPoints == 1 ? " ponto" : " pontos");
            const bool tracks = !running_.empty() && running_.front().track;
            g.setColour(token("texto"));
            g.setFont(fonts::text(13.0f, 400));
            g.drawFittedText("O pico passou de 0 dB em " + points + " e pode distorcer. "
                                 + utf8(tracks ? "Abaixe a faixa ou ligue Normalizar." : "Abaixe o Master ou ligue Normalizar."),
                             box.withTrimmedLeft(35).withTrimmedRight(11), juce::Justification::centredLeft, 2, 1.0f);
        }
    }
    g.setColour(token("texto-apoio"));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 4.0f, 1.0f);
}

void ExportWindow::resized()
{
    close_.setBounds(getWidth() - 34, 4, 30, 26);
    const bool setup = stage_ == Stage::setup;
    viewport_.setBounds(1, kTitle + 1, getWidth() - 2, std::max(0, getHeight() - kTitle - 2 - (setup ? kFooter : 0)));
    const int right = getWidth() - 1 - kSide;
    const int footerY = getHeight() - kFooter + 13;
    export_.setBounds(right - export_.preferredWidth(), footerY, export_.preferredWidth(), 30);
    cancel_.setBounds(export_.getX() - 8 - cancel_.preferredWidth(), footerY, cancel_.preferredWidth(), 30);
    stop_.setBounds(right - stop_.preferredWidth(), kTitle + 22 + 56, stop_.preferredWidth(), 30);
    const int bottom = getHeight() - 51;
    finish_.setBounds(right - finish_.preferredWidth(), bottom, finish_.preferredWidth(), 30);
    reveal_.setBounds(finish_.getX() - 8 - reveal_.preferredWidth(), bottom, reveal_.preferredWidth(), 30);
    again_.setBounds(reveal_.getX() - 8 - again_.preferredWidth(), bottom, again_.preferredWidth(), 30);
}

void ExportWindow::applyPreview(Preview preview)
{
    const auto run = [this](Origin origin, Stage stage) {
        s_.origin = origin;
        running_ = items();
        stage_ = stage;
        progress_.state = ExportProgress::State::running;
    };
    switch (preview) {
        case Preview::setup:
        case Preview::originList: break;
        case Preview::mp3: s_.format = Format::mp3; break;
        case Preview::cd:
            s_.bits = 16;
            s_.sampleRate = 44100;
            s_.range = Range::loop;
            break;
        case Preview::choose: s_.range = Range::custom; break;
        case Preview::exists: forcedExisting_ = 1; break;
        case Preview::tracks:
            s_.origin = Origin::allTracks;
            s_.format = Format::flac;
            break;
        case Preview::running:
            run(Origin::allTracks, Stage::running);
            progress_.fraction = 0.42;
            progress_.item = 2;
            break;
        case Preview::done:
            run(Origin::master, Stage::done);
            progress_.bytes = 21600000;
            progress_.overPoints = 2;
            break;
        case Preview::failed: error_ = utf8("não foi possível gravar o arquivo (disco cheio?)"); break;
    }
    refresh();
    if (preview == Preview::originList) {
        openList(body_->origin);
    }
}
}  // namespace daw::ui
