#include "core/InstrumentChoice.h"

#include <cassert>
#include <iostream>

int main()
{
    using namespace daw;
    const std::vector<PluginDesc> plugins{{"b", "Órgão", true}, {"r", "Reverb", false}, {"a", "Bateria eletrônica", true}};

    const auto all = instrumentGroups(plugins, "");
    assert(all.size() == 2 && all[0].title == "Do PlayRec" && all[0].items.size() == 2);
    assert(all[1].items.size() == 2);  // efeito não entra
    assert(all[1].items[0].name == "Bateria eletrônica" && all[1].items[1].name == "Órgão");

    const auto accent = instrumentGroups(plugins, "  ORGAO ");
    assert(accent.size() == 1 && accent[0].items.size() == 1 && accent[0].items[0].identifier == "b");
    const auto byType = instrumentGroups(plugins, "amostras");
    assert(byType.size() == 1 && byType[0].items[0].source == InstrumentSource::sfz);
    assert(instrumentGroups(plugins, "harpa").empty());

    TrackInstrument current;
    assert(sameInstrument({}, current));
    current.source = InstrumentSource::vst;
    current.identifier = "a";
    assert(sameInstrument({InstrumentSource::vst, "a", "x"}, current));
    assert(!sameInstrument({InstrumentSource::vst, "b", "x"}, current));

    assert(noticePlaced("Sampler SFZ", "Teclado", "").detail == "A faixa já pode tocar.");
    assert(noticePlaced("Cordas", "Teclado", "Órgão").detail == "No lugar de Órgão. Os efeitos ficaram.");
    assert(noticeFailed("Cordas", "Órgão", "Teclado").detail == "Órgão continua em Teclado.");

    InstrumentLoad load{{InstrumentSource::vst, "c", "Cordas"}, "Piano", 100.0, false};
    assert(load.title() == "Carregando Cordas" && load.detail(101.0) == "Piano segue tocando até terminar.");
    assert(!load.slow(109.9) && load.slow(110.0));
    assert(load.detail(111.0) == "Está demorando mais que o normal. Piano segue tocando até terminar.");
    load.previous.clear();
    assert(load.detail(101.0) == "A faixa toca quando terminar.");
    load.failed = true;
    assert(load.title() == "Cordas não abriu" && !load.slow(200.0));

    const InstrumentChoice piano{InstrumentSource::sfz, "", "Sampler SFZ"};
    DropSpot spot;
    assert(dropHint(piano, spot) == "Solte numa faixa MIDI ou no espaço vazio");
    spot.inside = true;
    assert(dropHint(piano, spot) == "Criar uma faixa MIDI");
    spot.track = 7;
    spot.name = "Guitarra";
    assert(dropHint(piano, spot) == "Guitarra é de áudio. Solte fora das faixas para criar uma");
    spot.midi = true;
    spot.name = "Teclado";
    assert(dropHint(piano, spot) == "Pôr em Teclado");
    spot.current = {1, InstrumentSource::drumRack, "", "Drum rack", false};
    assert(dropHint(piano, spot) == "Trocar Drum rack em Teclado");
    spot.current = {1, InstrumentSource::sfz, "", "Sampler SFZ", false};
    assert(dropHint(piano, spot) == "Já está em Teclado");

    std::cout << "instrument_choice ok\n";
    return 0;
}
