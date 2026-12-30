#pragma once

#include "core/Beats.h"
#include "core/ClipInfo.h"
#include "core/Colour.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"
#include <filesystem>
#include <optional>
#include <vector>

namespace daw {
class IClips {
public:
    virtual ~IClips() = default;
    virtual Result<Id> importAudio(Id track, const std::filesystem::path& file, Beats at) = 0;
    virtual Result<Id> addMidi(Id track, Beats at, Beats length) = 0;
    virtual Status move(Id clip, Id track, Beats at) = 0;
    virtual Result<Id> split(Id clip, Beats at) = 0;
    virtual Status remove(Id clip) = 0;
    virtual Status removeAll(const std::vector<Id>& clips) = 0;  // um passo de desfazer só
    virtual Status setColour(Id clip, std::optional<Colour> colour) = 0;  // nullopt = padrão
    // Junta os clipes da mesma faixa, do primeiro ao último marcado (o que estiver no meio entra junto).
    // Áudio vira arquivo renderizado (vãos viram silêncio); MIDI vira um clipe com as notas e os controles.
    virtual Result<Id> consolidate(const std::vector<Id>& clips) = 0;
    virtual Result<std::vector<ClipInfo>> list() const = 0;
};
}  // namespace daw
