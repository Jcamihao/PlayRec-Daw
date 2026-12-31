#pragma once

#include "core/ports/ITimbres.h"

namespace daw {
class EngineContext;

// Timbres em <Documentos>/PlayRec DAW/Timbres/<id>.timbre (XML), ou na pasta de DAW_TIMBRES_DIR (testes).
class TracktionTimbres : public ITimbres {
public:
    explicit TracktionTimbres(EngineContext& context) : context_(context) {}

    std::vector<TimbreInfo> list() const override;
    Result<TrackTimbre> onTrack(Id track) const override;
    Result<TimbrePreview> preview(const std::string& timbre, Id track) const override;
    Status apply(const std::string& timbre, Id track) override;
    Result<std::string> save(Id track, const std::string& name, const std::string& group, bool favorite,
                             bool replace) override;
    Status update(Id track) override;
    Status revert(Id track) override;
    Status detach(Id track) override;
    Status rename(const std::string& timbre, const std::string& name) override;
    Status setFavorite(const std::string& timbre, bool favorite) override;
    Status remove(const std::string& timbre) override;

private:
    EngineContext& context_;
};
}  // namespace daw
