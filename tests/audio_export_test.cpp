// g++ -std=c++20 -I. tests/audio_export_test.cpp -o /tmp/audio_export_test && /tmp/audio_export_test
#include "core/AudioExport.h"

#include <cassert>
#include <cstdio>
#include <vector>

using namespace daw::exporting;

int main()
{
    // nomes
    assert(safeName("Estrada à noite") == "Estrada à noite");
    assert(safeName(" a/b:c*?. ") == "a-b-c--");
    assert(safeName("   ").empty());
    assert(safeName("...").empty());
    assert(safeName("con") == "_con");
    assert(safeName("COM1.ao vivo") == "_COM1.ao vivo");
    assert(safeName("Conta") == "Conta");
    assert(fileName("Mix", Format::mp3) == "Mix.mp3");
    assert(trackFileName("Estrada à noite", 3, "Teclado", Format::wav) == "Estrada à noite, 3 Teclado.wav");
    assert(trackFileName("x", 1, "a/b", Format::flac) == "x, 1 a-b.flac");
    assert(formatFromName("Flac") == Format::flac && !formatFromName("ogg"));

    // posições
    assert(parsePosition("1.1.1") == 0.0);
    assert(parsePosition("9.1.1") == 32.0);
    assert(parsePosition("2.3.2") == 6.25);
    assert(parsePosition("3") == 8.0);
    assert(!parsePosition("") && !parsePosition("0.1.1") && !parsePosition("1.1.1.1") && !parsePosition("a"));
    assert(!parsePosition("1.") && !parsePosition("-2"));
    assert(formatPosition(0.0) == "1.1.1");
    assert(formatPosition(120.0) == "31.1.1");
    assert(formatPosition(6.25) == "2.3.2");

    // textos
    assert(formatDuration(75.0) == "1:15");
    assert(formatDuration(59.6) == "1:00");
    assert(formatMegabytes(9.44) == "9,4 MB");
    assert(formatMegabytes(21.6) == "22 MB");
    Encoding e;
    assert(std::fabs(estimatedMegabytes(e, 75.0, 1) - 21.6) < 0.001);  // 24 bits, 48 kHz, estéreo
    e.format = Format::mp3;
    assert(std::fabs(estimatedMegabytes(e, 75.0, 2) - 6.0) < 0.001);

    // combinações
    Encoding bad{Format::mp3, 32, 100, 96000};
    bad = sanitised(bad);
    assert(bad.bits == 16 && bad.kbps == 320 && bad.sampleRate == 48000);
    Encoding mono;
    mono.format = Format::mp3;
    mono.mono = true;
    assert(sanitised(mono).kbps == kMp3MonoKbps);
    assert(sanitised(Encoding{Format::flac, 32}).bits == 24);
    assert(sanitised(Encoding{Format::wav, 32, 320, 12345}).sampleRate == 48000);

    // análise: cauda, pico, pontos acima de 0 dB
    std::vector<float> left(48000, 0.0f);
    left[10] = 1.5f;
    left[11] = 1.2f;       // mesmo ponto
    left[10000] = -1.1f;   // outro
    left[20000] = 0.5f;
    left[30000] = 0.00001f;  // abaixo do silêncio
    Scan scan(48000.0);
    scan.add(left.data(), nullptr, 24000);  // em blocos
    scan.add(left.data() + 24000, nullptr, 24000);
    assert(scan.peak() == 1.5f);
    assert(scan.overPoints() == 2);
    assert(scan.length(15000, 48000, true) == 20001);
    assert(scan.length(25000, 48000, true) == 25000);
    assert(scan.length(15000, 48000, false) == 15000);
    assert(scan.length(60000, 48000, false) == 48000);

    assert(std::fabs(normaliseGain(0.5f) * 0.5f - kNormaliseTarget) < 1e-6);
    assert(normaliseGain(0.0f) == 1.0f);

    // quantização
    Quantiser q16(16, false);
    assert(q16(0.0f) == 0);
    assert(q16(1.0f) == 32767 * 65536);
    assert(q16(-1.0f) == -32768 * 65536);
    assert(q16(2.0f) == 32767 * 65536);
    Quantiser q24(24, true);  // dither só em 16 bits
    assert(q24(0.5f) == (1 << 22) * 256);
    Quantiser dithered(16, true);
    bool moved = false;
    double sum = 0.0;
    for (int i = 0; i < 20000; ++i) {
        const auto v = dithered(0.25f / 32768.0f) / 65536;  // um quarto de LSB: some sem dither
        assert(v >= -1 && v <= 2);
        moved = moved || v != 0;
        sum += v;
    }
    assert(moved && std::fabs(sum / 20000 - 0.25) < 0.03);

    // ajustes do projeto
    Settings s;
    s.origin = Origin::track;
    s.track = 123456789012ULL;
    s.range = Range::custom;
    s.from = "2.1.1";
    s.to = "5.1.1";
    s.tail = false;
    s.format = Format::flac;
    s.bits = 16;
    s.kbps = 192;
    s.sampleRate = 44100;
    s.dither = false;
    s.mono = true;
    s.normalise = true;
    s.name = "a=b\nc";
    s.folder = "D:\\Música";
    const auto back = fromText(toText(s));
    assert(back.origin == Origin::track && back.track == s.track && back.range == Range::custom);
    assert(back.from == "2.1.1" && back.to == "5.1.1" && !back.tail && back.format == Format::flac);
    assert(back.bits == 16 && back.kbps == 192 && back.sampleRate == 44100 && !back.dither && back.mono);
    assert(back.normalise && back.name == "a=b c" && back.folder == s.folder);
    assert(fromText("").bits == 24 && fromText("lixo\ntipo=9\nbits=x").format == Format::wav);

    std::puts("audio_export_test: ok");
}
