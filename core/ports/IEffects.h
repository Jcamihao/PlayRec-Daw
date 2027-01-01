#pragma once

#include "core/Effect.h"
#include "core/Id.h"
#include "core/Result.h"
#include "core/Status.h"

#include <string>
#include <vector>

namespace daw {
class IEffects {
public:
    virtual ~IEffects() = default;
    // Efeito entra antes do fader da faixa ou grupo, depois dos efeitos que já estão lá.
    virtual Result<Id> add(Id track, EffectKind kind) = 0;
    virtual Status remove(Id effect) = 0;
    // index é a posição entre os efeitos internos da faixa (0 = primeiro).
    virtual Status move(Id effect, int index) = 0;
    virtual Status setEnabled(Id effect, bool enabled) = 0;  // desligado = bypass
    // Gabinete IR e amp: troca o .wav ou o .nam (com undo) se o arquivo for válido; inválido não muda nada.
    // path vazio remove o arquivo ou o modelo (o som passa limpo).
    virtual Status setIr(Id effect, const std::string& path) = 0;
    virtual Result<IrInfo> ir(Id effect) const = 0;
    // Só amp: como setIr, mas em segundo plano. O caminho é gravado (um passo de desfazer) quando a carga termina;
    // até lá o som passa limpo. Precisa do laço de mensagens rodando.
    virtual Status loadModel(Id effect, const std::string& path) = 0;
    virtual Result<ModelLoad> modelLoad(Id effect) const = 0;
    virtual Status cancelModelLoad(Id effect) = 0;  // o modelo de antes fica
    virtual Result<std::vector<EffectInfo>> list(Id track) const = 0;
    virtual Result<std::vector<EffectParamInfo>> params(Id effect) const = 0;
    // value na unidade de EffectParamInfo::unit; fora do intervalo devolve erro.
    // continuing = mesmo gesto da chamada anterior (arrasto): não abre outro passo de desfazer.
    virtual Status setParam(Id effect, const std::string& key, double value, bool continuing = false) = 0;
    // Medidores do compressor, do gate e do amp (outDb = depois do gate, reductionDb = ganho do gate); os demais devolvem erro.
    virtual Result<EffectMeter> meter(Id effect) const = 0;
    // Ganho em dB de um EQ de bandas (bandas ligadas) em cada frequência de freqs (Hz), na taxa sampleRate.
    // No gabinete IR: o ganho do arquivo carregado, sem cortes, volume nem mistura (sampleRate não é usado).
    // No amp: a curva do próprio modelo, sem os botões, com o meio em 0 dB (sampleRate não é usado).
    virtual Result<std::vector<double>> response(Id effect, double sampleRate, const std::vector<double>& freqs) const = 0;
};
}  // namespace daw
