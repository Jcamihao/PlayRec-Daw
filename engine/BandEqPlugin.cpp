#include "engine/BandEqPlugin.h"

#include <cmath>
#include <cstdlib>
#include <memory>

namespace daw {
namespace {
const std::vector<BandLayout>& allLayouts()
{
    static const std::vector<BandLayout> layouts = [] {
        // Q dos gráficos: a largura de cada banda, em oitavas, vira Q = 1 / (2 senh(ln2/2 * BW)).
        const auto graphicQ = [](double octaves) {
            return 1.0 / (2.0 * std::sinh(std::log(2.0) / 2.0 * octaves));
        };
        const auto graphic = [&graphicQ](EffectKind kind, std::string xml, std::string name,
                                         const std::vector<double>& freqs, double octaves) {
            BandLayout layout{kind, std::move(xml), std::move(name), {}};
            for (const double f : freqs) {
                layout.bands.push_back({BandType::bell, f, graphicQ(octaves)});
            }
            return layout;
        };
        std::vector<BandLayout> v;
        v.push_back({EffectKind::eq3, "dawEq3", "EQ 3 bandas",
                     {{BandType::lowShelf, 100.0, 0.707}, {BandType::bell, 1000.0, 1.0}, {BandType::highShelf, 8000.0, 0.707}}});
        v.push_back({EffectKind::eq5, "dawEq5", "EQ 5 bandas",
                     {{BandType::lowShelf, 80.0, 0.707},
                      {BandType::bell, 250.0, 1.0},
                      {BandType::bell, 1000.0, 1.0},
                      {BandType::bell, 4000.0, 1.0},
                      {BandType::highShelf, 10000.0, 0.707}}});
        // Paramétrico de 8: todas planas de início; cada uma pode virar corte ou notch (bN-type).
        v.push_back({EffectKind::eq8, "dawEq8", "EQ 8 bandas",
                     {{BandType::lowShelf, 60.0, 0.707},
                      {BandType::bell, 150.0, 1.0},
                      {BandType::bell, 400.0, 1.0},
                      {BandType::bell, 1000.0, 1.0},
                      {BandType::bell, 2400.0, 1.0},
                      {BandType::bell, 5000.0, 1.0},
                      {BandType::bell, 9000.0, 1.0},
                      {BandType::highShelf, 14000.0, 0.707}}});
        // Gráficos em frequências ISO: 10 oitavas; 15 = um de cada dois terços de oitava (31,5 Hz a 20 kHz); 31 = terços.
        v.push_back(graphic(EffectKind::geq10, "dawGeq10", "EQ gráfico 10 bandas",
                            {31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000}, 1.0));
        v.push_back(graphic(EffectKind::geq15, "dawGeq15", "EQ gráfico 15 bandas",
                            {31.5, 50, 80, 125, 200, 315, 500, 800, 1250, 2000, 3150, 5000, 8000, 12500, 20000}, 2.0 / 3.0));
        v.push_back(graphic(EffectKind::geq31, "dawGeq31", "EQ gráfico 31 bandas",
                            {20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250,
                             1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000},
                            1.0 / 3.0));
        return v;
    }();
    return layouts;
}

// Tipo registrado no motor: cria o plugin com o layout certo.
class BandEqType : public tracktion::PluginManager::BuiltInType {
public:
    explicit BandEqType(const BandLayout& layout) : BuiltInType(toJuceString(layout.xmlType)), layout_(layout) {}
    tracktion::Plugin::Ptr create(tracktion::PluginCreationInfo info) override
    {
        return new BandEqPlugin(info, layout_);
    }

private:
    const BandLayout& layout_;
};

std::string idOf(std::size_t band) { return "b" + std::to_string(band + 1); }

bool isBandKey(const std::string& key, std::size_t& index, std::string& suffix, std::size_t bands)
{
    if (key.size() < 4 || key[0] != 'b') {
        return false;
    }
    const auto dash = key.find('-');
    if (dash == std::string::npos || dash < 2) {
        return false;
    }
    const auto digits = key.substr(1, dash - 1);
    for (const char c : digits) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    index = static_cast<std::size_t>(std::atoi(digits.c_str()));
    suffix = key.substr(dash + 1);
    return index >= 1 && index <= bands;
}
}  // namespace

const BandLayout* bandLayoutOf(EffectKind kind)
{
    for (const auto& layout : allLayouts()) {
        if (layout.kind == kind) {
            return &layout;
        }
    }
    return nullptr;
}

void registerBandEqTypes(tracktion::PluginManager& manager)
{
    for (const auto& layout : allLayouts()) {
        manager.registerBuiltInType(std::make_unique<BandEqType>(layout));
    }
}

BandEqPlugin::BandEqPlugin(tracktion::PluginCreationInfo info, const BandLayout& layout)
    : tracktion::Plugin(info), layout_(layout)
{
    auto* um = std::addressof(edit.getUndoManager());
    bands_.reserve(layout_.bands.size());
    for (std::size_t i = 0; i < layout_.bands.size(); ++i) {
        const auto& d = layout_.bands[i];
        const auto id = idOf(i);
        const auto label = "Banda " + std::to_string(i + 1);
        auto band = std::make_unique<Band>();
        band->freq = tracktion::ParameterWithStateValue(*this, toJuceString(id + "-freq"),
                                                        juce::Identifier((id + "_freq").c_str()),
                                                        toJuceString(label + " frequência"), static_cast<float>(d.freq),
                                                        juce::NormalisableRange<float>(20.0f, 20000.0f, 0.0f, 0.3f));
        band->gain = tracktion::ParameterWithStateValue(*this, toJuceString(id + "-gain"),
                                                        juce::Identifier((id + "_gain").c_str()),
                                                        toJuceString(label + " ganho (dB)"), 0.0f,
                                                        juce::NormalisableRange<float>(-12.0f, 12.0f));
        band->q = tracktion::ParameterWithStateValue(*this, toJuceString(id + "-q"),
                                                     juce::Identifier((id + "_q").c_str()),
                                                     toJuceString(label + " Q"), static_cast<float>(d.q),
                                                     juce::NormalisableRange<float>(0.1f, 18.0f, 0.0f, 0.5f));
        band->type.referTo(state, juce::Identifier((id + "_type").c_str()), um, static_cast<float>(static_cast<int>(d.type)));
        band->slope.referTo(state, juce::Identifier((id + "_slope").c_str()), um, 12.0f);
        band->on.referTo(state, juce::Identifier((id + "_on").c_str()), um, 1.0f);
        bands_.push_back(std::move(band));
    }
    out_ = tracktion::ParameterWithStateValue(*this, "out", juce::Identifier("out_gain"), "Saída (dB)", 0.0f,
                                              juce::NormalisableRange<float>(-12.0f, 12.0f));
}

BandEqPlugin::~BandEqPlugin() { notifyListenersOfDeletion(); }

BandSettings BandEqPlugin::settingsOf(const Band& band) const
{
    BandSettings s;
    s.enabled = band.on.get() >= 0.5f;
    s.type = static_cast<BandType>(std::clamp(static_cast<int>(std::lround(band.type.get())), 0, 5));
    s.slopeDb = static_cast<int>(std::lround(band.slope.get()));
    return s;
}

std::vector<BandSettings> BandEqPlugin::currentSettings() const
{
    std::vector<BandSettings> out;
    for (const auto& band : bands_) {
        BandSettings s = settingsOf(*band);
        s.freq = band->freq.getCurrentValue();
        s.gainDb = band->gain.getCurrentValue();
        s.q = band->q.getCurrentValue();
        out.push_back(s);
    }
    return out;
}

bool BandEqPlugin::isSetting(const std::string& key) const
{
    std::size_t index = 0;
    std::string suffix;
    return isBandKey(key, index, suffix, bands_.size()) && (suffix == "type" || suffix == "slope" || suffix == "on");
}

Status BandEqPlugin::checkSetting(const std::string& key, double value) const
{
    std::size_t index = 0;
    std::string suffix;
    if (!isBandKey(key, index, suffix, bands_.size())) {
        return Error{"parâmetro não encontrado (veja fx params)"};
    }
    if (suffix == "type") {
        if (value != std::floor(value) || value < 0 || value > 5) {
            return Error{"tipo fora de 0 a 5 (0 sino, 1 shelf grave, 2 shelf agudo, 3 corta-graves, 4 corta-agudos, 5 notch)"};
        }
        return success();
    }
    if (suffix == "slope") {
        if (value != 12 && value != 24 && value != 48) {
            return Error{"inclinação aceita só 12, 24 ou 48 dB/oitava"};
        }
        return success();
    }
    if (suffix == "on") {
        if (value != 0 && value != 1) {
            return Error{"use 0 (desligada) ou 1 (ligada)"};
        }
        return success();
    }
    return Error{"parâmetro não encontrado (veja fx params)"};
}

void BandEqPlugin::writeSetting(const std::string& key, double value)
{
    std::size_t index = 0;
    std::string suffix;
    isBandKey(key, index, suffix, bands_.size());
    auto& band = *bands_[index - 1];
    if (suffix == "type") {
        band.type = static_cast<float>(value);
    } else if (suffix == "slope") {
        band.slope = static_cast<float>(value);
    } else {
        band.on = static_cast<float>(value);
    }
}

void BandEqPlugin::listSettings(std::vector<EffectParamInfo>& out) const
{
    for (std::size_t i = 0; i < bands_.size(); ++i) {
        const auto& band = *bands_[i];
        const auto id = idOf(i);
        const auto label = "Banda " + std::to_string(i + 1);
        out.push_back({id + "-type", label + " tipo",
                       "0 sino, 1 shelf grave, 2 shelf agudo, 3 corta-graves, 4 corta-agudos, 5 notch", 0, 5,
                       static_cast<double>(band.type.get())});
        out.push_back({id + "-slope", label + " inclinação", "dB/oitava (12, 24 ou 48)", 12, 48,
                       static_cast<double>(band.slope.get())});
        out.push_back({id + "-on", label + " ligada", "0 desligada, 1 ligada", 0, 1,
                       static_cast<double>(band.on.get())});
    }
}

void BandEqPlugin::initialise(const tracktion::PluginInitialisationInfo& info)
{
    sampleRate_ = info.sampleRate;
    reset();
}

void BandEqPlugin::reset()
{
    for (auto& band : bands_) {
        band->primed = false;  // força o cálculo no primeiro bloco, sem rampa nem crossfade
        band->filter.reset();
    }
    outGain_.reset();
}

void BandEqPlugin::applyToBuffer(const tracktion::PluginRenderContext& fc)
{
    if (fc.destBuffer == nullptr) {
        return;
    }
    const juce::ScopedNoDenormals noDenormals;
    const int n = fc.bufferNumSamples;
    const int chans = juce::jmin(2, fc.destBuffer->getNumChannels());
    float* data[2] = {};
    for (int ch = 0; ch < chans; ++ch) {
        data[ch] = fc.destBuffer->getWritePointer(ch, fc.bufferStartSample);
    }
    // Suavização com constante de tempo de 20 ms, em passos de até 32 amostras: com o bloco inteiro
    // de uma vez, o ganho saltaria vários dB por passo quando o dispositivo usa blocos grandes.
    for (auto& band : bands_) {
        const auto targetFreq = static_cast<double>(band->freq.getCurrentValue());
        const auto targetGain = static_cast<double>(band->gain.getCurrentValue());
        const auto targetQ = static_cast<double>(band->q.getCurrentValue());
        if (!band->primed) {
            band->smFreq = targetFreq;
            band->smGain = targetGain;
            band->smQ = targetQ;
            band->primed = true;
        }
        auto s = settingsOf(*band);
        for (int done = 0; done < n;) {
            const int step = juce::jmin(32, n - done);
            const double k = 1.0 - std::exp(-static_cast<double>(step) / (0.02 * sampleRate_));
            band->smFreq += (targetFreq - band->smFreq) * k;
            band->smGain += (targetGain - band->smGain) * k;
            band->smQ += (targetQ - band->smQ) * k;
            s.freq = band->smFreq;
            s.gainDb = band->smGain;
            s.q = band->smQ;
            band->filter.update(s, sampleRate_);
            float* const part[2] = {chans > 0 ? data[0] + done : nullptr, chans > 1 ? data[1] + done : nullptr};
            band->filter.process(part, chans, step);
            done += step;
        }
    }
    const double outDb = out_.getCurrentValue();
    for (int done = 0; done < n; done += 32) {
        const int step = juce::jmin(32, n - done);
        float* const part[2] = {chans > 0 ? data[0] + done : nullptr, chans > 1 ? data[1] + done : nullptr};
        outGain_.process(part, chans, step, outDb, sampleRate_);
    }
}

void BandEqPlugin::restorePluginStateFromValueTree(const juce::ValueTree& v)
{
    for (auto& band : bands_) {
        band->freq.setFromValueTree(v);
        band->gain.setFromValueTree(v);
        band->q.setFromValueTree(v);
    }
    out_.setFromValueTree(v);
}
}  // namespace daw
