// Regras da janela Separar Stems (core/StemWindow.h). Sem JUCE.
// g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/stem_window_test.cpp -o <bin> && <bin>
#include "core/StemWindow.h"

#include <cstdio>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    if (!ok) {
        ++failures;
        std::printf("FALHOU: %s\n", name);
    }
}
}  // namespace

int main()
{
    using namespace daw;
    check(stemFailureOf("RuntimeError: CUDA out of memory. Tried to allocate") == StemFailure::memory, "memória");
    check(stemFailureOf("[Errno 28] No space left on device") == StemFailure::disk, "disco");
    check(stemFailureOf("não foi possível ler o WAV x.wav") == StemFailure::audio, "áudio");
    check(stemFailureOf("código 1") == StemFailure::other, "outro");
    check(stemTimeText(1.0) == "cerca de 5 s", "mínimo de 5 s");
    check(stemTimeText(24.0) == "cerca de 25 s", "arredonda de 5 em 5");
    check(stemTimeText(150.0) == "cerca de 3 min", "minutos");
    check(stemEstimate(StemModel::htdemucs4, false, 150.0) == 170.0, "estimativa proporcional ao áudio");
    check(stemSizeText(330.0) == "330 MB" && stemSizeText(1400.0) == "1,4 GB", "tamanhos");
    check(stemClock(75.0) == "1:15" && stemClock(5.4) == "0:05", "relógio");
    check(stemNeededMb(StemModel::htdemucs6, 100.0) > stemNeededMb(StemModel::htdemucs4, 100.0), "6 pede mais");
    check(stemSummary(0, true, 10.0) == "Marque pelo menos um instrumento.", "nenhum marcado");
    check(stemSummary(4, true, 14.0) == "Até 4 faixas, cerca de 15 s", "resumo com pular silêncio");
    check(stemSummary(1, false, 14.0) == "1 faixa, cerca de 15 s", "singular");

    StemEta eta;
    check(!eta.remaining(), "sem amostras");
    eta.add(0.0, 0.1);
    eta.add(5.0, 0.1);  // repetida não conta
    check(!eta.remaining(), "uma amostra só");
    eta.add(10.0, 0.3);
    check(eta.remaining() && std::abs(*eta.remaining() - 35.0) < 1e-9, "velocidade dos últimos trechos");

    check(stemFileName("ensaio", "vocals") == "ensaio_voz", "nome do arquivo");
    check(stemGroupName("ensaio") == "Stems de ensaio", "nome do grupo");
    check(stemsOf(StemModel::htdemucs4).size() == 4 && stemsOf(StemModel::htdemucs6).size() == 6, "stems por modo");
    check(stemModelFromName("htdemucs") == StemModel::htdemucs4, "modelo de 4");
    check(stemModelFromName(stemModelName(StemModel::fission)) == StemModel::fission, "nome do Stem Fission");
    check(stemsOf(StemModel::fission).size() == 4, "Stem Fission separa 4");
    check(stemFourModel(true, true) == StemModel::fission, "placa e Fission instalado: Fission");
    check(stemFourModel(true, false) == StemModel::htdemucs4, "instalação antiga: htdemucs");
    check(stemFourModel(false, true) == StemModel::htdemucs4, "processador: htdemucs");
    check(stemEstimate(StemModel::fission, true, 300.0) == 80.0, "5 min em 80 s na placa");
    check(stemEstimate(StemModel::drumSplit, true, 75.0) == 12.0, "drumsep 12 s na placa");
    check(stemEstimate(StemModel::vocalsSplit, false, 75.0) == 144.0, "voz 144 s no processador");
    check(stemEstimate(StemModel::guitarSplit, true, 150.0) == 20.0, "guitarra proporcional ao áudio");
    check(stemsOf(StemModel::drumSplit).size() == 6 && stemsOf(StemModel::vocalsSplit).size() == 2, "partes por modelo");

    std::printf("%s (%d falhas)\n", failures == 0 ? "ok" : "erro", failures);
    return failures == 0 ? 0 : 1;
}
