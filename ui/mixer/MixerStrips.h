#pragma once

#include "core/LevelInfo.h"
#include "ui/mixer/MixerPaint.h"

#include <functional>

namespace daw::ui::mixer {
// Canais do mixer (faixas e grupos) lado a lado; o Viewport da MixerView rola quando não cabem.
class MixerStrips : public MixerSurface {
public:
    explicit MixerStrips(Backend& backend);

    void setChannels(std::vector<ChannelModel> channels);
    void setLevels(const std::vector<LevelInfo>& levels);  // só os medidores, sem reler o projeto
    int longestChain() const;  // maior número de linhas de efeito entre os canais
    void setGeometry(float stripW, bool tall);
    void paint(juce::Graphics& g) override;
    // Arrasto de timbre: canal de faixa (não grupo) sob o ponto e o contorno de quem recebe.
    std::optional<Id> trackAt(juce::Point<int> at) const;
    void setDropTrack(std::optional<Id> track);

public:
    std::function<void(Id, juce::Component&, juce::Rectangle<int>)> onInstrument;

protected:
    void onClick(const MixHit& hit) override;
    bool setGain(const MixHit& hit, double db, bool continuing) override;
    bool setPan(const MixHit& hit, double pan, bool continuing) override;

private:
    void chooseInput(const MixHit& hit);  // menu dos canais de entrada (tela cheia)
    void paintStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& channel);
    void paintRows(juce::Graphics& g, juce::Rectangle<float>& body, const ChannelModel& channel);
    void paintTall(juce::Graphics& g);  // tela cheia (mockup Canais), em MixerTela.cpp
    void paintTallStrip(juce::Graphics& g, juce::Rectangle<float> area, const ChannelModel& channel, float effectBoxHeight);

    std::vector<ChannelModel> channels_;
    float stripW_ = kBottomStripW;
    bool tall_ = false;
    std::optional<Id> dropTrack_;
    juce::Rectangle<float> stripArea(std::size_t index) const;
    void paintDrop(juce::Graphics& g) const;
};
}  // namespace daw::ui::mixer