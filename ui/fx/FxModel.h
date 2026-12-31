#pragma once

#include "core/Effect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <vector>

// Lógica das telas de efeito, sem JUCE (testada em tests/fx_model_test.cpp).
// Um efeito novo entra quase só como mais um FxSpec em fxSpecs().
namespace daw::ui::fx {
enum class Unit { db, ratio, ms, hz, percent, cutHz, q, tone, gate, pan, semitones, cents };  // q: fator Q do filtro, 2 casas, sem ":1"  // cutHz: corte de filtro, 20 Hz ou 20 kHz = "Desligado"  // tone: 0 a 10; gate: no mínimo = "Desligado"
// Como o valor mostrado vira o valor de IEffects.
enum class Map { identity, dbToAmp, inverse, percent, dbToPercent };
// Desenho grande da peça e da janela.
enum class Graph { none, compressor, drive, file, amp, eqResponse, reverbTail, gate };  // file: área do arquivo do gabinete IR; amp: modelo, resposta e entrada; eqResponse: curva dos EQs; gate: nível no tempo

struct Control {
    const char* key;    // chave em IEffects::params
    const char* label;  // nome no botão giratório
    Unit unit;
    double min, max, def, preset;  // na unidade mostrada
    bool log = false;              // escala logarítmica (min > 0)
    bool bipolar = false;          // o arco nasce no zero
    Map map = Map::identity;
    const char* shortLabel = nullptr;  // nome na peça da cadeia, se o label não couber
};

struct Spec {
    EffectKind kind;
    const char* title;
    const char* presetName;
    Graph graph;
    std::vector<Control> controls;  // ordem da janela
    std::vector<int> cardOrder;     // ordem na peça da cadeia (índices de controls); vazio = a mesma
    bool meter = false;             // última célula da peça: redução de ganho
    int windowColumns = 0;          // botões por linha na janela; 0 = todos numa linha
    bool figureButtons = false;     // janela: botões Figura / ms no tempo (controle "length")
    bool typeButtons = false;       // janela: botões Overdrive / Distortion (controle "type", não é giratório)
    bool bandButtons = false;       // EQ 8: curva com pontos, banda escolhida à esquerda e fileira de bandas
    bool bandFaders = false;        // EQ gráfico: pontos na curva e fileira de bandas, só ganho
};

// Linhas e colunas dos botões na janela.
inline int windowColumns(const Spec& spec)
{
    return spec.windowColumns > 0 ? spec.windowColumns : static_cast<int>(spec.controls.size());
}

inline int windowRows(const Spec& spec)
{
    const int columns = std::max(1, windowColumns(spec));
    return std::max(1, (static_cast<int>(spec.controls.size()) + columns - 1) / columns);
}

// Figuras do delay: tempo em semínimas (1 = 1/4), da menor para a maior. A ordem é a dos botões.
struct Figure {
    const char* name;
    double beats;
};

inline const std::vector<Figure>& figureList()
{
    static const std::vector<Figure> list{
        {"1/32", 0.125},  {"1/16T", 1.0 / 6.0}, {"1/16", 0.25}, {"1/8T", 1.0 / 3.0}, {"1/16.", 0.375},
        {"1/8", 0.5},     {"1/4T", 2.0 / 3.0},  {"1/8.", 0.75}, {"1/4", 1.0},       {"1/2T", 4.0 / 3.0},
        {"1/4.", 1.5},    {"1/2", 2.0},         {"1/1", 4.0}};
    return list;
}

// Tempo da figura em ms: batidas * 60000 / BPM.
inline double figureMs(const Figure& figure, double bpm)
{
    return figure.beats * 60000.0 / bpm;
}

// Figura cujo tempo, em ms inteiros (o motor grava inteiro), é igual a ms. -1 = nenhuma: tempo livre.
inline int figureAt(double ms, double bpm)
{
    const auto& list = figureList();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (std::lround(figureMs(list[i], bpm)) == std::lround(ms)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

inline int nearestFigure(double ms, double bpm)
{
    const auto& list = figureList();
    std::size_t best = 0;
    for (std::size_t i = 1; i < list.size(); ++i) {
        if (std::abs(figureMs(list[i], bpm) - ms) < std::abs(figureMs(list[best], bpm) - ms)) {
            best = i;
        }
    }
    return static_cast<int>(best);
}

// "1/16T" -> variação "T"; "1/1" -> "" (reta).
inline std::string figureVariation(const char* name)
{
    const std::string text = name;
    return !text.empty() && (text.back() == '.' || text.back() == 'T') ? text.substr(text.size() - 1) : std::string{};
}

// "1/16T" -> base "1/16".
inline std::string figureBase(const char* name)
{
    const std::string text = name;
    return figureVariation(name).empty() ? text : text.substr(0, text.size() - 1);
}

// Figura pela base e pela variação. Sem essa combinação (1/32 pontuada), cai na base reta; -1 se nem a base existe.
inline int figureIndex(const std::string& base, const std::string& variation)
{
    const auto& list = figureList();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (figureBase(list[i].name) == base && figureVariation(list[i].name) == variation) {
            return static_cast<int>(i);
        }
    }
    return variation.empty() ? -1 : figureIndex(base, std::string{});
}

// EQ 8: 8 bandas, cada uma com ganho, frequência e Q. Ordem da janela: 8 ganhos, 8 frequências, 8 Qs.
// Padrão de frequência e Q, e os valores do preset "Limpeza geral".
inline std::vector<Control> eq8Controls()
{
    static const char* const gainKey[8] = {"b1-gain", "b2-gain", "b3-gain", "b4-gain", "b5-gain", "b6-gain", "b7-gain", "b8-gain"};
    static const char* const freqKey[8] = {"b1-freq", "b2-freq", "b3-freq", "b4-freq", "b5-freq", "b6-freq", "b7-freq", "b8-freq"};
    static const char* const qKey[8] = {"b1-q", "b2-q", "b3-q", "b4-q", "b5-q", "b6-q", "b7-q", "b8-q"};
    static const double defFreq[8] = {30.0, 80.0, 200.0, 500.0, 1200.0, 3000.0, 8000.0, 18000.0};
    static const double presetFreq[8] = {95.0, 190.0, 340.0, 760.0, 1500.0, 3400.0, 9000.0, 16000.0};
    static const double presetGain[8] = {0.0, -2.0, -4.5, 0.0, 1.5, 4.0, 4.5, 0.0};
    static const double presetQ[8] = {0.71, 0.71, 1.6, 6.0, 0.9, 1.2, 0.71, 0.71};
    static const char* const gainName[8] = {"Ganho 1", "Ganho 2", "Ganho 3", "Ganho 4", "Ganho 5", "Ganho 6", "Ganho 7", "Ganho 8"};
    static const char* const freqName[8] = {"Frequência 1", "Frequência 2", "Frequência 3", "Frequência 4",
                                            "Frequência 5", "Frequência 6", "Frequência 7", "Frequência 8"};
    static const char* const freqShort[8] = {"Freq. 1", "Freq. 2", "Freq. 3", "Freq. 4", "Freq. 5", "Freq. 6", "Freq. 7", "Freq. 8"};
    static const char* const qName[8] = {"Q 1", "Q 2", "Q 3", "Q 4", "Q 5", "Q 6", "Q 7", "Q 8"};
    std::vector<Control> out;
    for (std::size_t i = 0; i < 8; ++i) {
        out.push_back({gainKey[i], gainName[i], Unit::db, -12.0, 12.0, 0.0, presetGain[i], false, true});
    }
    for (std::size_t i = 0; i < 8; ++i) {
        out.push_back({freqKey[i], freqName[i], Unit::hz, 20.0, 20000.0, defFreq[i], presetFreq[i], true, false, Map::identity, freqShort[i]});
    }
    for (std::size_t i = 0; i < 8; ++i) {
        out.push_back({qKey[i], qName[i], Unit::q, 0.3, 12.0, 0.71, presetQ[i], true, false});
    }
    return out;
}

// EQ 8, por banda: tipo do filtro (0 sino, 1 shelf grave, 2 shelf agudo, 3 corta-graves, 4 corta-agudos, 5 notch),
// inclinação (dB/oitava, só vale nos cortes) e ligada. Padrão = tipos e ligadas do desenho; preset "Limpeza geral".
inline constexpr int kEqBands = 8;
struct BandAjuste {
    int type = 0;
    int slope = 12;
    bool on = true;
};

inline bool eq8IsCut(int type)
{
    return type == 3 || type == 4;
}

// Nome do tipo, como no desenho (3 = Corta-baixas, 4 = Corta-altas).
inline const char* eq8TypeName(int type)
{
    static const char* const names[6] = {"Sino", "Shelf grave", "Shelf agudo", "Corta-baixas", "Corta-altas", "Notch"};
    return names[std::clamp(type, 0, 5)];
}

// Chave da banda no motor: bandKey(0, "type") = "b1-type".
inline std::string bandKey(int band, const char* suffix)
{
    return "b" + std::to_string(band + 1) + "-" + suffix;
}

// Padrão do desenho: tipos 3,1,0,0,0,0,2,4 e bandas 1 e 8 desligadas; inclinação 12 (padrão do motor).
inline std::array<BandAjuste, kEqBands> eq8Padrao()
{
    static const int types[kEqBands] = {3, 1, 0, 0, 0, 0, 2, 4};
    static const bool ons[kEqBands] = {false, true, true, true, true, true, true, false};
    std::array<BandAjuste, kEqBands> out{};
    for (int i = 0; i < kEqBands; ++i) {
        out[i].type = types[i];
        out[i].on = ons[i];
    }
    return out;
}

// Preset "Limpeza geral": tipos 3,1,0,5,0,0,2,4 e todas ligadas.
inline std::array<BandAjuste, kEqBands> eq8Preset()
{
    static const int types[kEqBands] = {3, 1, 0, 5, 0, 0, 2, 4};
    auto out = eq8Padrao();
    for (int i = 0; i < kEqBands; ++i) {
        out[i].type = types[i];
        out[i].on = true;
    }
    return out;
}

// EQ gráfico: uma banda por frequência, ganho de -12 a +12 dB; frequência e Q ficam fixos no motor.
// As frequências são as de engine/BandEqPlugin.cpp (ISO: 10 oitavas; 15 e 31 em terços e meios de oitava).
inline const std::vector<double>& geq10Freqs()
{
    static const std::vector<double> freqs{31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    return freqs;
}

inline const std::vector<double>& geq15Freqs()
{
    static const std::vector<double> freqs{31.5, 50, 80, 125, 200, 315, 500, 800, 1250, 2000, 3150, 5000, 8000, 12500, 20000};
    return freqs;
}

inline const std::vector<double>& geq31Freqs()
{
    static const std::vector<double> freqs{20,   25,   31.5, 40,   50,   63,   80,   100,  125,  160,  200,
                                           250,  315,  400,  500,  630,  800,  1000, 1250, 1600, 2000, 2500,
                                           3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000};
    return freqs;
}

// Nome curto da frequência, como no desenho: "31,5", "250", "1 k", "1,25 k", "16 k".
inline std::string trimZeros(std::string text)
{
    if (text.find(',') != std::string::npos) {
        while (!text.empty() && text.back() == '0') {
            text.pop_back();
        }
        if (!text.empty() && text.back() == ',') {
            text.pop_back();
        }
    }
    return text;
}

inline std::string bandShortName(double hz)
{
    char buffer[32];
    const double v = hz >= 1000.0 ? hz / 1000.0 : hz;
    std::snprintf(buffer, sizeof buffer, "%.2f", v);
    std::string text = buffer;
    std::replace(text.begin(), text.end(), '.', ',');
    text = trimZeros(text);
    return hz >= 1000.0 ? text + " k" : text;
}

// Controles do EQ gráfico: bN-gain por banda. Os nomes ficam numa lista estática (ponteiros que duram o programa).
inline std::vector<Control> geqControls(const std::vector<double>& freqs)
{
    static std::deque<std::string> names;  // deque: o endereço de cada nome não muda quando cresce
    std::vector<Control> out;
    for (std::size_t i = 0; i < freqs.size(); ++i) {
        names.push_back("b" + std::to_string(i + 1) + "-gain");
        const char* key = names.back().c_str();
        const std::string shortText = bandShortName(freqs[i]);
        const bool kilo = freqs[i] >= 1000.0;  // "1 k" -> "1 kHz"; "63" -> "63 Hz"
        names.push_back(kilo ? shortText.substr(0, shortText.size() - 2) + " kHz" : shortText + " Hz");
        const char* label = names.back().c_str();
        names.push_back(shortText);
        const char* shortLabel = names.back().c_str();
        out.push_back({key, label, Unit::db, -12.0, 12.0, 0.0, 0.0, false, true, Map::identity, shortLabel});
    }
    return out;
}

// Duração da cauda desenhada no reverb, em segundos: 0,3 s (sala 0) a 8 s (sala 1). É a estimativa do
// design para o desenho, não uma medida do motor.
inline double reverbTailSeconds(double room)
{
    return 0.3 * std::pow(8.0 / 0.3, std::clamp(room, 0.0, 1.0));
}

// Curva corrigida do gabinete numa frequência: o IR (rawDb) com os cortes de 12 dB/oitava, o volume e a
// mistura com o seco, como o motor soma. Corte no extremo (20 Hz ou 20 kHz) fica desligado.
inline double irCorrectedDb(double rawDb, double freq, double lowCutHz, double highCutHz, double volumeDb, double mix)
{
    double wetDb = rawDb + volumeDb;
    if (lowCutHz > 20.5) {
        wetDb -= 10.0 * std::log10(1.0 + std::pow(lowCutHz / freq, 4.0));
    }
    if (highCutHz < 19999.0) {
        wetDb -= 10.0 * std::log10(1.0 + std::pow(freq / highCutHz, 4.0));
    }
    return 20.0 * std::log10(std::max(1e-5, 1.0 - mix + mix * std::pow(10.0, wetDb / 20.0)));
}

// Ganho de saída do EQ de bandas (chave "out" do motor). Fica fora de Spec::controls: não é de banda.
inline const Control& outputControl()
{
    static const Control control{"out", "Saída", Unit::db, -12.0, 12.0, 0.0, 0.0, false, true};
    return control;
}

// Comparação A/B de um EQ: o lado ativo é o que está no motor; `other` guarda o outro (vazio = ainda igual).
struct AbCompare {
    int active = 0;  // 0 = A, 1 = B
    std::map<std::string, double> other;

    // Troca de lado: recebe os valores atuais e devolve os que devem ir para o motor.
    std::map<std::string, double> swap(const std::map<std::string, double>& current)
    {
        auto next = other.empty() ? current : other;
        other = current;
        active = 1 - active;
        return next;
    }

    void copyToOther(const std::map<std::string, double>& current) { other = current; }
};

// Curva de resposta dos EQs: 150 frequências em log de 20 Hz a 20 kHz; eixo de dB de +16 (em cima) a -16 (embaixo).
inline constexpr std::size_t kEqPoints = 150;

inline const std::vector<double>& eqFreqs()
{
    static const std::vector<double> freqs = [] {
        std::vector<double> out;
        for (std::size_t i = 0; i < kEqPoints; ++i) {
            out.push_back(20.0 * std::pow(1000.0, static_cast<double>(i) / static_cast<double>(kEqPoints - 1)));
        }
        return out;
    }();
    return freqs;
}

// Posição de 0 a 1 no eixo de frequência: 0 em 20 Hz, 1 em 20 kHz.
inline double eqFreqToX(double freq)
{
    return std::log10(freq / 20.0) / 3.0;
}

// Posição de 0 a 1 no eixo de dB: 0 em +16, 0,5 em 0 dB, 1 em -16; fora da faixa, limitada.
inline double eqDbToY(double db)
{
    return std::clamp((16.0 - db) / 32.0, 0.0, 1.0);
}

// Pontos arrastáveis na curva. Faixas de ganho e frequência do motor; Q na faixa do desenho.
struct EqPoint {
    double freq = 1000.0;
    double gain = 0.0;
    double q = 1.0;
};

// Arrasto: dx e dy são a fração da largura e da altura do desenho; fine = Shift. Um dB de tela = 1 dB.
inline EqPoint eqDrag(EqPoint start, double dx, double dy, bool fine)
{
    const double m = fine ? 0.15 : 1.0;
    start.freq = std::clamp(start.freq * std::pow(1000.0, dx * m), 20.0, 20000.0);
    start.gain = std::clamp(start.gain - dy * 32.0 * m, -12.0, 12.0);
    return start;
}

// Roda do mouse sobre um ponto: Q em escala log. delta positivo = mais estreito.
inline double eqWheelQ(double q, double delta, bool fine)
{
    return std::clamp(q * std::exp(delta * (fine ? 0.15 : 1.0)), 0.3, 12.0);
}

// EQ 3: o ponto de cada banda fica no centro (geométrico) da sua parte, entre os dois cortes.
inline double eq3PointFreq(int band, double low, double high)
{
    return band == 0 ? std::sqrt(20.0 * low) : (band == 1 ? std::sqrt(low * high) : std::sqrt(high * 20000.0));
}

// Q de fábrica do motor no EQ 3 e no EQ 5: 0,707 nas pontas (shelf), 1 nos sinos.
inline double eqDefaultQ(int band, int bands)
{
    return band == 0 || band == bands - 1 ? 0.707 : 1.0;
}

inline const std::vector<Spec>& fxSpecs()
{
    static const std::vector<Spec> specs{
        {EffectKind::compressor, "Compressor", "Firme", Graph::compressor,
         {{"threshold", "Limiar", Unit::db, -40.0, 0.0, -18.0, -22.0, false, false, Map::dbToAmp},
          {"ratio", "Razão", Unit::ratio, 1.0 / 0.95, 20.0, 4.0, 3.0, true, false, Map::inverse},
          {"attack", "Ataque", Unit::ms, 0.3, 200.0, 10.0, 4.0, true},
          {"release", "Soltura", Unit::ms, 10.0, 300.0, 120.0, 90.0, true},
          {"output-gain", "Ganho de saída", Unit::db, -10.0, 24.0, 0.0, 4.0, false, true, Map::identity, "Ganho"}},
         {0, 1, 4, 2, 3},
         true},
        {EffectKind::eq5, "EQ 5", "Voz limpa", Graph::eqResponse,
         {{"b1-gain", "Grave", Unit::db, -12.0, 12.0, 0.0, -6.0, false, true},
          {"b2-gain", "Médio-grave", Unit::db, -12.0, 12.0, 0.0, -3.0, false, true, Map::identity, "Méd-grave"},
          {"b3-gain", "Médio", Unit::db, -12.0, 12.0, 0.0, 1.5, false, true},
          {"b4-gain", "Médio-agudo", Unit::db, -12.0, 12.0, 0.0, 4.0, false, true, Map::identity, "Méd-agudo"},
          {"b5-gain", "Agudo", Unit::db, -12.0, 12.0, 0.0, 5.0, false, true},
          {"b1-freq", "Freq. 1", Unit::hz, 20.0, 20000.0, 80.0, 90.0, true, false},
          {"b2-freq", "Freq. 2", Unit::hz, 20.0, 20000.0, 250.0, 300.0, true, false},
          {"b3-freq", "Freq. 3", Unit::hz, 20.0, 20000.0, 1000.0, 900.0, true, false},
          {"b4-freq", "Freq. 4", Unit::hz, 20.0, 20000.0, 3500.0, 3200.0, true, false},
          {"b5-freq", "Freq. 5", Unit::hz, 20.0, 20000.0, 10000.0, 11000.0, true, false}},
         {},
         false,
         5},
        {EffectKind::eq3, "EQ 3", "Mais presença", Graph::eqResponse,
         {{"b1-gain", "Grave", Unit::db, -12.0, 12.0, 0.0, 3.0, false, true},
          {"b2-gain", "Médio", Unit::db, -12.0, 12.0, 0.0, -2.5, false, true},
          {"b3-gain", "Agudo", Unit::db, -12.0, 12.0, 0.0, 4.0, false, true},
          {"b1-freq", "Freq. grave", Unit::hz, 50.0, 1000.0, 250.0, 200.0, true, false},
          {"b3-freq", "Freq. agudo", Unit::hz, 1000.0, 18000.0, 2500.0, 3200.0, true, false}},
         {},
         false,
         0},
        {EffectKind::reverb, "Reverb", "Sala grande", Graph::reverbTail,
         {{"room-size", "Tamanho", Unit::percent, 0.0, 100.0, 50.0, 72.0, false, false, Map::percent},
          {"damping", "Amortecimento", Unit::percent, 0.0, 100.0, 40.0, 62.0, false, false, Map::percent, "Amortec."},
          {"width", "Largura", Unit::percent, 0.0, 100.0, 100.0, 80.0, false, false, Map::percent},
          {"pre-delay", "Pré-atraso", Unit::ms, 0.0, 200.0, 20.0, 45.0},
          {"mix", "Mistura", Unit::percent, 0.0, 100.0, 25.0, 32.0, false, false, Map::percent}},
         {0, 1, 4, 3, 2},
         false,
         0},
        {EffectKind::delay, "Delay", "Eco pontuado", Graph::none,
         {{"length", "Tempo", Unit::ms, 1.0, 2000.0, 313.0, 469.0, true, false},
          {"feedback", "Realimentação", Unit::percent, 3.17, 95.0, 35.0, 52.0, false, false, Map::dbToPercent, "Realim."},
          {"filter", "Filtro", Unit::cutHz, 200.0, 20000.0, 8000.0, 3200.0, true, false},
          {"mix-proportion", "Mistura", Unit::percent, 0.0, 100.0, 25.0, 30.0, false, false, Map::percent}},
         {0, 3, 1, 2},
         false,
         0,
         true},
        {EffectKind::drive, "Overdrive", "Base cheia", Graph::drive,
         {{"drive", "Drive", Unit::db, 0.0, 40.0, 12.0, 21.0},
          {"tone", "Tom", Unit::hz, 500.0, 12000.0, 5000.0, 3400.0, true, false},
          {"level", "Nível de saída", Unit::db, -24.0, 6.0, 0.0, -4.0, false, true, Map::identity, "Saída"}},
         {},
         false,
         0,
         false,
         true},
        {EffectKind::cabinet, "Gabinete IR", "Caixa fechada", Graph::file,
         {{"volume", "Volume", Unit::db, -24.0, 12.0, 0.0, -2.5, false, true},
          {"low-cut", "Corte de graves", Unit::cutHz, 20.0, 1000.0, 20.0, 85.0, true, false, Map::identity, "Graves"},
          {"high-cut", "Corte de agudos", Unit::cutHz, 2000.0, 20000.0, 20000.0, 6800.0, true, false, Map::identity, "Agudos"},
          {"mix", "Mistura", Unit::percent, 0.0, 100.0, 100.0, 85.0, false, false, Map::percent}},
         {},
         false,
         0},
        {EffectKind::gate, "Gate", "Palhetada firme", Graph::gate,
         {{"threshold", "Limiar", Unit::db, -80.0, 0.0, -50.0, -46.0},
          {"attack", "Ataque", Unit::ms, 0.1, 50.0, 1.0, 0.5, true},
          {"hold", "Segura aberto", Unit::ms, 0.0, 500.0, 50.0, 40.0, false, false, Map::identity, "Segura"},
          {"release", "Soltura", Unit::ms, 10.0, 1000.0, 150.0, 90.0, true}},
         {}},
        {EffectKind::amp, "Amp NAM", "Base crunch", Graph::amp,
         {{"input", "Entrada", Unit::db, -20.0, 20.0, 0.0, 4.5, false, true},
          {"bass", "Grave", Unit::tone, 0.0, 10.0, 5.0, 4.0},
          {"mid", "Médio", Unit::tone, 0.0, 10.0, 5.0, 6.5},
          {"treble", "Agudo", Unit::tone, 0.0, 10.0, 5.0, 5.5},
          {"gate", "Noise gate", Unit::gate, -80.0, 0.0, -80.0, -50.0},
          {"output", "Saída", Unit::db, -40.0, 12.0, 0.0, -3.0, false, true}},
         {},
         false,
         0},
        {EffectKind::eq8, "EQ 8", "Limpeza geral", Graph::eqResponse, eq8Controls(), {}, false, 8, false, false, true},
        {EffectKind::geq10, "EQ gráfico 10", "Plano", Graph::eqResponse, geqControls(geq10Freqs()), {}, false, 10, false, false, false, true},
        {EffectKind::geq15, "EQ gráfico 15", "Plano", Graph::eqResponse, geqControls(geq15Freqs()), {}, false, 15, false, false, false, true},
        {EffectKind::geq31, "EQ gráfico 31", "Plano", Graph::eqResponse, geqControls(geq31Freqs()), {}, false, 31, false, false, false, true},
    };
    return specs;
}

inline const Spec* specOf(EffectKind kind)
{
    for (const auto& spec : fxSpecs()) {
        if (spec.kind == kind) {
            return &spec;
        }
    }
    return nullptr;
}

inline double toEngine(Map map, double shown)
{
    switch (map) {
        case Map::dbToAmp: return std::pow(10.0, shown / 20.0);
        case Map::inverse: return 1.0 / shown;
        case Map::percent: return shown / 100.0;
        case Map::dbToPercent: return 20.0 * std::log10(std::max(shown, 1e-6) / 100.0);
        case Map::identity: break;
    }
    return shown;
}

inline double fromEngine(Map map, double value)
{
    switch (map) {
        case Map::dbToAmp: return 20.0 * std::log10(std::max(value, 1e-6));
        case Map::inverse: return 1.0 / std::max(value, 1e-6);
        case Map::percent: return value * 100.0;
        case Map::dbToPercent: return 100.0 * std::pow(10.0, value / 20.0);
        case Map::identity: break;
    }
    return value;
}

// Posição do botão (0 a 1) e o caminho de volta.
inline double toNorm(const Control& c, double shown)
{
    const double v = std::clamp(shown, c.min, c.max);
    return c.log ? std::log(v / c.min) / std::log(c.max / c.min) : (v - c.min) / (c.max - c.min);
}

inline double fromNorm(const Control& c, double norm)
{
    const double x = std::clamp(norm, 0.0, 1.0);
    return c.log ? c.min * std::pow(c.max / c.min, x) : c.min + (c.max - c.min) * x;
}

// Vírgula decimal e "−" (U+2212), em UTF-8.
inline std::string decimal(double value, int places)
{
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.*f", places, std::fabs(value));
    std::string text = buffer;
    std::replace(text.begin(), text.end(), '.', ',');
    const bool zero = text.find_first_not_of("0,") == std::string::npos;
    return (value < 0.0 && !zero ? std::string{"\xe2\x88\x92"} : std::string{}) + text;
}

// sign: põe "+" nos positivos (controles bipolares).
inline std::string format(Unit unit, double v, bool sign = false)
{
    switch (unit) {
        case Unit::db: return (sign && v >= 0.05 ? "+" : "") + decimal(v, 1) + " dB";
        case Unit::ratio: return decimal(v, 1) + ":1";
        case Unit::ms: return v >= 999.5 ? decimal(v / 1000.0, 2) + " s" : decimal(v, v < 9.95 ? 1 : 0) + " ms";
        case Unit::hz:
            if (v >= 9950.0) {
                return decimal(v / 1000.0, 0) + " kHz";
            }
            return v >= 999.5 ? decimal(v / 1000.0, 1) + " kHz" : decimal(v, 0) + " Hz";
        case Unit::percent: return decimal(v, 0) + "%";
        case Unit::q: return decimal(v, 2);
        case Unit::tone: return decimal(v, 1);
        case Unit::gate: return v <= -79.5 ? "Desligado" : format(Unit::db, v);
        case Unit::pan: return std::abs(v) < 0.5 ? std::string{"C"} : (v < 0 ? "E" : "D") + decimal(std::abs(v), 0);
        case Unit::semitones: return (v >= 0.5 ? "+" : "") + decimal(v, 0) + " st";
        case Unit::cents: return (v >= 0.5 ? "+" : "") + decimal(v, 0) + " ct";
        case Unit::cutHz:
            if (v <= 20.5 || v >= 19999.5) {
                return "Desligado";
            }
            return format(Unit::hz, v);
    }
    return {};
}

// Texto digitado: vírgula ou ponto, sinal "−" ou "-", unidade opcional ("k" e "s" multiplicam por 1000).
inline std::optional<double> parse(Unit unit, std::string text)
{
    const std::string minus = "\xe2\x88\x92";
    if (const auto at = text.find(minus); at != std::string::npos) {
        text.replace(at, minus.size(), "-");
    }
    std::replace(text.begin(), text.end(), ',', '.');
    double side = 1.0;  // pan digitado como "E18" ou "D25"; "C" = centro
    if (unit == Unit::pan && !text.empty()) {
        if (text == "C" || text == "c") {
            return 0.0;
        }
        if (text[0] == 'E' || text[0] == 'e' || text[0] == 'D' || text[0] == 'd') {
            side = (text[0] == 'E' || text[0] == 'e') ? -1.0 : 1.0;
            text.erase(0, 1);
        }
    }
    char* end = nullptr;
    double value = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(value)) {
        return std::nullopt;
    }
    while (*end == ' ') {
        ++end;
    }
    if (((unit == Unit::hz || unit == Unit::cutHz) && (*end == 'k' || *end == 'K')) || (unit == Unit::ms && *end == 's')) {
        value *= 1000.0;
    }
    return value * side;
}

// Curva do compressor do motor: joelho duro e razão aplicada na amplitude (ver CompressorPlugin).
// slope = 1/razão; devolve a saída em dB para uma entrada em dB, sem o ganho de saída.
inline double compressorOutDb(double inDb, double thresholdDb, double ratio)
{
    if (inDb <= thresholdDb) {
        return inDb;
    }
    const double in = std::pow(10.0, inDb / 20.0);
    const double threshold = std::pow(10.0, thresholdDb / 20.0);
    return 20.0 * std::log10(threshold + (in - threshold) / ratio);
}

// Forma do overdrive (tanh) e da distortion (cúbica, entrada limitada a ±1), igual a engine/DrivePlugin.cpp.
inline double driveShape(int type, double x)
{
    if (type == 0) {
        return std::tanh(x);
    }
    const double c = std::clamp(x, -1.0, 1.0);
    return 1.5 * c - 0.5 * c * c * c;
}

// Saída com o pré-ganho do drive (dB) antes da forma. Só para desenho.
inline double driveOut(int type, double driveDb, double x)
{
    return driveShape(type, x * std::pow(10.0, driveDb / 20.0));
}

// Estado do arquivo de um gabinete IR, como a tela mostra. Carga é síncrona: não há "carregando".
enum class IrState { empty, loaded, missing, invalid };

// Motivo curto do IR inválido: o erro do motor sem o caminho ("...: C:\x.wav"), com ponto final.
inline std::string irReason(const std::string& error)
{
    std::string text = error.substr(0, error.find(": "));
    if (!text.empty() && text.back() != '.') {
        text += '.';
    }
    return text;
}

// Sem caminho = vazio; o motor leu = carregado; caminho sem arquivo = ausente; o resto = inválido.
inline IrState irStateOf(const std::string& path, bool loaded, bool fileExists)
{
    if (path.empty()) {
        return IrState::empty;
    }
    if (loaded) {
        return IrState::loaded;
    }
    return fileExists ? IrState::invalid : IrState::missing;
}
// Faixa da automação na posição do botão (0 a 1), a partir dos extremos da curva no valor do motor.
inline std::pair<double, double> autoRange(const Control& control, double engineMin, double engineMax)
{
    const double a = toNorm(control, fromEngine(control.map, engineMin));
    const double b = toNorm(control, fromEngine(control.map, engineMax));
    return {std::min(a, b), std::max(a, b)};
}

}  // namespace daw::ui::fx
