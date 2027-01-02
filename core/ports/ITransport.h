#pragma once

#include "core/Beats.h"
#include "core/Bpm.h"
#include "core/CountIn.h"
#include "core/LoopInfo.h"
#include "core/Result.h"
#include "core/Seconds.h"
#include "core/Status.h"
#include "core/TransportState.h"

namespace daw {
class ITransport {
public:
    virtual ~ITransport() = default;
    virtual Status play() = 0;
    virtual Status stop() = 0;
    virtual Status record() = 0;
    virtual Status seek(Seconds position) = 0;
    virtual Result<Seconds> position() const = 0;
    // continuing: mesmo gesto do anterior (arrasto ou roda), sem novo passo de desfazer.
    virtual Status setTempo(Bpm tempo, bool continuing = false) = 0;
    virtual Status setLoop(Beats from, Beats to) = 0;
    virtual Status setLoopEnabled(bool enabled) = 0;
    virtual Status setMetronome(bool enabled) = 0;
    virtual Status setCountIn(CountIn countIn) = 0;
    // "Acertar o MIDI ao gravar": 0 desliga; 4, 8, 16 ou 32 levam o começo das notas à figura. Vale para o app.
    virtual void setRecordQuantise(int division) = 0;

    // Leituras para a interface (estado atual do transporte e das opções).
    virtual Result<TransportState> state() const = 0;
    virtual Result<Bpm> tempo() const = 0;
    virtual Result<LoopInfo> loop() const = 0;
    virtual Result<bool> metronome() const = 0;
    virtual Result<CountIn> countIn() const = 0;
    virtual Result<Beats> beats() const = 0;  // posição do cursor em tempos (semínimas)
};
}  // namespace daw
