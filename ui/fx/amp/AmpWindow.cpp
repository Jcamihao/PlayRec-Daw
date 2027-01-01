#include "ui/fx/amp/AmpWindow.h"

#include "core/NoiseGate.h"
#include "engine/Backend.h"
#include "ui/fx/AmpModels.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/timeline/TimelineDraw.h"

#include <cstring>
#include <map>
#include <vector>

namespace daw::ui {
namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
juce::String utf8(const std::string& text) { return juce::String::fromUTF8(text.c_str()); }

// Áreas do desenho (900x480).
const juce::Rectangle<float> kClose{867.0f, 3.0f, 28.0f, 24.0f};
const juce::Rectangle<float> kPower{9.0f, 38.0f, 96.0f, 24.0f};
const juce::Rectangle<float> kPrevious{122.0f, 38.0f, 26.0f, 24.0f};
const juce::Rectangle<float> kPreset{153.0f, 38.0f, 210.0f, 24.0f};
const juce::Rectangle<float> kNext{368.0f, 38.0f, 26.0f, 24.0f};
const juce::Rectangle<float> kDefaults{746.0f, 38.0f, 112.0f, 24.0f};
const juce::Rectangle<float> kMenu{863.0f, 38.0f, 28.0f, 24.0f};
const juce::Rectangle<float> kSearch{9.0f, 69.0f, 230.0f, 28.0f};
const juce::Rectangle<float> kList{9.0f, 103.0f, 230.0f, 318.0f};
const juce::Rectangle<float> kLoad{9.0f, 427.0f, 142.0f, 26.0f};
const juce::Rectangle<float> kFolder{157.0f, 427.0f, 82.0f, 26.0f};
const juce::Rectangle<float> kBox{245.0f, 69.0f, 646.0f, 48.0f};
const juce::Rectangle<float> kResponse{245.0f, 123.0f, 374.0f, 216.0f};
const juce::Rectangle<float> kInput{625.0f, 123.0f, 266.0f, 216.0f};
const juce::Rectangle<float> kCancel{803.0f, 80.0f, 79.0f, 26.0f};
const juce::Rectangle<float> kGate{794.0f, 128.0f, 92.0f, 22.0f};  // canto do desenho da entrada
constexpr int kKnobTop = 345, kKnobW = 103, kKnobH = 106;

// Botões dentro da caixa do modelo, da direita para a esquerda.
struct BoxButtons {
    juce::Rectangle<float> previous, next, action, remove;  // action: "Carregar .nam" ou "Procurar"
};

BoxButtons boxButtons(fx::IrState state)
{
    BoxButtons b;
    const float y = kBox.getY() + 11.0f;
    float right = kBox.getRight() - 9.0f;
    if (state != fx::IrState::empty) {
        b.remove = {right - 88.0f, y, 88.0f, 26.0f};
        right -= 88.0f + 11.0f;
    }
    const bool arrows = state == fx::IrState::loaded || state == fx::IrState::invalid;
    if (!arrows) {
        const float width = state == fx::IrState::empty ? 110.0f : 73.0f;
        b.action = {right - width, y, width, 26.0f};
        right -= width + 11.0f;
    }
    if (arrows) {
        b.next = {right - 26.0f, y, 26.0f, 26.0f};
        b.previous = {b.next.getX() - 11.0f - 26.0f, y, 26.0f, 26.0f};
    }
    return b;
}

// "Só amp" ou "Amp e gab." de cada arquivo, lido dos metadados uma vez por versão do arquivo.
juce::String gearOf(const juce::File& file)
{
    static std::map<juce::String, std::pair<juce::int64, juce::String>> cache;
    const auto stamp = file.getLastModificationTime().toMilliseconds();
    auto& entry = cache[file.getFullPathName()];
    if (entry.first != stamp) {
        const auto json = juce::JSON::parse(file);
        const auto gear = json["metadata"]["gear_type"];
        entry = {stamp, utf8(nam::gearMeta(gear.isString() ? gear.toString().toStdString() : std::string{}))};
    }
    return entry.second;
}
}  // namespace

// Lista com um título por grupo (subpasta). Clique carrega o modelo.
class AmpWindow::List : public juce::Component {
public:
    struct Row {
        bool header = false;
        juce::String text, meta;
        juce::File file;
        bool current = false, missing = false, invalid = false;
    };

    std::function<void(const juce::File&)> onPick;

    void set(std::vector<Row> rows, const juce::String& nothing)
    {
        rows_ = std::move(rows);
        nothing_ = nothing;
        int h = 4;
        for (const auto& row : rows_) {
            h += heightOf(row);
        }
        const auto* view = findParentComponentOfClass<juce::Viewport>();
        setSize(getWidth(), std::max(h, view != nullptr ? view->getHeight() : h));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        if (rows_.empty()) {
            g.setColour(token("texto-apoio"));
            g.setFont(fonts::text(12.0f, 400));
            g.drawFittedText(nothing_, {12, 24, getWidth() - 24, 40}, juce::Justification::centredTop, 2);
            return;
        }
        float y = 0.0f;
        for (const auto& row : rows_) {
            const juce::Rectangle<float> r{3.0f, y, static_cast<float>(getWidth()) - 6.0f, static_cast<float>(heightOf(row))};
            y = r.getBottom();
            if (row.header) {
                draw::drawText(g, row.text, r.withTrimmedLeft(8.0f), fonts::text(11.0f, 600), token("texto-apoio"),
                               juce::Justification::centredLeft);
                continue;
            }
            if (row.current) {
                g.setColour(token("controle-ativo"));
                g.fillRoundedRectangle(r, 1.0f);
                mark(g, row, {r.getX() + 8.0f, r.getCentreY() - 6.0f});
            }
            const auto metaFont = fonts::text(11.0f, 400);
            const float metaW = metaFont.getStringWidthFloat(row.meta);
            draw::drawText(g, row.meta, {r.getRight() - 8.0f - metaW - 2.0f, r.getY(), metaW + 2.0f, r.getHeight()}, metaFont,
                           token(row.current ? "texto" : "texto-apoio"), juce::Justification::centredRight);
            draw::drawText(g, row.text, {r.getX() + 27.0f, r.getY(), r.getWidth() - 41.0f - metaW, r.getHeight()},
                           fonts::text(12.0f, row.current ? 600 : 400), token("texto"), juce::Justification::centredLeft);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        float y = 0.0f;
        for (const auto& row : rows_) {
            const float bottom = y + static_cast<float>(heightOf(row));
            if (e.position.y >= y && e.position.y < bottom) {
                if (!row.header && !row.current && !e.mouseWasDraggedSinceMouseDown() && onPick) {
                    onPick(row.file);
                }
                return;
            }
            y = bottom;
        }
    }

private:
    static int heightOf(const Row& row) { return row.header ? 20 : 26; }

    static void mark(juce::Graphics& g, const Row& row, juce::Point<float> at)
    {
        const char* path = "M1.5 6.5 4.5 9.5 10.5 2.5";
        const char* colour = "texto";
        if (row.missing) {
            path = "M6 1 11.5 11H.5zM6 4.5v3M6 9v.2";
            colour = "aviso";
        } else if (row.invalid) {
            path = "M6 .5a5.5 5.5 0 1 0 0 11 5.5 5.5 0 0 0 0-11zM6 3.5v3M6 8.8v.2";
            colour = "gravacao";
        }
        g.setColour(token(colour));
        g.strokePath(juce::Drawable::parseSVGPath(path),
                     juce::PathStrokeType{1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded},
                     juce::AffineTransform::translation(at.x, at.y));
    }

    std::vector<Row> rows_;
    juce::String nothing_;
};

AmpWindow::AmpWindow(Backend& backend, Id effect, const fx::Spec& spec)
    : FxGlue(backend, effect, spec, true, false), list_(std::make_unique<List>())
{
    search_.setFont(fonts::text(12.0f, 500));
    search_.setTextToShowWhenEmpty("Buscar modelo", token("texto-apoio"));
    search_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::textColourId, token("texto"));
    search_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    search_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    search_.setJustification(juce::Justification::centredLeft);
    search_.setIndents(0, 0);
    search_.onTextChange = [this] { fillList(); };
    search_.onEscapeKey = [this] { search_.clear(); fillList(); grabKeyboardFocus(); };
    addAndMakeVisible(search_);
    view_.setViewedComponent(list_.get(), false);
    view_.setScrollBarsShown(true, false);
    view_.setScrollBarThickness(8);
    addAndMakeVisible(view_);
    list_->onPick = [this](const juce::File& file) { setFile(file); };
    setSize(kWidth, kHeight);
    reloadList();
    refresh();
    startTimerHz(30);
}

AmpWindow::~AmpWindow() = default;

void AmpWindow::reloadList()
{
    library_ = libraryModels();
    fillList();
}

void AmpWindow::fillList()
{
    const auto root = ampLibrary().getFullPathName().toStdString();
    const juce::File current{utf8(shownPath())};
    std::vector<nam::ModelItem> items;
    for (const auto& file : library_) {
        if (const auto item = nam::makeItem(root, file.getFullPathName().toStdString())) {
            items.push_back(*item);
        }
    }
    // modelo da biblioteca que sumiu: continua na lista, marcado
    if (irState_ != fx::IrState::empty && nam::indexOf(items, irPath_) < 0) {
        if (const auto item = nam::makeItem(root, irPath_)) {
            items.push_back(*item);
            items = nam::ordered(items);
        }
    }
    const auto query = search_.getText().trim();
    std::vector<List::Row> rows;
    std::string group;
    for (const auto& item : nam::search(items, query.toStdString())) {
        if (item.group != group) {
            group = item.group;
            rows.push_back({true, utf8(group), {}, {}});
        }
        List::Row row;
        row.text = utf8(item.name);
        row.file = juce::File{utf8(item.path)};
        row.current = !shownPath().empty() && row.file == current;
        row.missing = row.current && !loading() && irState_ == fx::IrState::missing;
        row.invalid = row.current && !loading() && irState_ == fx::IrState::invalid;
        row.meta = row.missing ? utf8("Ausente") : row.invalid ? utf8("Inv\xc3\xa1lido") : gearOf(row.file);
        rows.push_back(row);
    }
    list_->setSize(view_.getWidth(), list_->getHeight());
    list_->set(std::move(rows), query.isEmpty() ? utf8("Nenhum modelo na pasta")
                                                : utf8("Nenhum modelo com \xe2\x80\x9c") + query + utf8("\xe2\x80\x9d"));
}

void AmpWindow::readExtra()
{
    // refresh() lê o arquivo depois daqui: a lista acompanha no desenho seguinte
    const auto key = shownPath() + '|' + std::to_string(static_cast<int>(irState_)) + (loading() ? "c" : "");
    if (key != listed_) {
        listed_ = key;
        fillList();
    }
}

void AmpWindow::timerCallback()
{
    if (isShowing() && ++ticks_ % 60 == 0) {  // arquivos novos na pasta aparecem em 2 s
        reloadList();
    }
    FxGlue::timerCallback();
}

void AmpWindow::resized()
{
    search_.setBounds(35, 71, 201, 24);
    view_.setBounds(kList.toNearestInt());
    for (std::size_t i = 0; i < knobs_.size(); ++i) {
        knobs_[i]->setBounds(245 + static_cast<int>(i) * (kKnobW + 6), kKnobTop, kKnobW, kKnobH);
    }
}

void AmpWindow::paintModel(juce::Graphics& g) const
{
    if (loading()) {
        paintLoading(g);
        return;
    }
    const bool empty = irState_ == fx::IrState::empty;
    const bool loaded = irState_ == fx::IrState::loaded;
    const bool missing = irState_ == fx::IrState::missing;
    const auto buttons = boxButtons(irState_);
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(kBox, 1.0f);
    if (!empty && !loaded) {
        g.setColour(token(missing ? "aviso" : "gravacao"));
        g.drawRoundedRectangle(kBox.reduced(0.5f), 1.0f, 1.0f);
    }

    const char* path = "M1.5 2h13v10.5h-13zM1.5 5.5h13M4 3.75v.2M6.5 3.75v.2M9 3.75v.2M4.5 8v2M8 8v2M11.5 8v2";
    const char* colour = "texto";
    if (missing) {
        path = "M7 1.5 13 12.3H1zM7 5.6v3M7 10.5v.2";
        colour = "aviso";
    } else if (irState_ == fx::IrState::invalid) {
        path = "M8 1.5a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13zM8 4.8v4M8 11.3v.2";
        colour = "gravacao";
    }
    g.setColour(token(colour));
    g.strokePath(juce::Drawable::parseSVGPath(path),
                 juce::PathStrokeType{1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded},
                 juce::AffineTransform::translation(kBox.getX() + 13.0f, kBox.getCentreY() - 7.0f));

    const auto button = [&g](juce::Rectangle<float> r, const juce::String& text, bool strong = false) {
        g.setColour(token(strong ? "controle-ativo" : "controle"));
        g.fillRoundedRectangle(r, 1.0f);
        draw::drawText(g, text, r, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
    };
    const float x = kBox.getX() + 40.0f;
    if (empty) {
        draw::drawText(g, "Nenhum modelo", {x, kBox.getY(), 300.0f, kBox.getHeight()}, fonts::text(14.0f, 600), token("texto"),
                       juce::Justification::centredLeft);
        button(buttons.action, "Carregar .nam");
        return;
    }
    const juce::File file{utf8(irPath_)};
    const float width = (missing ? buttons.action : buttons.previous).getX() - x - 11.0f;
    draw::drawText(g, file.getFileName(), {x, kBox.getY() + 7.0f, width, 17.0f}, fonts::text(14.0f, 600), token("texto"),
                   juce::Justification::centredLeft);
    const juce::String detail = loaded ? utf8(irDetail_)
                                : missing ? utf8("N\xc3\xa3o est\xc3\xa1 mais em ") + file.getParentDirectory().getFullPathName()
                                          : utf8("O arquivo n\xc3\xa3o \xc3\xa9 um modelo NAM que o app consiga ler.");
    draw::drawText(g, detail, {x, kBox.getY() + 26.0f, width, 15.0f}, fonts::text(12.0f, 400), token("texto-apoio"),
                   juce::Justification::centredLeft);
    button(buttons.remove, {});
    g.setColour(token("texto"));
    const float cx = buttons.remove.getX() + 17.0f, cy = buttons.remove.getCentreY();
    g.drawLine(cx - 3.5f, cy - 3.5f, cx + 3.5f, cy + 3.5f, 1.6f);
    g.drawLine(cx + 3.5f, cy - 3.5f, cx - 3.5f, cy + 3.5f, 1.6f);
    draw::drawText(g, "Remover", buttons.remove.withTrimmedLeft(27.0f), fonts::text(12.0f, 600), token("texto"),
                   juce::Justification::centredLeft);
    for (const bool forward : {false, true}) {
        if (missing) {
            break;
        }
        const auto r = forward ? buttons.next : buttons.previous;
        button(r, {});
        juce::Path chevron;
        const float dx = forward ? 1.5f : -1.5f;
        chevron.startNewSubPath(r.getCentreX() - dx, r.getCentreY() - 3.0f);
        chevron.lineTo(r.getCentreX() + dx, r.getCentreY());
        chevron.lineTo(r.getCentreX() - dx, r.getCentreY() + 3.0f);
        g.setColour(token("texto"));
        g.strokePath(chevron, juce::PathStrokeType{1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    }
    if (missing) {
        button(buttons.action, "Procurar", true);
    }
}

// Caixa do modelo enquanto carrega: nome, porcentagem, Cancelar e a barra embaixo.
void AmpWindow::paintLoading(juce::Graphics& g) const
{
    g.setColour(token("superficie-2"));
    g.fillRoundedRectangle(kBox, 1.0f);
    g.setColour(token("texto"));
    g.strokePath(juce::Drawable::parseSVGPath(
                     "M1.5 2h13v10.5h-13zM1.5 5.5h13M4 3.75v.2M6.5 3.75v.2M9 3.75v.2M4.5 8v2M8 8v2M11.5 8v2"),
                 juce::PathStrokeType{1.5f}, juce::AffineTransform::translation(kBox.getX() + 13.0f, kBox.getCentreY() - 7.0f));
    const float x = kBox.getX() + 40.0f;
    const float width = kCancel.getX() - x - 11.0f;
    draw::drawText(g, juce::File{utf8(loadPath_)}.getFileName(), {x, kBox.getY() + 7.0f, width, 17.0f}, fonts::text(14.0f, 600),
                   token("texto"), juce::Justification::centredLeft);
    draw::drawText(g, "Carregando, " + juce::String(loadPercent_) + "%", {x, kBox.getY() + 26.0f, width, 15.0f},
                   fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    g.setColour(token("controle"));
    g.fillRoundedRectangle(kCancel, 1.0f);
    draw::drawText(g, "Cancelar", kCancel, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
    g.setColour(token("visor"));
    g.fillRect(kBox.getX(), kBox.getBottom() - 4.0f, kBox.getWidth(), 4.0f);
    g.setColour(token("lampada"));
    g.fillRect(kBox.getX(), kBox.getBottom() - 4.0f, kBox.getWidth() * static_cast<float>(loadPercent_) / 100.0f, 4.0f);
}

void AmpWindow::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour(token("superficie"));
    g.fillRect(bounds);
    g.setColour(token("controle"));
    g.fillRect(bounds.withHeight(31.0f));

    const auto chipFont = fonts::text(12.0f, 700);
    const juce::Rectangle<float> chip{9.0f, 6.0f, chipFont.getStringWidthFloat(trackLabel_) + 14.0f, 20.0f};
    g.setColour(trackFill_);
    g.fillRect(chip);
    draw::drawText(g, trackLabel_, chip, chipFont, trackInk_, juce::Justification::centred);
    draw::drawText(g, utf8(spec_.title), {chip.getRight() + 9.0f, 0.0f, 300.0f, 31.0f}, fonts::title(15.0f), token("texto"),
                   juce::Justification::centredLeft);
    draw::drawText(g, utf8("\xc3\x97"), kClose, fonts::text(18.0f, 700), token("texto"), juce::Justification::centred);

    const auto button = [&g](juce::Rectangle<float> r, const juce::String& text) {
        g.setColour(token("controle"));
        g.fillRoundedRectangle(r, 1.0f);
        draw::drawText(g, text, r, fonts::text(12.0f, 600), token("texto"), juce::Justification::centred);
    };
    const auto chevron = [&g](juce::Point<float> c, float dx, float dy) {  // para o lado (dx) ou para baixo (dy)
        juce::Path path;
        path.startNewSubPath(c.x - dx - dy * 2.0f, c.y - dy - dx * 2.0f);
        path.lineTo(c.x + dx, c.y + dy);
        path.lineTo(c.x - dx + dy * 2.0f, c.y - dy + dx * 2.0f);
        g.setColour(token("texto"));
        g.strokePath(path, juce::PathStrokeType{1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded});
    };

    g.setColour(token(on_ ? "ligado" : "controle"));
    g.fillRoundedRectangle(kPower, 1.0f);
    g.setColour(token(on_ ? "lampada" : "controle-ativo"));
    g.fillRect(kPower.withTop(kPower.getBottom() - 2.0f));
    const auto ink = token(on_ ? "ligado-texto" : "texto");
    g.setColour(ink);
    const juce::Rectangle<float> dot{kPower.getX() + 22.0f, kPower.getCentreY() - 5.5f, 11.0f, 11.0f};
    on_ ? g.fillEllipse(dot) : g.drawEllipse(dot.reduced(1.0f), 2.0f);
    draw::drawText(g, on_ ? "Ligado" : "Desligado", kPower.withTrimmedLeft(40.0f), fonts::text(12.0f, 600), ink,
                   juce::Justification::centredLeft);
    g.setColour(token("controle-ativo"));
    g.fillRect(113.0f, 40.0f, 1.0f, 20.0f);

    button(kPrevious, {});
    chevron(kPrevious.getCentre(), -1.5f, 0.0f);
    button(kNext, {});
    chevron(kNext.getCentre(), 1.5f, 0.0f);
    const bool defaults = matches(false);
    button(kPreset, {});
    draw::drawText(g, defaults || !preset_ ? utf8("Padr\xc3\xa3o") : utf8(spec_.presetName), kPreset.withTrimmedLeft(9.0f),
                   fonts::text(12.0f, 600), token("texto"), juce::Justification::centredLeft);
    if (!matches(preset_) && !defaults) {
        draw::drawText(g, "alterado", kPreset.withTrimmedRight(27.0f), fonts::text(12.0f, 500), token("texto-apoio"),
                       juce::Justification::centredRight);
    }
    chevron({kPreset.getRight() - 14.0f, kPreset.getCentreY()}, 0.0f, 1.5f);
    button(kDefaults, utf8("Voltar ao padr\xc3\xa3o"));
    button(kMenu, utf8("\xc2\xb7\xc2\xb7\xc2\xb7"));

    g.setColour(token("campo"));
    g.fillRoundedRectangle(kSearch, 1.0f);
    g.setColour(token("controle-ativo"));
    g.drawRoundedRectangle(kSearch.reduced(0.5f), 1.0f, 1.0f);
    g.setColour(token("texto-apoio"));
    g.drawEllipse(17.0f, 77.0f, 9.0f, 9.0f, 1.4f);
    g.drawLine(24.5f, 84.5f, 27.5f, 87.5f, 1.4f);
    g.setColour(token("visor"));
    g.fillRoundedRectangle(kList, 1.0f);
    button(kLoad, "Carregar .nam");
    button(kFolder, "Abrir pasta");

    paintModel(g);

    if (loading()) {
        g.setColour(token("visor"));
        g.fillRect(kResponse);
        draw::drawText(g, "Carregando, " + juce::String(loadPercent_) + "%", kResponse.withTrimmedTop(84.0f).withHeight(20.0f),
                       fonts::text(14.0f, 600), token("texto"), juce::Justification::centred);
        draw::drawText(g, utf8("O som passa limpo at\xc3\xa9 terminar."), kResponse.withTrimmedTop(109.0f).withHeight(18.0f),
                       fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centred);
    } else if (irState_ == fx::IrState::loaded) {
        fxgraph::ampResponse(g, kResponse, response_, valueOf("bass"), valueOf("mid"), valueOf("treble"), on_);
    } else {
        g.setColour(token("visor"));
        g.fillRect(kResponse);
        const bool empty = irState_ == fx::IrState::empty;
        const auto title = utf8(empty ? "Sem modelo"
                                      : irState_ == fx::IrState::missing ? "Modelo n\xc3\xa3o encontrado" : "Modelo inv\xc3\xa1lido");
        const auto body = utf8(empty ? "O som passa limpo. Carregue um .nam ou escolha da lista."
                               : irState_ == fx::IrState::invalid
                                   ? "O app n\xc3\xa3o conseguiu ler este arquivo. O som passa limpo."
                                   : "O som passa limpo. Os ajustes est\xc3\xa3o guardados.");
        draw::drawText(g, title, kResponse.withTrimmedTop(84.0f).withHeight(20.0f), fonts::text(14.0f, 600), token("texto"),
                       juce::Justification::centred);
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(12.0f, 400));
        g.drawFittedText(body, kResponse.reduced(14.0f, 0.0f).withTrimmedTop(109.0f).withHeight(36.0f).toNearestInt(),
                         juce::Justification::centredTop, 2);
    }
    // parado (sem sinal) conta como fechado
    const bool open = meter_.inDb > -100.0 && meter_.reductionDb > -3.0;
    fxgraph::ampGate(g, kInput, history_, meter_.inDb, valueOf("gate"), open, on_);
    const bool gated = valueOf("gate") > NoiseGate::kOffDb;
    g.setColour(token(gated ? "ligado" : "controle"));
    g.fillRoundedRectangle(kGate, 1.0f);
    g.setColour(token(gated ? "lampada" : "controle-ativo"));
    g.fillRect(kGate.withTop(kGate.getBottom() - 2.0f));
    draw::drawText(g, gated ? "Gate ligado" : "Gate desligado", kGate, fonts::text(11.0f, 600),
                   token(gated ? "ligado-texto" : "texto"), juce::Justification::centred);

    bool automated = false;
    for (const auto& knob : knobs_) {
        automated = automated || knob->automated();
    }
    draw::drawText(g,
                   automated ? utf8("Bot\xc3\xa3o com losango segue a automa\xc3\xa7\xc3\xa3o. O risco de fora mostra at\xc3\xa9 onde ela vai.")
                             : utf8("Clique num modelo para ouvir. Arraste os bot\xc3\xb5" "es para cima ou para baixo."),
                   {11.0f, 453.0f, 620.0f, 26.0f}, fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredLeft);
    if (irState_ == fx::IrState::loaded && !loading()) {
        draw::drawText(g, utf8("Fundo: s\xc3\xb3 o modelo. Linha: com os bot\xc3\xb5" "es."), {640.0f, 453.0f, 250.0f, 26.0f},
                       fonts::text(12.0f, 400), token("texto-apoio"), juce::Justification::centredRight);
    }
    g.setColour(token("controle-ativo"));
    g.drawRect(bounds, 1.0f);
}

// O botão do desenho: desliga o noise gate (mínimo) e religa no limiar de antes, ou em -50 dB.
void AmpWindow::toggleGate()
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        if (std::strcmp(spec_.controls[i].key, "gate") != 0) {
            continue;
        }
        const double now = knobs_[i]->value();
        const bool gated = now > NoiseGate::kOffDb;
        if (gated) {
            gateBefore_ = now;
        }
        const double next = gated ? spec_.controls[i].min : gateBefore_;
        knobs_[i]->setValue(next);
        set(static_cast<int>(i), next, false);
        changed();
    }
}

void AmpWindow::mouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position;
    auto buttons = boxButtons(irState_);
    if (loading()) {
        buttons = {};  // durante a carga a caixa só tem Cancelar
    }
    dragging_ = false;
    if (kClose.contains(p)) {
        if (onClose) {
            onClose();
        }
    } else if (kPower.contains(p)) {
        toggle();
    } else if (kPrevious.contains(p) || kNext.contains(p)) {
        apply(!preset_);  // só há dois: padrão e o do efeito
    } else if (kPreset.contains(p)) {
        showPresets();
    } else if (kGate.contains(p)) {
        toggleGate();
    } else if (loading() && kCancel.contains(p)) {
        cancelLoad();
    } else if (kDefaults.contains(p)) {
        apply(false);
    } else if (kMenu.contains(p)) {
        showMenu();
    } else if (kLoad.contains(p) || buttons.action.contains(p)) {
        chooseFile();
    } else if (buttons.remove.contains(p)) {
        removeFile();
    } else if (kFolder.contains(p)) {
        const auto folder = ampLibrary();
        folder.createDirectory();
        folder.revealToUser();
    } else if (buttons.previous.contains(p) || buttons.next.contains(p)) {
        const auto files = siblingModels();
        if (const int count = files.size(); count > 0) {
            const int at = files.indexOf(juce::File{utf8(shownPath())});
            setFile(files[nam::step(count, at, buttons.next.contains(p) ? 1 : -1)]);
        }
    } else if (p.y < 31.0f) {
        dragging_ = true;
        dragger_.startDraggingComponent(this, e);
    }
    repaint();
}

void AmpWindow::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging_) {
        dragger_.dragComponent(this, e, nullptr);
    }
}

bool AmpWindow::keyPressed(const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && onClose) {
        onClose();
        return true;
    }
    return false;
}
}  // namespace daw::ui
