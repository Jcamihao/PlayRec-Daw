#include "engine/AmpModel.h"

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

// Ex.: "Só o amp, 48 kHz". gear_type vem dos metadados do treino e pode faltar.
std::string detailOf(const nam::dspData& data, double rate)
{
    std::string detail;
    const auto& meta = data.metadata;
    if (meta.is_object() && meta.contains("gear_type") && meta["gear_type"].is_string()) {
        const auto gear = meta["gear_type"].get<std::string>();
        detail = gear.find("cab") != std::string::npos ? "Amp e gabinete, " : "Só o amp, ";
    }
    const auto tenths = std::lround(rate / 100.0);
    detail += std::to_string(tenths / 10);
    if (tenths % 10 != 0) {
        detail += "," + std::to_string(tenths % 10);
    }
    return detail + " kHz";
}
}  // namespace

AmpModel::AmpModel() = default;
AmpModel::~AmpModel() = default;

std::unique_ptr<AmpModel> AmpModel::load(const std::filesystem::path& file, double hostRate, std::string& error)
{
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
        const double expected = model->dsp_->GetExpectedSampleRate();
        model->modelRate_ = expected >= 8000.0 ? expected : 48000.0;  // modelos antigos não dizem a taxa
        model->hostRate_ = hostRate;
        model->bridge_.init(hostRate, model->modelRate_, kMaxBlock);
        model->output_.assign(static_cast<std::size_t>(model->bridge_.maxInnerBlock()), 0.0f);
        model->dsp_->Reset(model->modelRate_, model->bridge_.maxInnerBlock());
        model->detail_ = detailOf(data, model->modelRate_);
        return model;
    } catch (const std::exception& e) {
        error = "modelo NAM inválido: " + utf8Of(file) + " (" + e.what() + ")";
        return nullptr;
    }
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
