// Teste standalone do caminho de áudio do monitor (engine/MonitorBlock.h). Sem JUCE nem Tracktion.
// Compilar e rodar: g++ -std=c++20 -Wall -Wextra -Werror -I<raiz> tests/monitor_block_test.cpp -o <bin> && <bin>
#include "core/MonitorGate.h"
#include "engine/MonitorBlock.h"

#include <cstdio>
#include <vector>

namespace {
int failures = 0;

void check(bool ok, const char* name)
{
    std::printf("%s %s\n", ok ? "ok   " : "FALHA", name);
    if (!ok) {
        ++failures;
    }
}

// Buffer sintético com a mesma forma que o choc::ChannelArrayView usado pelo consumidor.
struct FakeView {
    unsigned channels;
    unsigned frames;
    const std::vector<float>* data;  // uma lista por canal
    unsigned getNumChannels() const { return channels; }
    unsigned getNumFrames() const { return frames; }
    float getSample(unsigned c, unsigned f) const { return data[c][f]; }
};

struct Out {
    std::vector<float> l, r;
    float* ptrs[2];
    explicit Out(std::size_t n) : l(n, 0.0f), r(n, 0.0f), ptrs{l.data(), r.data()} {}
};

bool same(const float* a, const std::vector<float>& b, std::size_t n)
{
    for (std::size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

void testLatencyZero()
{
    // Mesmo bloco que chega é o que sai no mesmo callback: nenhum bloco de atraso.
    std::vector<float> in(16);
    for (int i = 0; i < 16; ++i) in[i] = 0.01f * static_cast<float>(i);
    const std::vector<float> chans[2] = {in, in};
    daw::MonitorBlock block;
    block.store(FakeView{1, 16, chans});
    Out out(16);
    block.mix(out.ptrs, 2, 16, true);
    check(same(out.l.data(), in, 16) && same(out.r.data(), in, 16), "latência zero: mesmo bloco sai no mesmo callback");
}

void testStereoKeepsChannels()
{
    const std::vector<float> chans[2] = {std::vector<float>(8, 1.0f), std::vector<float>(8, -0.5f)};
    daw::MonitorBlock block;
    block.store(FakeView{2, 8, chans});
    Out out(8);
    block.mix(out.ptrs, 2, 8, true);
    check(out.l[0] == 1.0f && out.r[7] == -0.5f, "estéreo: L com L e R com R");
}

void testMonoToBoth()
{
    const std::vector<float> chans[1] = {std::vector<float>(8, 0.25f)};
    daw::MonitorBlock block;
    block.store(FakeView{1, 8, chans});
    Out out(8);
    block.mix(out.ptrs, 2, 8, true);
    check(out.l[3] == 0.25f && out.r[3] == 0.25f, "mono: mesmo sinal nos dois canais");
}

void testSumsIntoExistingAudio()
{
    const std::vector<float> chans[1] = {std::vector<float>(4, 0.5f)};
    daw::MonitorBlock block;
    block.store(FakeView{1, 4, chans});
    Out out(4);
    out.l.assign(4, 0.25f);
    block.mix(out.ptrs, 1, 4, true);
    check(out.l[0] == 0.75f, "soma: não substitui o áudio que já está no destino");
}

void testSubBlocks()
{
    std::vector<float> in(10);
    for (int i = 0; i < 10; ++i) in[i] = static_cast<float>(i + 1);
    const std::vector<float> chans[1] = {in};
    daw::MonitorBlock block;
    block.store(FakeView{1, 10, chans});
    Out out(10);
    block.mix(out.ptrs, 1, 4, true);
    float* tail[1] = {out.l.data() + 4};
    block.mix(tail, 1, 6, true);
    check(same(out.l.data(), in, 10), "sub-blocos: 4 + 6 reproduzem os 10 frames inteiros");
}

void testInaudibleConsumes()
{
    const std::vector<float> first[1] = {std::vector<float>(8, 9.0f)};
    const std::vector<float> second[1] = {std::vector<float>(8, 0.1f)};
    daw::MonitorBlock block;
    block.store(FakeView{1, 8, first});
    Out silent(8);
    block.mix(silent.ptrs, 1, 8, false);
    check(silent.l[0] == 0.0f, "inaudível: nada é somado");
    block.store(FakeView{1, 8, second});
    Out next(8);
    block.mix(next.ptrs, 1, 8, true);
    check(next.l[0] == 0.1f, "inaudível consome: o bloco seguinte não herda o trecho antigo");
}

void testNoBlockIsSilence()
{
    daw::MonitorBlock block;
    Out out(8);
    block.mix(out.ptrs, 2, 8, true);
    check(out.l[0] == 0.0f && out.r[7] == 0.0f, "sem bloco recebido: silêncio");
}

void testUnreadBlockIsReplaced()
{
    // Se o grafo não leu, o próximo bloco substitui: a latência não cresce.
    const std::vector<float> a[1] = {std::vector<float>(8, 0.3f)};
    const std::vector<float> b[1] = {std::vector<float>(8, 0.6f)};
    daw::MonitorBlock block;
    block.store(FakeView{1, 8, a});
    block.store(FakeView{1, 8, b});
    Out out(8);
    block.mix(out.ptrs, 1, 8, true);
    check(out.l[0] == 0.6f, "bloco não lido é substituído (fila não cresce)");
}

void testFramesClamped()
{
    const std::vector<float> big[1] = {std::vector<float>(daw::MonitorBlock::maxFrames + 500, 0.2f)};
    daw::MonitorBlock block;
    block.store(FakeView{1, static_cast<unsigned>(daw::MonitorBlock::maxFrames + 500), big});
    std::vector<float> dst(daw::MonitorBlock::maxFrames + 500, 0.0f);
    float* ptr[1] = {dst.data()};
    block.mix(ptr, 1, static_cast<int>(dst.size()), true);
    check(dst[daw::MonitorBlock::maxFrames - 1] == 0.2f && dst[daw::MonitorBlock::maxFrames] == 0.0f,
          "acima de maxFrames corta sem estourar");
}

void testSpansPublish()
{
    daw::MonitorSpans spans;
    auto [data0, count0] = spans.current();
    check(count0 == 0, "trechos: vazio antes de publicar");

    const daw::AudioSpan two[2] = {{1.0, 2.0}, {5.0, 6.0}};
    spans.publish(two, 2);
    auto [data1, count1] = spans.current();
    check(count1 == 2 && data1[1].start == 5.0, "trechos: publicação lida pela thread de áudio");

    const daw::AudioSpan one[1] = {{0.0, 0.5}};
    spans.publish(one, 1);
    auto [data2, count2] = spans.current();
    check(count2 == 1 && data2[0].end == 0.5, "trechos: a última publicação vence");

    // A cópia em leitura não é tocada por publicações seguintes; a próxima leitura pega a última.
    const auto held = spans.current();
    const daw::AudioSpan a[1] = {{3.0, 4.0}};
    const daw::AudioSpan b[1] = {{7.0, 8.0}};
    spans.publish(a, 1);
    spans.publish(b, 1);
    check(held.first[0].end == 0.5, "trechos: duas publicações não sobrescrevem a cópia em leitura");
    check(spans.current().first[0].start == 7.0, "trechos: leitura seguinte pega a última");

    std::vector<daw::AudioSpan> many(daw::MonitorSpans::capacity + 40, daw::AudioSpan{0.0, 1.0});
    spans.publish(many.data(), many.size());
    check(spans.current().second == daw::MonitorSpans::capacity, "trechos: acima da capacidade corta em 256");
}

void testGateWithSpans()
{
    // Trecho [1, 2): o gate decide com a posição do início do bloco.
    const daw::AudioSpan span{1.0, 2.0};
    const bool over = daw::isOverAudio(1.5, &span, 1);
    check(over && !daw::monitorAudible(daw::MonitorMode::automatic, true, over),
          "auto, tocando sobre clipe: não toca");
    check(daw::monitorAudible(daw::MonitorMode::automatic, false, over),
          "auto, parado sobre clipe: toca");
    check(daw::monitorAudible(daw::MonitorMode::on, true, over), "on, sobre clipe: toca");
    check(!daw::monitorAudible(daw::MonitorMode::off, false, false), "off: não toca");
}
}  // namespace

int main()
{
    testLatencyZero();
    testStereoKeepsChannels();
    testMonoToBoth();
    testSumsIntoExistingAudio();
    testSubBlocks();
    testInaudibleConsumes();
    testNoBlockIsSilence();
    testUnreadBlockIsReplaced();
    testFramesClamped();
    testSpansPublish();
    testGateWithSpans();
    std::printf("%s (%d falhas)\n", failures == 0 ? "TUDO OK" : "COM FALHA", failures);
    return failures == 0 ? 0 : 1;
}
