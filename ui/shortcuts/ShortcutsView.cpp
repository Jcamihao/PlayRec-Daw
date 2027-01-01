#include "ui/shortcuts/ShortcutsView.h"

#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace daw::ui {
namespace {
// Medidas do design (1920 px). Os textos e a ordem são os do FolhaAtalhos.dc.html.
constexpr float kPad = 56.0f;             // margem da folha
constexpr float kColGap = 24.0f;          // entre colunas e entre seções de uma coluna
constexpr float kSectionPad = 28.0f;
constexpr float kTitleGap = 18.0f;        // entre o título da seção e as linhas
constexpr float kKeysWidth = 178.0f;      // coluna das teclas
constexpr float kRowGap = 16.0f;
constexpr float kRowMin = 48.0f;
constexpr float kPillH = 26.0f;
constexpr float kThreeColumnsFrom = 1500.0f;  // abaixo disso: uma coluna, com rolagem
constexpr float kLine = 1.2f;             // line-height da folha
constexpr float kDetailLine = 1.4f;       // line-height da linha de detalhe
constexpr float kTitleScale = 0.9f;       // escala-titulo: h1 e títulos de seção (fonts::title já aplica a escala)

enum class Kind { keys, wheel, state };
enum class Dir { up, down, left, right };

struct Row {
    std::vector<const char*> keys;
    const char* title;
    const char* detail;  // "" quando não há
};
struct Wheel {
    const char* title;
    Dir icon;
    float boxAt;  // fração da largura onde começa a caixa da barra
    Dir arrow;    // seta dentro da caixa
};
struct State {
    bool w;
    bool h;
    bool tecla;
    const char* title;
    const char* detail;
};
struct Section {
    const char* title;
    Kind kind;
    std::vector<Row> rows;
    std::vector<Wheel> wheels;
    std::vector<State> states;
};

const std::vector<Section>& sections()
{
    static const std::vector<Section> list{
        {"Tela e gravação", Kind::keys, {
            {{"Tab"}, "Troca Session e Timeline", "Em campo de texto, vai para o próximo campo."},
            {{"M"}, "Mixer em tela cheia", "De novo, volta ao painel."},
            {{"R"}, "Grava e para", ""},
            {{"Ctrl", "B"}, "Recolhe e abre o navegador", ""},
        }, {}, {}},
        {"Faixas", Kind::keys, {
            {{"Ctrl", "T"}, "Cria faixa de áudio", ""},
            {{"Ctrl", "Shift", "T"}, "Cria faixa MIDI", ""},
            {{"Ctrl", "clique"}, "Marca mais de uma faixa", "No bloco de cor com o nome."},
            {{"Ctrl", "G"}, "Agrupa as faixas marcadas", ""},
            {{"Ctrl", "Shift", "G"}, "Desagrupa", ""},
        }, {}, {}},
        {"Edição", Kind::keys, {
            {{"Ctrl", "Z"}, "Desfaz", ""},
            {{"Ctrl", "Y"}, "Refaz", ""},
            {{"Ctrl", "clique"}, "Marca mais de um clipe", ""},
            {{"Ctrl", "C"}, "Copia clipe ou faixa", ""},
            {{"Ctrl", "X"}, "Recorta", "Só clipe de áudio."},
            {{"Ctrl", "V"}, "Cola", "Clipe entra na marca. Faixa entra no fim da lista."},
            {{"Ctrl", "E"}, "Corta o clipe na marca", "A marca é o ponto do último clique."},
            {{"Ctrl", "J"}, "Consolida os clipes marcados", "Da mesma faixa. O vão vira silêncio."},
            {{"Del"}, "Apaga o que está escolhido", ""},
        }, {}, {}},
        {"Já estavam nos menus", Kind::keys, {
            {{"Espaço"}, "Toca e para", ""},
            {{"Espaço", "Espaço"}, "Volta ao início", ""},
            {{"Ctrl", "D"}, "Duplica", ""},
            {{"Ctrl", "A"}, "Seleciona tudo", ""},
            {{"F2"}, "Renomeia", ""},
            {{"Home"}, "Vai para o início", ""},
            {{"Ctrl", "F"}, "Busca no navegador", ""},
            {{"Ctrl", "N"}, "Novo projeto", ""},
            {{"Ctrl", "O"}, "Abre projeto", ""},
            {{"Ctrl", "S"}, "Salva", ""},
            {{"Ctrl", "Shift", "S"}, "Salva como", "Copia o projeto inteiro para outra pasta."},
        }, {}, {}},
        {"Zoom e rolagem", Kind::keys, {
            {{"Ctrl", "="}, "Aproxima", "Em volta da marca, se ela estiver à vista. Senão, do meio da tela."},
            {{"Ctrl", "−"}, "Afasta", ""},
            {{"Ctrl", "roda"}, "Zoom", "Em volta do ponteiro."},
            {{"Shift", "roda"}, "Anda para o lado", ""},
            {{"W"}, "Ajusta a largura", "Do início ao fim do último clipe. De novo, volta."},
            {{"H"}, "Ajusta a altura das faixas", "Todas na tela. De novo, volta."},
        }, {}, {}},
        {"Shift + roda", Kind::wheel, {}, {
            {"Roda para baixo: avança para o fim", Dir::down, 0.45f, Dir::right},
            {"Roda para cima: volta para o início", Dir::up, 0.2f, Dir::left},
        }, {}},
        {"W e H: botão e tecla", Kind::state, {}, {}, {
            {false, false, false, "Apagados", "Nenhum ajuste valendo. Tecla e botão funcionam."},
            {true, false, false, "W aceso", "A largura ajustada está valendo. Zoom ou rolagem apagam."},
            {true, true, false, "Os dois acesos", "Um não apaga o outro."},
            {true, false, true, "Com \"Teclas\" ligado", "As teclas W e H não ajustam nada. Os botões continuam valendo no mouse."},
        }},
    };
    return list;
}

// Colunas do design (1920 px): cada grupo é uma coluna. Abaixo de kThreeColumnsFrom, tudo numa coluna só.
const std::vector<std::vector<int>> kColumnsWide{{0, 1}, {2, 3}, {4, 5, 6}};
const std::vector<std::vector<int>> kColumnsNarrow{{0, 1, 2, 3, 4, 5, 6}};

juce::String str(const char* s) { return juce::String::fromUTF8(s); }

float textWidth(const juce::Font& font, const char* s) { return font.getStringWidthFloat(str(s)); }

void fillRect(juce::Graphics* g, juce::Rectangle<float> r, juce::Colour c)
{
    if (g != nullptr) {
        g->setColour(c);
        g->fillRect(r);
    }
}

void text(juce::Graphics* g, const char* s, const juce::Font& font, juce::Colour c, juce::Rectangle<float> r,
          juce::Justification just)
{
    if (g != nullptr) {
        g->setColour(c);
        g->setFont(font);
        g->drawText(str(s), r, just, false);
    }
}

// Seta de 16 px do design (traço 1,7), escalada para a caixa.
void arrow(juce::Graphics& g, Dir dir, juce::Rectangle<float> box, juce::Colour c)
{
    juce::Path p;
    switch (dir) {
        case Dir::down: p.startNewSubPath(8, 2.5f); p.lineTo(8, 13.5f); p.startNewSubPath(4, 9.5f); p.lineTo(8, 13.5f); p.lineTo(12, 9.5f); break;
        case Dir::up: p.startNewSubPath(8, 13.5f); p.lineTo(8, 2.5f); p.startNewSubPath(4, 6.5f); p.lineTo(8, 2.5f); p.lineTo(12, 6.5f); break;
        case Dir::right: p.startNewSubPath(2.5f, 8); p.lineTo(13.5f, 8); p.startNewSubPath(9.5f, 4); p.lineTo(13.5f, 8); p.lineTo(9.5f, 12); break;
        case Dir::left: p.startNewSubPath(13.5f, 8); p.lineTo(2.5f, 8); p.startNewSubPath(6.5f, 4); p.lineTo(2.5f, 8); p.lineTo(6.5f, 12); break;
    }
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                 juce::AffineTransform::scale(box.getWidth() / 16.0f).translated(box.getX(), box.getY()));
}

float pillWidth(const char* key)
{
    return std::max(26.0f, textWidth(fonts::text(12.0f, 600), key) + 20.0f);  // padding 9 + borda 1, cada lado
}

// Texto que quebra na largura da coluna de descrição (line-height da folha).
juce::TextLayout wrapped(const char* s, float px, int weight, juce::Colour c, float width, float lineH)
{
    const auto font = fonts::text(px, weight);
    juce::AttributedString as{str(s)};
    as.setFont(font);
    as.setColour(c);
    as.setLineSpacing(std::max(0.0f, lineH - font.getHeight()));
    juce::TextLayout layout;
    layout.createLayout(as, width);
    return layout;
}

float detailHeight(const char* detail, float dw)
{
    if (detail[0] == '\0') {
        return 0.0f;
    }
    return wrapped(detail, 13.0f, 400, juce::Colours::white, dw, kDetailLine * 13.0f).getHeight();
}

// Altura da descrição (título + detalhe quebrado) numa coluna de largura dw.
float descHeight(const char* detail, float dw)
{
    const float title = kLine * 14.0f;
    return detail[0] == '\0' ? title : title + 4.0f + detailHeight(detail, dw);
}

float rowHeight(const Row& r, float w)
{
    const float dw = w - kKeysWidth - kRowGap;
    return std::max(kRowMin, 13.0f + std::max(kPillH, descHeight(r.detail, dw)));  // borda 1 + padding 6 em cima e embaixo
}

void drawRow(juce::Graphics* g, const Row& r, float x, float y, float w, float h)
{
    fillRect(g, {x, y, w, 1.0f}, token("borda-fina"));
    const float top = y + 7.0f;
    const float contentH = h - 13.0f;
    const float cy = top + contentH / 2.0f;
    float kx = x;
    for (const char* key : r.keys) {
        const float pw = pillWidth(key);
        const juce::Rectangle<float> pill{kx, cy - kPillH / 2.0f, pw, kPillH};
        if (g != nullptr) {
            g->setColour(token("controle"));
            g->fillRoundedRectangle(pill, 2.0f);
            g->setColour(token("borda"));
            g->drawRoundedRectangle(pill.reduced(0.5f), 2.0f, 1.0f);
        }
        text(g, key, fonts::text(12.0f, 600), token("texto"), pill, juce::Justification::centred);
        kx += pw + 5.0f;
    }
    const float dx = x + kKeysWidth + kRowGap;
    const float dw = w - kKeysWidth - kRowGap;
    const float descH = descHeight(r.detail, dw);
    const float dy = top + (contentH - descH) / 2.0f;
    text(g, r.title, fonts::text(14.0f, 600), token("texto"), {dx, dy, dw, kLine * 14.0f}, juce::Justification::centredLeft);
    if (r.detail[0] != '\0' && g != nullptr) {
        wrapped(r.detail, 13.0f, 400, token("texto-apoio"), dw, kDetailLine * 13.0f).draw(*g, {dx, dy + kLine * 14.0f + 4.0f, dw, descH});
    }
}

// Bloco de "Shift + roda": seta e texto, depois a barra com Início e Fim e a caixa da posição.
constexpr float kWheelH = 72.0f;  // borda 1 + padding 14 + linha 22 + espaço 9 + barra 26

void drawWheel(juce::Graphics* g, const Wheel& wh, float x, float y, float w)
{
    fillRect(g, {x, y, w, 1.0f}, token("borda-fina"));
    const float rowY = y + 15.0f;
    if (g != nullptr) {
        arrow(*g, wh.icon, {x, rowY, 22.0f, 22.0f}, token("texto"));
    }
    text(g, wh.title, fonts::text(14.0f, 600), token("texto"), {x + 32.0f, rowY, w - 32.0f, 22.0f}, juce::Justification::centredLeft);
    const float barY = rowY + 22.0f + 9.0f;
    fillRect(g, {x, barY, w, kPillH}, token("campo"));
    text(g, "Início", fonts::text(12.0f, 400), token("texto-apoio"), {x + 8.0f, barY + 6.0f, 120.0f, 14.0f}, juce::Justification::centredLeft);
    text(g, "Fim", fonts::text(12.0f, 400), token("texto-apoio"), {x + w - 128.0f, barY + 6.0f, 120.0f, 14.0f}, juce::Justification::centredRight);
    const float bx = x + w * wh.boxAt;
    const float bw = w * 0.34f;
    if (g != nullptr) {
        g->setColour(token("texto"));
        g->drawRect(juce::Rectangle<float>{bx, barY, bw, kPillH}.reduced(1.0f), 2.0f);
        arrow(*g, wh.arrow, {bx + (bw - 22.0f) / 2.0f, barY + 2.0f, 22.0f, 22.0f}, token("texto"));
    }
}

// Linha da tabela W e H: duas teclas (24 px) e a etiqueta "Teclas", depois o texto.
constexpr float kStateMinH = 56.0f;

float stateHeight(const State& s, float w)
{
    return std::max(kStateMinH, 1.0f + descHeight(s.detail, w - 168.0f));
}

void drawState(juce::Graphics* g, const State& s, float x, float y, float w, float h)
{
    fillRect(g, {x, y, w, 1.0f}, token("borda-fina"));
    const float cy = y + 1.0f + (h - 1.0f) / 2.0f;
    for (int i = 0; i < 2; ++i) {
        const bool on = i == 0 ? s.w : s.h;
        const juce::Rectangle<float> sq{x + 30.0f * static_cast<float>(i), cy - 12.0f, 24.0f, 24.0f};
        if (g != nullptr) {
            if (on) {
                g->setColour(token("ligado"));
                g->fillRoundedRectangle(sq, 1.0f);
                g->setColour(token("lampada"));
                g->fillRect(sq.withTop(sq.getBottom() - 2.0f));
            } else {
                g->setColour(token("superficie-2"));
                g->fillRoundedRectangle(sq, 1.0f);
                g->setColour(token("borda"));
                g->drawRoundedRectangle(sq.reduced(0.5f), 1.0f, 1.0f);
            }
        }
        text(g, i == 0 ? "W" : "H", fonts::text(12.0f, 700), on ? token("ligado-texto") : token("texto"), sq,
             juce::Justification::centred);
    }
    const float tagW = textWidth(fonts::text(12.0f, 600), "Teclas") + 14.0f;
    const juce::Rectangle<float> tag{x + 70.0f, cy - 11.0f, tagW, 22.0f};
    if (g != nullptr) {
        g->setColour(s.tecla ? token("ligado") : token("controle"));
        g->fillRoundedRectangle(tag, 1.0f);
        if (s.tecla) {
            g->setColour(token("lampada"));
            g->fillRect(tag.withTop(tag.getBottom() - 2.0f));
        }
    }
    text(g, "Teclas", fonts::text(12.0f, 600), s.tecla ? token("ligado-texto") : token("texto-apoio"), tag,
         juce::Justification::centred);
    const float dx = x + 150.0f + 18.0f;
    const float dw = w - 168.0f;
    const float descH = descHeight(s.detail, dw);
    const float dy = y + 1.0f + ((h - 1.0f) - descH) / 2.0f;
    text(g, s.title, fonts::text(14.0f, 600), token("texto"), {dx, dy, dw, kLine * 14.0f}, juce::Justification::centredLeft);
    if (g != nullptr) {
        wrapped(s.detail, 13.0f, 400, token("texto-apoio"), dw, kDetailLine * 13.0f).draw(*g, {dx, dy + kLine * 14.0f + 4.0f, dw, descH});
    }
}

// Conteúdo de uma seção, sem o padding: título, espaço e linhas. Com g nulo só mede.
float sectionBody(juce::Graphics* g, const Section& s, float x, float y, float w)
{
    float cy = y;
    text(g, s.title, fonts::title(20.0f), token("texto"), {x, cy, w, kTitleScale * kLine * 20.0f}, juce::Justification::centredLeft);
    cy += kTitleScale * kLine * 20.0f + kTitleGap;
    switch (s.kind) {
        case Kind::keys:
            for (const auto& row : s.rows) {
                const float h = rowHeight(row, w);
                drawRow(g, row, x, cy, w, h);
                cy += h;
            }
            break;
        case Kind::wheel:
            for (std::size_t i = 0; i < s.wheels.size(); ++i) {
                drawWheel(g, s.wheels[i], x, cy, w);
                cy += kWheelH + (i + 1 < s.wheels.size() ? 14.0f : 0.0f);
            }
            break;
        case Kind::state:
            for (const auto& st : s.states) {
                const float h = stateHeight(st, w);
                drawState(g, st, x, cy, w, h);
                cy += h;
            }
            break;
    }
    return cy - y;
}

float sectionHeight(const Section& s, float w)
{
    return kSectionPad * 2.0f + sectionBody(nullptr, s, 0.0f, 0.0f, w - kSectionPad * 2.0f);
}

// Desenha a folha inteira (ou só mede, com g nulo) e devolve a altura total.
float drawSheet(juce::Graphics* g, float width)
{
    const float contentW = width - kPad * 2.0f;
    const bool wide = width >= kThreeColumnsFrom;
    float y = kPad;

    text(g, "Atalhos", fonts::title(48.0f), token("texto"), {kPad, y, contentW, kTitleScale * kLine * 48.0f}, juce::Justification::centredLeft);
    y += kTitleScale * kLine * 48.0f + 20.0f;
    const std::array<const char*, 4> stripes{"faixa-1", "faixa-2", "gravacao", "faixa-5"};
    for (std::size_t i = 0; i < stripes.size(); ++i) {
        fillRect(g, {kPad, y, contentW, 6.0f}, token(stripes[i]));
        y += 6.0f + (i + 1 < stripes.size() ? 4.0f : 0.0f);
    }
    y += 24.0f;

    const auto& columns = wide ? kColumnsWide : kColumnsNarrow;
    const float colW = wide ? (contentW - kColGap * 2.0f) / 3.0f : contentW;
    float gridBottom = y;
    const auto& list = sections();
    for (std::size_t c = 0; c < columns.size(); ++c) {
        const float x = kPad + static_cast<float>(c) * (colW + kColGap);
        float cy = y;
        for (std::size_t k = 0; k < columns[c].size(); ++k) {
            const auto& s = list[static_cast<std::size_t>(columns[c][k])];
            const float h = sectionHeight(s, colW);
            if (g != nullptr) {
                g->setColour(token("superficie"));
                g->fillRoundedRectangle(juce::Rectangle<float>{x, cy, colW, h}, 6.0f);
            }
            sectionBody(g, s, x + kSectionPad, cy + kSectionPad, colW - kSectionPad * 2.0f);
            cy += h + (k + 1 < columns[c].size() ? kColGap : 0.0f);
        }
        gridBottom = std::max(gridBottom, cy);
    }

    y = gridBottom + 24.0f;
    text(g, "Em campo de texto, nenhuma letra sozinha vira atalho.", fonts::text(14.0f, 400), token("texto-apoio"),
         {kPad, y, std::min(1000.0f, contentW), 14.0f * 1.5f}, juce::Justification::centredLeft);
    y += 14.0f * 1.5f;
    return y + kPad;
}

class CloseIcon : public juce::Button {
public:
    CloseIcon() : juce::Button("Fechar atalhos") {}

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        if (over || down) {
            g.setColour(token("controle-hover"));
            g.fillRoundedRectangle(getLocalBounds().toFloat(), 2.0f);
        }
        juce::Path p;
        p.startNewSubPath(10.0f, 10.0f);
        p.lineTo(22.0f, 22.0f);
        p.startNewSubPath(22.0f, 10.0f);
        p.lineTo(10.0f, 22.0f);
        g.setColour(token("texto"));
        g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};
}  // namespace

class ShortcutsView::Sheet : public juce::Component {
public:
    void paint(juce::Graphics& g) override
    {
        g.fillAll(token("fundo"));
        drawSheet(&g, static_cast<float>(getWidth()));
    }
};

class ShortcutsView::CloseButton : public CloseIcon {};

ShortcutsView::ShortcutsView()
    : sheet_(std::make_unique<Sheet>()), close_(std::make_unique<CloseButton>())
{
    viewport_.setScrollBarsShown(true, false);
    viewport_.setViewedComponent(sheet_.get(), false);
    addAndMakeVisible(viewport_);
    close_->onClick = [this] {
        if (onClose) {
            onClose();
        }
    };
    addAndMakeVisible(*close_);
}

ShortcutsView::~ShortcutsView() = default;

void ShortcutsView::paint(juce::Graphics& g)
{
    g.fillAll(token("fundo"));
}

void ShortcutsView::resized()
{
    const int w = getWidth();
    viewport_.setBounds(getLocalBounds());
    // a largura é a da janela: a barra de rolagem fica por cima da margem direita, sem mudar a folha
    sheet_->setSize(w, static_cast<int>(std::ceil(drawSheet(nullptr, static_cast<float>(w)))));
    close_->setBounds(w - 16 - 32, 16, 32, 32);
}
}  // namespace daw::ui
