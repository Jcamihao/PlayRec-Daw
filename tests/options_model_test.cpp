// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/options_model_test.cpp
#include "ui/options/OptionsModel.h"

#include <cassert>

using namespace daw;
using namespace daw::ui::options;

namespace {
const Row* find(const std::vector<Group>& groups, const std::string& id)
{
    for (const auto& group : groups) {
        for (const auto& row : group.rows) {
            if (row.id == id) {
                return &row;
            }
        }
    }
    return nullptr;
}
}  // namespace

int main()
{
    Preferences prefs;
    Facts facts;
    {
        auto models = buildSection("modelos", prefs, facts);
        assert(find(models, "python")->value == "Falta instalar");
        assert(find(models, "instalarstems")->disabled && find(models, "ondestems")->disabled);
        facts.stemPython = facts.stemInstaller = facts.stemGpu = facts.stemSix = true;
        models = buildSection("modelos", prefs, facts);
        assert(find(models, "msix")->value == "Instalado" && find(models, "mfission")->value == "Falta instalar");
        assert(find(models, "mdrumsep") && find(models, "mvozes") && find(models, "mguitarra")->value == "Falta instalar");
        assert(!find(models, "instalarstems")->disabled && find(models, "ondestems")->selected == 0);
    }
    facts.drivers = {"ASIO", "WASAPI"};
    facts.driver = 0;
    facts.outputs = {"UMC2"};
    facts.output = "UMC2";
    facts.rates = {44100.0, 48000.0};
    facts.rate = 48000.0;
    facts.buffers = {128, 256};
    facts.buffer = 256;

    auto audio = buildSection("audio", prefs, facts);
    assert(find(audio, "buffer")->value == "256 amostras");
    assert(find(audio, "taxa")->value == "48 kHz" && rateLabel(44100.0) == "44,1 kHz");
    assert(find(audio, "atraso")->value == "10,7 ms");
    assert(find(audio, "saida")->soon);
    assert(!find(audio, "driver")->disabled && warningFor("audio", facts).empty());
    assert(find(audio, "dispEntrada") == nullptr);

    facts.recording = true;
    audio = buildSection("audio", prefs, facts);
    for (const auto* id : {"driver", "disp", "taxa", "buffer", "teste"}) {
        assert(find(audio, id)->disabled);
    }
    assert(!warningFor("audio", facts).empty() && !warningFor("gravacao", facts).empty());
    assert(warningFor("midi", facts).empty());
    assert(find(buildSection("gravacao", prefs, facts), "formato")->disabled);

    // Sem desenho do modo de mapa: desligados, com "em breve".
    const std::pair<const char*, const char*> later[]{{"midi", "mapmidi"}, {"midi", "mapteclas"}};
    for (const auto& [section, id] : later) {
        const auto groups = buildSection(section, prefs, facts);
        assert(find(groups, id)->soon && find(groups, id)->disabled);
    }

    facts.missingDevice = "UMC2";
    assert(find(buildSection("audio", prefs, facts), "disp")->value == "UMC2 (desligada)");

    // cartão da atualização (mockups OpSobre*)
    Facts app;
    app.version = "0.1.0";
    app.update.state = UpdateState::available;
    app.update.version = "0.1.1";
    app.update.notes = {"a"};
    assert((detail::updateCard(app).options == std::vector<std::string>{"Baixar", "Ver o que muda"}));
    app.update.state = UpdateState::ready;
    assert((detail::updateCard(app).options == std::vector<std::string>{"Ver o que muda", "Instalar e reabrir"}));
    app.recording = true;
    assert((detail::updateCard(app).options == std::vector<std::string>{"Abrir janela"}));
    app.update.state = UpdateState::downloading;
    assert(detail::updateCard(app).on);
    app.update.percent = 100;
    assert(detail::updateCard(app).value == "Conferindo a assinatura");
    app.update.state = UpdateState::error;
    app.update.message = "rede indisponível";
    assert(detail::updateCard(app).value == "Sem conexão com a internet");

    assert(sectionIndex("sobre") == 8 && sectionIndex("nada") == 0);
    for (const auto& section : sections) {
        assert(!buildSection(section.id, prefs, facts).empty());
    }
}
