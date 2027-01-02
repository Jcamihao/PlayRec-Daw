#pragma once

#include "core/Beats.h"
#include "core/Id.h"
#include "core/Quantisation.h"
#include "core/Result.h"
#include "core/Status.h"
#include <filesystem>
#include <vector>

namespace daw {
// Estado de lançamento de um clipe de slot. Slot sem entrada na lista está parado.
enum class LaunchState { queued, playing, stopping };

struct SlotLaunch {
    Id track;
    int scene;
    LaunchState state;
};

class ISession {
public:
    virtual ~ISession() = default;
    virtual Status ensureScenes(int count) = 0;
    virtual Result<Id> addMidiClip(Id track, int scene, Beats length) = 0;
    virtual Result<Id> importAudio(Id track, int scene, const std::filesystem::path& file) = 0;
    virtual Status launchClip(Id track, int scene) = 0;
    virtual Status launchScene(int scene) = 0;
    virtual Status stopTrack(Id track) = 0;
    virtual Status stopAll() = 0;
    virtual Status setQuantisation(Quantisation quantisation) = 0;
    // "Ir para a próxima cena ao disparar" (vale para o app): depois de launchScene, a escolhida é a seguinte.
    virtual void setAdvanceOnLaunch(bool advance) = 0;
    virtual int selectedScene() const = 0;  // a última disparada, ou a seguinte com o avanço ligado
    virtual Status launchSelectedScene() = 0;

    // Leituras para a tela. Sem projeto aberto devolvem erro.
    virtual Result<int> sceneCount() const = 0;
    virtual Result<Quantisation> quantisation() const = 0;
    virtual Result<std::vector<SlotLaunch>> launches() const = 0;  // só os slots que estão tocando, na fila ou parando
    virtual Result<std::vector<Id>> tracksInSession() const = 0;   // faixas cujo som vem dos slots
};
}  // namespace daw
