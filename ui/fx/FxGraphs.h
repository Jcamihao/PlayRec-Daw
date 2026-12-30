#pragma once

#include "core/Effect.h"

#include <juce_graphics/juce_graphics.h>

#include <array>
#include <cstddef>
#include <vector>

// Desenhos grandes dos efeitos. Um Graph novo ganha a sua função aqui.
namespace daw::ui::fxgraph {
// Curva entrada x saída. full = peça da cadeia (com rótulos dos eixos).
void compressorCurve(juce::Graphics& g, juce::Rectangle<float> area, double thresholdDb, double ratio, bool on,
                     double inputDb, bool card);

// Curva de resposta dos EQs: db nas frequências de fx::eqFreqs(); eixo de +16 a -16 dB. card = peça da cadeia.
// full = desenho do EQ 8: a curva ocupa a área toda, com os rótulos por cima.
juce::Rectangle<float> eqPlot(juce::Rectangle<float> area, bool card, bool full);
void eqResponseCurve(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& db, bool on, bool card,
                     bool full);

// Resposta do gabinete IR: db nas frequências de fx::eqFreqs(), de +12 a -36 dB. Cinza é o arquivo (raw),
// a linha é o que sai (corrected); os tracejados verticais são os cortes (fora de 20 Hz a 20 kHz não aparecem).
void irResponse(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& raw,
                const std::vector<double>& corrected, double lowCutHz, double highCutHz, bool on);

// Reverb, "Cauda no tempo": barra do som direto, primeiras reflexões e a queda (tracejado: agudos, que o
// amortecimento encurta). Ajustes de 0 a 1; preDelay em segundos. card = peça da cadeia.
void reverbTail(juce::Graphics& g, juce::Rectangle<float> area, double room, double damping, double mix, double preDelay,
                bool on, bool card);
// Reverb, "Largura": leque de abertura estéreo (0 a 1).
void reverbWidth(juce::Graphics& g, juce::Rectangle<float> area, double width, bool on);
// Célula "Cauda" da peça: duração estimada e barra de 0 a 6 s.
void reverbTailCell(juce::Graphics& g, juce::Rectangle<float> area, double seconds, bool on);

// Últimos ~3 s de nível de entrada e saída, em dB.
struct History {
    static constexpr std::size_t size = 90;
    std::array<float, size> in{}, out{};
    History() { in.fill(-100.0f), out.fill(-100.0f); }
    void push(float inDb, float outDb);
};
void levelHistory(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double thresholdDb, bool on);

// Gate, "Nível": fundo é a entrada no tempo, linha é a saída, tracejado é o limiar (cheio enquanto se arrasta).
void gateLevel(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double thresholdDb, bool open, bool on,
               bool dragging);

// Janela do amp, "Entrada": o sinal no tempo, a saída do gate em cima e o limiar. open = gate aberto agora.
void ampGate(juce::Graphics& g, juce::Rectangle<float> area, const History& history, double inputDb, double gateDb, bool open,
             bool on);

// Onda do overdrive (0) ou da distortion (1): tracejado é a entrada (seno), cheio é a saída. drive em dB.
void driveWave(juce::Graphics& g, juce::Rectangle<float> area, int type, double driveDb, bool on, bool card);

// Amp: a curva do modelo (fundo; dB em frequências logarítmicas de 20 Hz a 20 kHz) e com o grave, médio e agudo
// (linha; botões de 0 a 10). Embaixo, o medidor de entrada com o risco do limiar do gate.
void ampResponse(juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& model, double bass, double mid,
                 double treble, bool on);
void ampInput(juce::Graphics& g, juce::Rectangle<float> area, double inputDb, double gateDb);

// Entra, Reduz, Sai (janela).
void compressorMeters(juce::Graphics& g, juce::Rectangle<float> area, const EffectMeter& meter, bool on);
// Célula "Redução" da peça: barra que cresce da direita, 0 a 20 dB.
void reductionCell(juce::Graphics& g, juce::Rectangle<float> area, double reductionDb, bool on);
}  // namespace daw::ui::fxgraph
