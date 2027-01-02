// Teste standalone do núcleo da separação (core/StemJob.h, core/JsonLine.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/stem_job_test.cpp -o <bin> && <bin>
#include "core/StemJob.h"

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

using daw::StemEventKind;

void testParse()
{
    const auto progress = daw::parseStemEvent(R"({"type":"progress","stage":"separate","pct":42})");
    check(progress && progress->kind == StemEventKind::progress && progress->pct == 42.0, "progresso com pct");
    const auto stem = daw::parseStemEvent(R"({"type":"stem","name":"vocals","path":"C:\\pasta\\vocals.wav"})");
    check(stem && stem->kind == StemEventKind::stem && stem->name == "vocals", "stem com nome");
    check(stem && stem->path == "C:\\pasta\\vocals.wav", "caminho com barra invertida escapada");
    const auto error = daw::parseStemEvent(R"({"type":"error","message":"dependências ausentes: demucs"})");
    check(error && error->kind == StemEventKind::error && error->message == "dependências ausentes: demucs", "erro com mensagem");
    const auto done = daw::parseStemEvent(R"({"type":"done","stems":["vocals"],"out_dir":"x"})");
    check(done && done->kind == StemEventKind::done, "done");
    const auto cancelled = daw::parseStemEvent(R"({"type":"cancelled"})");
    check(cancelled && cancelled->kind == StemEventKind::cancelled, "cancelled");
    const auto unknown = daw::parseStemEvent(R"({"type":"novo-evento"})");
    check(unknown && unknown->kind == StemEventKind::unknown, "tipo desconhecido não quebra");
    check(!daw::parseStemEvent("Downloading checkpoint: 12%"), "linha sem JSON ignorada");
    const auto clamped = daw::parseStemEvent(R"({"type":"progress","pct":250})");
    check(clamped && clamped->pct == 100.0, "pct acima de 100 limitado");
}

void testUnicodeAndEscapes()
{
    // Python com ensure_ascii escreve acento como escape de 4 dígitos e emoji como par substituto.
    const auto msg = daw::parseStemEvent(R"({"type":"progress","message":"separa\u00e7\u00e3o \ud83c\udfb5 \"ok\""})");
    check(msg && msg->message == "separa\xC3\xA7\xC3\xA3o \xF0\x9F\x8E\xB5 \"ok\"", "acento e par substituto viram UTF-8");
    const auto broken = daw::jsonString(R"({"type":"x","message":"sem fechar)", "message");
    check(!broken.has_value(), "aspas não fechadas recusadas");
}

void testOptions()
{
    daw::StemOptions all;
    const auto full = daw::checkedOptions(all);
    check(full.ok() && full.value().keep.size() == 4, "lista vazia vira os 4 stems do modelo padrão");
    daw::StemOptions six;
    six.model = daw::StemModel::htdemucs6;
    six.keep = {"piano", "vocals"};
    const auto ordered = daw::checkedOptions(six);
    check(ordered.ok() && ordered.value().keep == std::vector<std::string>({"vocals", "piano"}),
          "stems saem na ordem do modelo");
    daw::StemOptions wrong;
    wrong.keep = {"guitar"};
    check(!daw::checkedOptions(wrong).ok(), "guitarra não existe no roformer_hybrid");
    check(daw::stemModelFromName("htdemucs_6s") == daw::StemModel::htdemucs6, "nome do modelo 6s");
    check(!daw::stemModelFromName("outro").has_value(), "modelo desconhecido recusado");
    check(daw::stemModelFromName("drumsep") == daw::StemModel::drumSplit, "nome do drumsep");
    check(daw::stemModelFromName("vocals_split") == daw::StemModel::vocalsSplit, "nome do vocals_split");
    check(daw::stemModelFromName("guitar_split") == daw::StemModel::guitarSplit, "nome do guitar_split");
    daw::StemOptions kit;
    kit.model = daw::StemModel::drumSplit;
    kit.keep = {"hihat", "kick"};
    const auto kitOrdered = daw::checkedOptions(kit);
    check(kitOrdered.ok() && kitOrdered.value().keep == std::vector<std::string>({"kick", "hihat"}),
          "peças da bateria saem na ordem do modelo");
    daw::StemOptions wrongPart;
    wrongPart.model = daw::StemModel::guitarSplit;
    wrongPart.keep = {"kick"};
    check(!daw::checkedOptions(wrongPart).ok(), "peça da bateria não existe na guitarra");
    check(daw::stemLook("hihat").name == "Hi-hat" && daw::stemLook("solo").palette == 11, "visual das partes");
    check(daw::deviceFor(true) == "auto" && daw::deviceFor(false) == "cpu", "GPU liga auto, desligado força cpu");
    check(all.muteOriginal, "mutar a original é o padrão");
}

void testNames()
{
    check(daw::stemGroupName("ensaio") == "Stems de ensaio", "nome do grupo");
    check(daw::stemFileName("ensaio", "drums") == "ensaio_bateria", "nome do arquivo");
}
}  // namespace

int main()
{
    testParse();
    testUnicodeAndEscapes();
    testOptions();
    testNames();
    if (failures == 0) {
        std::printf("stem_job_test: todos passaram\n");
        return 0;
    }
    std::printf("stem_job_test: %d falha(s)\n", failures);
    return 1;
}
