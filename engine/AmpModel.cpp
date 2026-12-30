#include "engine/AmpModel.h"

#include "core/IrSpectrum.h"
#include "core/SweepResponse.h"
#include "NAM/get_dsp.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <system_error>

namespace daw {
namespace {
std::string utf8Of(const std::filesystem::path& file)
{
    const auto text = file.u8string();
    return {text.begin(), text.end()};
}

// "Standard" ou "Lite" pelos canais das duas camadas da WaveNet: são os tamanhos fixos do treinador oficial do NAM
// (Standard 16 e 8, Lite 12 e 6). O arquivo não diz o nome do tamanho; qualquer outra forma fica sem.
std::string sizeOf(const nam::dspData& data)
{
    const auto& config = data.config;
    if (data.architecture != "WaveNet" || !config.is_object() || !config.contains("layers")) {
        return {};
    }
    const auto& layers = config["layers"];
    if (!layers.is_array() || layers.size() != 2 || !layers[0].contains("channels") || !layers[1].contains("channels")) {
        return {};
    }
    const auto& first = layers[0]["channels"];
    const auto& second = layers[1]["channels"];
    if (first == 16 && second == 8) {
        return "Standard";
    }
    return first == 12 && second == 6 ? "Lite" : "";
}

// O que foi gravado (metadata.gear_type, que pode faltar), o tamanho da rede e a taxa.
void describe(const nam::dspData& data, double rate, std::string& detail, std::string& brief)
{
    std::string gear;
    const auto& meta = data.metadata;
    if (meta.is_object() && meta.contains("gear_type") && meta["gear_type"].is_string()) {
        gear = meta["gear_type"].get<std::string>().find("cab") != std::string::npos ? "Amp e gabinete" : "Só o amp";
    }
    const auto tenths = std::lround(rate / 100.0);
    std::string khz = std::to_string(tenths / 10);
    if (tenths % 10 != 0) {
        khz += "," + std::to_string(tenths % 10);
    }
    khz += " kHz";
    const auto size = sizeOf(data);
    detail = (gear.empty() ? "" : gear + ". ") + (size.empty() ? "" : "Rede " + size + ", ") + khz + ".";
    brief = (gear.empty() ? "" : gear + ", ") + (size.empty() ? khz : size);
}
}  // namespace

AmpModel::AmpModel() = default;
AmpModel::~AmpModel() = default;

std::unique_ptr<AmpModel> AmpModel::load(const std::filesystem::path& file, double hostRate, std::string& error,
                                         LoadControl* control)
{
    // false: pediram para desistir
    const auto at = [control, &error](int percent) {
        if (control == nullptr) {
            return true;
        }
        control->percent = percent;
        if (!control->cancel) {
            return true;
        }
        error = "carga do modelo cancelada";
        return false;
    };
    if (!at(5)) {
        return nullptr;
    }
    std::error_code ignored;
    if (!std::filesystem::is_regular_file(file, ignored)) {
        error = "modelo NAM não encontrado: " + utf8Of(file);
        return nullptr;
    }
    try {
        std::unique_ptr<AmpModel> model(new AmpModel());
        nam::dspData data;
        model->dsp_ = nam::get_dsp(file, data);
        if (!model->dsp_ || model->dsp_->NumInputChannels() != 1 || model->dsp_->NumOutputChannels() != 1) {
            error = "modelo NAM inválido (precisa ser mono): " + utf8Of(file);
            return nullptr;
        }
        if (!at(40)) {
            return nullptr;
        }
        const double expected = model->dsp_->GetExpectedSampleRate();
        model->modelRate_ = expected >= 8000.0 ? expected : 48000.0;  // modelos antigos não dizem a taxa
        model->hostRate_ = hostRate;
        model->bridge_.init(hostRate, model->modelRate_, kMaxBlock);
        model->output_.assign(static_cast<std::size_t>(model->bridge_.maxInnerBlock()), 0.0f);
        model->dsp_->Reset(model->modelRate_, model->bridge_.maxInnerBlock());
        if (!at(60) || !model->measure(control)) {
            error = "carga do modelo cancelada";
            return nullptr;
        }
        describe(data, model->modelRate_, model->detail_, model->brief_);
        if (!at(100)) {
            return nullptr;
        }
        return model;
    } catch (const std::exception& e) {
        error = "modelo NAM inválido: " + utf8Of(file) + " (" + e.what() + ")";
        return nullptr;
    }
}

// Só na carga, fora da thread de áudio: passa a varredura pela rede na taxa dela e a zera de volta.
bool AmpModel::measure(LoadControl* control)
{
    const auto sweep = makeSweep(modelRate_);
    auto in = sweep;
    in.resize(kSweepFft, 0.0f);
    std::vector<float> out(kSweepFft, 0.0f);
    const int block = bridge_.maxInnerBlock();
    for (std::size_t done = 0; done < kSweepFft; done += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min(static_cast<std::size_t>(block), kSweepFft - done));
        float* input[1] = {in.data() + done};
        float* output[1] = {out.data() + done};
        dsp_->process(input, output, n);
        if (control != nullptr) {
            control->percent = 60 + static_cast<int>(39 * (done + static_cast<std::size_t>(n)) / kSweepFft);
            if (control->cancel) {
                return false;
            }
        }
    }
    transfer_ = transferPower(sweep, out);
    dsp_->Reset(modelRate_, block);
    return true;
}

std::vector<double> AmpModel::response(const std::vector<double>& freqs) const
{
    const double binHz = modelRate_ / static_cast<double>(kSweepFft);
    static const std::vector<double> middle{100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 5000.0};
    double mean = 0.0;
    for (const double db : irBandDb(transfer_, binHz, middle)) {
        mean += db / static_cast<double>(middle.size());
    }
    auto out = irBandDb(transfer_, binHz, freqs);
    for (double& db : out) {
        db -= mean;
    }
    return out;
}

void AmpModel::process(float* data, int n)
{
    bridge_.process(data, n, [this](float* block, int m) {
        float* in[1] = {block};
        float* out[1] = {output_.data()};
        dsp_->process(in, out, m);
        std::copy(output_.data(), output_.data() + m, block);
    });
}

void AmpModel::reset()
{
    bridge_.reset();
}
}  // namespace daw
