#pragma once

#include "core/ports/IPreview.h"
#include "engine/EngineContext.h"

#include <memory>

namespace daw {
// Toca o arquivo direto no dispositivo do motor, fora do Edit. Sem dispositivo aberto não sai som.
class TracktionPreview : public IPreview {
public:
    explicit TracktionPreview(EngineContext& context);
    ~TracktionPreview() override;

    Result<SampleInfo> inspect(const std::filesystem::path& file, int bins) override;
    Status play(const std::filesystem::path& file) override;
    void stop() override;
    bool playing() const override;
    double progress() const override;
    void setGainDb(double db) override;
    double gainDb() const override;

private:
    struct Player;
    EngineContext& context_;
    std::unique_ptr<Player> player_;  // criado no primeiro play
    double gainDb_ = -6.0;
};
}  // namespace daw
