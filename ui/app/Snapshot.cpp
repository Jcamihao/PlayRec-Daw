#include "ui/app/Snapshot.h"
#include "ui/options/OptionsModel.h"
#include "ui/splash/Splash.h"
#include "ui/update/UpdateModel.h"

#include "core/Automation.h"
#include "core/Beats.h"
#include "core/Colour.h"
#include "core/Id.h"
#include "core/Bpm.h"
#include "core/GainDb.h"
#include "core/Pan.h"
#include "core/TrackKind.h"
#include "engine/Backend.h"
#include "ui/chain/AddMenu.h"
#include "ui/fx/FxModel.h"
#include "ui/fx/FxView.h"
#include "ui/session/SessionView.h"
#include "ui/shell/FitView.h"
#include "ui/shell/MainView.h"
#include "ui/timeline/TimelineView.h"
#include "ui/theme/ThemeStore.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "core/ports/ISampler.h"
#include "core/ports/ITimbres.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <map>
#include <optional>
#include <memory>
#include <string>
#include <vector>

namespace daw::ui {
namespace {
struct Shot {
    juce::String theme;
    int width;
    int height;
    Preview preview;
    juce::String name;
    int navigator = -1;  // -1: o padrão do tamanho; 0 recolhido; 1 aberto
    int tracks = 0;      // 0: o exemplo; N: exatamente N faixas (o exemplo volta depois da cena)
    int navWidth = 0;    // 0: a preferência; senão a largura do navegador (sem gravar)
    int headerWidth = 0; // 0: a preferência; senão a largura do cabeçalho da timeline (sem gravar)
    bool sample = false; // o exemplo (4 faixas com clipes) antes da cena
    int fx = -1;         // índice em fx::fxSpecs(): a primeira faixa fica só com este efeito
    int ir = 0;          // gabinete: 1 com arquivo, 2 arquivo sumido, 3 arquivo inválido
    bool automate = false;  // dois parâmetros do efeito (fx) ganham curva de automação
    int inst = 0;           // instrumento na única faixa (ver setInstrument)
    bool signal = false;    // a tela do efeito nasce com um sinal de exemplo (gate e amp)
    bool loading = false;   // o amp aparece carregando
    std::string options{};  // seção da janela Opções ("" = fechada)
    std::string state{};    // estado de exemplo: gravando, desligado, escaneando, nova, baixando, pronta, erro, lista
    std::string update{};   // estado da janela de atualização ("" = fechada)
};

// Fatos de exemplo dos mockups Op*: nada vem do motor.
options::Facts demoFacts(const std::string& state)
{
    options::Facts f;
    f.drivers = {"ASIO", "WASAPI", "WASAPI baixa latência"};
    f.driver = 0;
    f.outputs = {"Behringer UMC2", "Alto-falantes Realtek"};
    f.output = "Behringer UMC2";
    f.rates = {44100.0, 48000.0, 88200.0, 96000.0};
    f.rate = 48000.0;
    f.buffers = {64, 128, 256, 512, 1024};
    f.buffer = 256;
    f.driverPanel = true;
    f.inputs = {{"Entrada 1", "Voz", true}, {"Entrada 2", "Guitarra", true}, {"Entrada 1+2", "Estéreo", false}};
    f.channelsWithoutTrack = 2;
    f.midi = {{"Teclado USB", true}, {"Pads USB", false}};
    f.countIn = 1;
    f.quantisation = 2;
    f.projectsFolder = "D:\\Música\\PlayRec\\Projetos";
    f.libraryFolder = "D:\\Música\\PlayRec\\Biblioteca";
    f.pluginFolders = {{"C:\\Program Files\\Common Files\\VST3", 14, false, false},
                       {"D:\\Plugins", 3, true, false},
                       {"E:\\VST3", 0, true, true}};
    f.scan.known = 17;
    f.blocked = {"C:\\Program Files\\Common Files\\VST3\\Eco de fita.vst3"};
    f.projectName = "Estrada à noite";
    f.bpm = 96.0;
    f.version = DAW_VERSION;
    f.update.state = options::UpdateState::current;
    f.update.version = "9.9.0";
    f.update.sizeMb = 84;
    f.update.percent = 46;
    f.update.notes = {"Tema Mercúrio, claro, como padrão.", "Exportar uma faixa por arquivo.",
                      "Correção: o medidor não trava mais ao trocar de dispositivo."};
    f.update.message = "Sem conexão com a internet. O app funciona sem ela.";
    if (state == "gravando") {
        f.recording = true;
    } else if (state == "desligado") {
        f.missingDevice = "Behringer UMC2";
        f.output.clear();
    } else if (state == "escaneando") {
        f.scan = {true, "Sintetizador.vst3", 8, 17, 17};
    } else if (state == "nova") {
        f.update.state = options::UpdateState::available;
    } else if (state == "baixando") {
        f.update.state = options::UpdateState::downloading;
    } else if (state == "pronta") {
        f.update.state = options::UpdateState::ready;
    } else if (state == "erro") {
        f.update.state = options::UpdateState::error;
        f.update.message = "não foi possível conectar ao servidor de atualização";
    }
    return f;
}

// Telas de exemplo dos mockups At*: nada vem da rede.
update_window::Screen demoUpdate(const std::string& state)
{
    using options::UpdateState;
    auto fact = demoFacts("").update;
    fact.version = "0.1.1";
    fact.checkedAt = "18:40";
    fact.notes = {"Novo: Tema Mercúrio, claro, agora é o padrão.",
                  "Novo: Janela de Opções, com todas as seções em um lugar só.",
                  "Melhorou: Exportar áudio mostra o tamanho do arquivo antes de começar.",
                  "Corrigido: O medidor não trava mais quando você troca o dispositivo de áudio.",
                  "Corrigido: O nome da faixa volta a aparecer no Mixer depois de desagrupar."};
    fact.message = "A conexão caiu";
    update_window::Context context;
    context.installed = "0.1.0";
    context.installedNotes = fact.notes;
    context.projectName = "Estrada à noite";
    fact.state = UpdateState::ready;
    if (state == "disponivel") {
        fact.state = UpdateState::available;
    } else if (state == "muitas") {
        fact.state = UpdateState::available;
        for (const auto* extra : {"Novo: Exportar uma faixa por arquivo.", "Melhorou: A lista de plugins abre mais rápido.",
                                  "Melhorou: Arrastar um timbre mostra em que faixa ele vai cair.",
                                  "Corrigido: O clipe cortado no fim do loop não perde mais o último tempo.",
                                  "Corrigido: O projeto abre mesmo quando falta um arquivo de áudio."}) {
            fact.notes.emplace_back(extra);
        }
    } else if (state == "baixando") {
        fact.state = UpdateState::downloading;
    } else if (state == "conferindo") {
        fact.state = UpdateState::downloading;
        fact.percent = 100;
    } else if (state == "gravando") {
        context.recording = true;
    } else if (state == "tocando") {
        context.playing = true;
    } else if (state == "naosalvo") {
        context.asking = true;
    } else if (state == "internet") {
        fact.state = UpdateState::error;
        fact.message = "não foi possível conectar ao servidor de atualização";
    } else if (state == "interrompido") {
        fact.state = UpdateState::failed;
    } else if (state == "assinatura") {
        fact.state = UpdateState::signature;
    } else if (state == "emdia") {
        fact.state = UpdateState::current;
    } else if (state == "procurando") {
        fact.state = UpdateState::checking;
    }
    return update_window::screenFor(fact, context);
}

std::filesystem::path toPath(const juce::File& file)
{
    const auto utf8 = file.getFullPathName().toStdString();
    return std::filesystem::path{std::u8string{utf8.begin(), utf8.end()}};
}

std::vector<Shot> shotList()
{
    const std::vector<juce::String> themes{"mercurio", "espaco", "realeza", "marinho", "royal"};
    const std::vector<std::pair<int, int>> sizes{{1920, 1080}, {1280, 720}};
    std::vector<Shot> shots;
    for (const auto& theme : themes) {
        for (const auto& [width, height] : sizes) {
            shots.push_back({theme, width, height, Preview::none,
                             "timeline-" + theme + "-" + juce::String{width} + "x" + juce::String{height}});
        }
    }
    const std::vector<std::pair<Preview, juce::String>> dialogs{
        {Preview::menu, "menu-projeto"}, {Preview::unsaved, "nao-salvo"}, {Preview::exporting, "exportando"}, {Preview::error, "erro"},
        {Preview::noInput, "sem-entrada"}};
    for (const auto& [preview, name] : dialogs) {
        shots.push_back({"espaco", 1920, 1080, preview, "dialogo-" + name});
    }
    // Exportar áudio (mockups Exp* e FolhaExportar)
    const std::vector<std::pair<Preview, juce::String>> exports{
        {Preview::exportMenu, "menu"},     {Preview::exportSetup, "janela"},  {Preview::exportOrigin, "origem"},
        {Preview::exportMp3, "mp3"},       {Preview::exportCd, "cd"},         {Preview::exportChoose, "escolher"},
        {Preview::exportExists, "existe"}, {Preview::exportTracks, "faixas"}, {Preview::exportRunning, "varias"},
        {Preview::exportDone, "pronto"},   {Preview::exportFailed, "erro"}};
    for (const auto& [preview, name] : exports) {
        shots.push_back({"espaco", 1920, 1080, preview, "exp-" + name});
    }
    for (const auto* theme : {"mercurio", "realeza", "marinho", "royal"}) {
        shots.push_back({theme, 1920, 1080, Preview::exportSetup, juce::String{"exp-janela-"} + theme});
    }
    shots.push_back({"espaco", 1024, 600, Preview::exportSetup, "exp-janela-1024x600"});
    shots.push_back({"espaco", 1024, 600, Preview::exportDone, "exp-pronto-1024x600"});
    // Separar Stems e Detalhar (mockups St*, Dt* e FolhaStems)
    const std::vector<std::pair<Preview, juce::String>> stems{
        {Preview::stemsJanela, "janela"},   {Preview::stemsQuatro, "quatro"},     {Preview::stemsSemModelo, "sem-modelo"}, {Preview::stemsSemFission, "sem-fission"},
        {Preview::stemsGravando, "gravando"}, {Preview::stemsSeparando, "separando"}, {Preview::stemsPausa, "pausa"},
        {Preview::stemsPronto, "pronto"},   {Preview::stemsMemoria, "memoria"},   {Preview::stemsDisco, "disco"},
        {Preview::stemsAudio, "audio"},     {Preview::stemsBateria, "bateria"},   {Preview::stemsVoz, "voz"},
        {Preview::stemsGuitarra, "guitarra"}, {Preview::stemsRodape, "rodape"}};
    for (const auto& [preview, name] : stems) {
        shots.push_back({"espaco", 1920, 1080, preview, "stems-" + name});
    }
    for (const auto* theme : {"mercurio", "realeza", "marinho", "royal"}) {
        shots.push_back({theme, 1920, 1080, Preview::stemsJanela, juce::String{"stems-janela-"} + theme});
    }
    shots.push_back({"espaco", 1024, 600, Preview::stemsJanela, "stems-janela-1024x600"});
    shots.push_back({"espaco", 1024, 600, Preview::stemsSeparando, "stems-separando-1024x600"});
    // barra de menus e transporte: o quadro principal a 1920x1032 (área útil) e nas larguras em que a barra aperta
    for (const auto& [width, height] : std::vector<std::pair<int, int>>{{1920, 1032}, {1280, 720}, {1024, 600}}) {
        const auto size = juce::String{width} + "x" + juce::String{height};
        shots.push_back({"espaco", width, height, Preview::none, "topo-" + size, -1, 0, 0, 0, true});
        shots.push_back({"espaco", width, height, Preview::menu, "topo-menu-" + size, -1, 0, 0, 0, true});
    }
    // Cabeçalho da timeline nas três larguras do design (250 estreito, 480 largo; o padrão é a timeline acima).
    shots.push_back({"espaco", 1920, 1080, Preview::none, "cabecalho-250", -1, 0, 0, 250});
    shots.push_back({"espaco", 1920, 1080, Preview::none, "cabecalho-480", -1, 0, 0, 480});
    // Faixas com grupo, cor e vazio (1920x1080, tema espaço). Vazio por último: tira todas as faixas.
    shots.push_back({"espaco", 1920, 1080, Preview::groupOpen, "grupo-aberto"});
    shots.push_back({"espaco", 1920, 1080, Preview::groupCollapsed, "grupo-recolhido"});
    shots.push_back({"espaco", 1920, 1080, Preview::groupMenu, "grupo-menu"});
    shots.push_back({"espaco", 1920, 1080, Preview::colourTrack, "cor-faixa"});
    shots.push_back({"espaco", 1920, 1080, Preview::colourClip, "cor-clipe"});
    // ícones (FolhaMusica): aba Ícone no seletor e os ícones nas faixas do projeto
    shots.push_back({"espaco", 1920, 1080, Preview::iconTrack, "icone-faixa"});
    // automação (design FolhaFaixa): linha de volume na faixa Baixo, com pontos
    shots.push_back({"espaco", 1920, 1080, Preview::autoLane, "auto-faixa"});
    shots.push_back({"espaco", 1920, 1080, Preview::autoLane, "auto-250", -1, 0, 0, 250});
    shots.push_back({"espaco", 1920, 1080, Preview::autoLaneTall, "auto-expandida"});
    shots.push_back({"espaco", 1920, 1080, Preview::trackMenu, "faixa-menu"});
    shots.push_back({"espaco", 1024, 600, Preview::trackMenu, "faixa-menu-1024x600"});
    shots.push_back({"espaco", 1920, 1080, Preview::none, "icones-linhas"});
    shots.push_back({"espaco", 1920, 1080, Preview::heights, "alturas"});
    shots.push_back({"espaco", 1920, 1080, Preview::selection, "selecao"});
    // edição (FolhaEdicao): menus de botão direito, marca e aviso
    for (const auto& theme : themes) {
        shots.push_back({theme, 1920, 1080, Preview::editClip, "ed-menu-clipe-" + theme});
    }
    shots.push_back({"espaco", 1920, 1080, Preview::editClips, "ed-menu-clipes"});
    shots.push_back({"espaco", 1920, 1080, Preview::editEmpty, "ed-menu-vazio"});
    shots.push_back({"espaco", 1920, 1080, Preview::editNotice, "ed-aviso"});
    shots.push_back({"espaco", 1024, 600, Preview::editNotice, "ed-aviso-1024x600"});
    shots.push_back({"espaco", 1920, 1080, Preview::editPasted, "ed-colado"});
    for (const auto& theme : {juce::String{"espaco"}, juce::String{"realeza"}, juce::String{"marinho"}, juce::String{"royal"}}) {
        shots.push_back({theme, 1920, 1080, Preview::shortcuts, juce::String{"atalhos-"} + theme});
    }
    shots.push_back({"espaco", 1024, 600, Preview::shortcuts, "atalhos-1024x600"});
    // edição: mockups EdAvisoGravando, EdAvisoRecortar, EdCortado, EdConsolidaDepois, EdMinima*, EdMarinho/Realeza/Royal
    shots.push_back({"espaco", 1920, 1080, Preview::editRecording, "ed-gravando"});
    shots.push_back({"espaco", 1920, 1080, Preview::editCutNotice, "ed-recortar"});
    shots.push_back({"espaco", 1920, 1080, Preview::editCut, "ed-cortado"});
    shots.push_back({"espaco", 1920, 1080, Preview::editJoined, "ed-consolidada"});
    for (const auto& theme : {juce::String{"marinho"}, juce::String{"realeza"}, juce::String{"royal"}}) {
        shots.push_back({theme, 1920, 1080, Preview::editClipsTheme, juce::String{"ed-tema-"} + theme});
    }
    shots.push_back({"espaco", 1024, 600, Preview::editRecording, "ed-gravando-1024x600", -1, 0, 0, 250});
    shots.push_back({"espaco", 1024, 600, Preview::editClipsMin, "ed-clipes-1024x600", -1, 0, 0, 250});
    shots.push_back({"espaco", 1024, 600, Preview::editTracksMin, "ed-faixas-1024x600", -1, 0, 0, 250});
    shots.push_back({"espaco", 1024, 600, Preview::editMarkMin, "ed-marca-1024x600", -1, 0, 0, 250});
    // editor de clipe (ClipeAudio, PianoRoll, ClipeMinima)
    for (const auto& theme : {juce::String{"espaco"}, juce::String{"realeza"}}) {
        shots.push_back({theme, 1920, 1080, Preview::clipAudio, "clipe-audio-" + theme});
        shots.push_back({theme, 1920, 1080, Preview::clipMidi, "clipe-midi-" + theme});
    }
    shots.push_back({"espaco", 1440, 900, Preview::clipAudio, "clipe-audio-1440x900"});
    shots.push_back({"espaco", 1440, 900, Preview::clipMidi, "clipe-midi-1440x900"});
    shots.push_back({"espaco", 1024, 600, Preview::clipAudio, "clipe-audio-1024x600"});
    shots.push_back({"espaco", 1024, 600, Preview::clipMidi, "clipe-midi-1024x600"});
    shots.push_back({"espaco", 1440, 900, Preview::clipEmpty, "clipe-vazio"});
    // W e H (design AjusteW, AjusteH, AjusteMuitas): altura por quantidade de faixas (3 = três linhas, 8 = duas, 16 = uma)
    shots.push_back({"espaco", 1920, 1080, Preview::autoW, "ajuste-w"});
    shots.push_back({"espaco", 1920, 1080, Preview::autoH, "ajuste-h-3", -1, 3});
    shots.push_back({"espaco", 1920, 1080, Preview::autoH, "ajuste-h-8", -1, 8});
    shots.push_back({"espaco", 1920, 1080, Preview::autoWH, "ajuste-wh-16", -1, 16});
    // Mixer: painel fechado, solo, tela cheia (MixerTela) em 1920x1080 e 1280x720
    // comparação lado a lado com o mockup, no mesmo tamanho e com o mesmo projeto de exemplo
    for (const auto& [preview, name] : std::vector<std::pair<Preview, juce::String>>{{Preview::none, "main"},
             {Preview::session, "session"}, {Preview::mixerFull, "canais"}, {Preview::timelineEmpty, "vazio"},
             {Preview::fxChain, "plugins"}}) {
        const bool rail = preview == Preview::fxChain;  // o quadro EfCadeia tem o navegador recolhido
        shots.push_back({"espaco", 1920, 1032, preview, "cmp-" + name, rail ? 0 : 1, 0, rail ? 0 : 320, 0,
                         preview != Preview::timelineEmpty});
    }
    // quadro principal do mockup (1920x1032) com níveis de exemplo no mixer: compara mixer e rodapé
    shots.push_back({"espaco", 1920, 1032, Preview::none, "base-principal", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1920, 1032, Preview::mixerFullEffects, "base-mixer-cheio", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1920, 1032, Preview::session, "base-session"});
    shots.push_back({"espaco", 1920, 1032, Preview::selection, "base-selecao"});
    shots.push_back({"espaco", 1024, 600, Preview::none, "base-1024x600"});
    shots.push_back({"espaco", 1920, 1080, Preview::panelClosed, "painel-fechado"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerSolo, "mixer-solo"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFull, "mixer-tela-cheia"});
    shots.push_back({"espaco", 1280, 720, Preview::mixerFull, "mixer-tela-cheia-1280x720"});
    for (const auto& theme : {"realeza", "marinho", "royal"}) {
        shots.push_back({theme, 1920, 1080, Preview::none, juce::String{"mixer-painel-"} + theme});
        shots.push_back({theme, 1920, 1080, Preview::mixerFull, juce::String{"mixer-tela-cheia-"} + theme});
    }
    shots.push_back({"espaco", 1024, 600, Preview::mixerFull, "mixer-tela-cheia-1024x600"});
    shots.push_back({"espaco", 3840, 2160, Preview::mixerFull, "mixer-tela-cheia-3840x2160"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFullSolo, "mixer-tela-cheia-solo"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFullGroup, "mixer-tela-cheia-grupo-aberto"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFullGroupShut, "mixer-tela-cheia-grupo-recolhido"});
    // Navegador de timbres (mockup Navegador, modo timbres) e diálogos (Salvar, Trocar, Apagar), 1920x1080 do design
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavegador, "timbre-navegador"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavBusca, "timbre-navegador-busca"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavFavoritos, "timbre-navegador-favoritos"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavNada, "timbre-navegador-nada"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavVazio, "timbre-navegador-vazio"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavAusente, "timbre-navegador-ausente"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreMenu, "timbre-menu"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreRenomeia, "timbre-renomeia"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreFaixa, "timbre-faixa"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreFaixaAlterada, "timbre-faixa-alterada"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreFaixaAusente, "timbre-faixa-ausente"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreFaixaMenu, "timbre-faixa-menu"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreNavegador, "timbre-navegador-estreito", -1, 0, 240});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreArrasta, "timbre-arrasta"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSoltaMixer, "timbre-solta-mixer"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSoltaCheio, "timbre-solta-cheio"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSoltaSession, "timbre-solta-session"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSoltaNao, "timbre-solta-nao"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreMixer, "timbre-mixer"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreAplicado, "timbre-aplicado"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreTiraMenu, "timbre-tira-menu"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreTema, "timbre-espaco"});
    shots.push_back({"marinho", 1920, 1080, Preview::timbreTema, "timbre-marinho"});
    shots.push_back({"realeza", 1920, 1080, Preview::timbreTema, "timbre-realeza"});
    shots.push_back({"royal", 1920, 1080, Preview::timbreTema, "timbre-royal"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreAlturas, "timbre-alturas"});
    shots.push_back({"espaco", 1024, 600, Preview::timbreMinima, "timbre-minima", -1, 0, 0, 250});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSalva, "timbre-salva"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreSalvaIgual, "timbre-salva-igual"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreTroca, "timbre-troca"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreTrocaAusente, "timbre-troca-ausente"});
    shots.push_back({"espaco", 1920, 1080, Preview::timbreApaga, "timbre-apaga"});
    shots.push_back({"espaco", 1024, 600, Preview::timbreMinimaSalva, "timbre-minima-salva", 0, 0, 0, 250});
    shots.push_back({"espaco", 1024, 600, Preview::timbreMinimaTroca, "timbre-minima-troca", 0, 0, 0, 250});
    // Navegador (mockups Navegador e Nav*), no quadro 1920x1032 do design
    const std::vector<std::pair<Preview, juce::String>> navigatorShots{{Preview::navSamples, "samples"},
        {Preview::navTodos, "todos"}, {Preview::navPlugins, "plugins"}, {Preview::navInstrumentos, "instrumentos"},
        {Preview::navEfeitos, "efeitos"}, {Preview::navClipes, "clipes"}, {Preview::navProjetos, "projetos"},
        {Preview::navLugar, "lugar"}, {Preview::navSemResultado, "sem-resultado"}, {Preview::navVazio, "vazio"},
        {Preview::navMenu, "menu"}};
    for (const auto& [preview, name] : navigatorShots) {
        shots.push_back({"espaco", 1920, 1032, preview, "nav-" + name, 1, 0, 320});
    }
    shots.push_back({"espaco", 1920, 1032, Preview::navLargura, "nav-largura", 1, 0, 460});
    shots.push_back({"espaco", 1920, 1032, Preview::navEstreito, "nav-estreito", 1, 0, 240});
    shots.push_back({"espaco", 1920, 1032, Preview::none, "nav-recolhido", 0});
    shots.push_back({"espaco", 1920, 1032, Preview::timbreNavegador, "nav-timbres", 1, 0, 320});
    for (const auto& theme : {juce::String{"realeza"}, juce::String{"marinho"}, juce::String{"royal"}}) {
        shots.push_back({theme, 1920, 1032, Preview::navSamples, "nav-tema-" + theme, 1, 0, 320});
    }
    // Resoluções e escalas do Windows (tamanhos lógicos: 1920x1080 a 125/150/200% = 1536x864, 1280x720, 960x540).
    const std::vector<std::pair<int, int>> screens{{960, 540}, {1024, 600}, {1280, 720}, {1366, 768}, {1536, 864},
        {1600, 900}, {1920, 1080}, {2560, 1440}, {2560, 1080}, {3840, 2160}};
    for (const auto& [width, height] : screens) {
        const auto size = juce::String{width} + "x" + juce::String{height};
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-aberto", 1});
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-recolhido", 0});
        shots.push_back({"espaco", width, height, Preview::none, "tela-" + size + "-padrao"});
    }
    // Janela Opções: cada seção, os estados dos mockups Op*, os temas e a tela mínima.
    const auto optionsShot = [&shots](const juce::String& theme, int width, int height, const std::string& section,
                                      const std::string& state, const juce::String& name) {
        Shot shot{theme, width, height, Preview::none, name};
        shot.options = section;
        shot.state = state;
        shots.push_back(shot);
    };
    for (const auto& section : options::sections) {
        optionsShot("mercurio", 1920, 1080, section.id, "", juce::String{"opcoes-"} + section.id);
        optionsShot("mercurio", 1024, 600, section.id, "", juce::String{"opcoes-minima-"} + section.id);
    }
    const std::pair<const char*, const char*> states[]{
        {"audio", "gravando"}, {"audio", "desligado"}, {"audio", "lista"},  {"gravacao", "gravando"},
        {"plugins", "escaneando"}, {"sobre", "nova"},  {"sobre", "baixando"}, {"sobre", "pronta"}, {"sobre", "erro"}};
    for (const auto& [section, state] : states) {
        optionsShot("mercurio", 1920, 1080, section, state, juce::String{"opcoes-"} + section + "-" + state);
    }
    for (const auto& theme : themes) {
        optionsShot(theme, 1280, 720, "aparencia", "", "opcoes-tema-" + theme);
    }
    // Janela de atualização: os estados dos mockups At*, os temas e a tela mínima.
    const auto updateShot = [&shots](const juce::String& theme, int width, int height, const std::string& state,
                                     const juce::String& name) {
        Shot shot{theme, width, height, Preview::none, name};
        shot.update = state;
        shots.push_back(shot);
    };
    for (const auto* state : {"disponivel", "muitas", "baixando", "conferindo", "pronta", "gravando", "tocando",
                              "naosalvo", "internet", "interrompido", "assinatura", "emdia", "procurando"}) {
        updateShot("mercurio", 1920, 1080, state, juce::String{"atualizacao-"} + state);
    }
    updateShot("mercurio", 1024, 600, "disponivel", "atualizacao-minima");
    updateShot("mercurio", 1024, 600, "gravando", "atualizacao-minima-gravando");
    for (const auto& theme : themes) {
        updateShot(theme, 1280, 720, "disponivel", "atualizacao-tema-" + theme);
    }
    // Session: estados da grade nos 4 temas (1920x1080 e 1280x720), menus de slot, navegador recolhido e tamanhos extremos
    for (const auto& theme : themes) {
        for (const auto& [width, height] : sizes) {
            shots.push_back({theme, width, height, Preview::session, "session-" + theme + "-" + juce::String{width} + "x" + juce::String{height}});
        }
    }
    shots.push_back({"espaco", 1920, 1080, Preview::sessionMidi, "session-clipe-midi"});
    shots.push_back({"espaco", 1920, 1080, Preview::sessionMenu, "session-menu-clipe"});
    shots.push_back({"espaco", 1920, 1080, Preview::sessionColour, "session-cor-clipe"});
    shots.push_back({"espaco", 1920, 1080, Preview::session, "session-navegador-recolhido", 0});
    shots.push_back({"espaco", 1024, 600, Preview::session, "session-1024x600"});
    shots.push_back({"espaco", 3840, 2160, Preview::session, "session-3840x2160"});
    // 20 faixas: rola para o lado (tira as faixas extras depois, nos vazios)
    shots.push_back({"espaco", 1920, 1080, Preview::sessionMany, "session-muitas"});
    shots.push_back({"espaco", 1920, 1080, Preview::timelineEmpty, "vazio"});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFullEmpty, "mixer-tela-cheia-vazio"});
    // canais com efeitos: painel, lista aberta e tela cheia
    shots.push_back({"espaco", 1920, 1080, Preview::effectList, "mixer-efeitos-lista", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1024, 600, Preview::effectList, "mixer-efeitos-lista-1024x600", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFullEffects, "mixer-tela-cheia-efeitos", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1024, 600, Preview::mixerFullEffects, "mixer-tela-cheia-efeitos-1024x600", -1, 0, 0, 0, true});
    shots.push_back({"espaco", 1920, 1080, Preview::sessionEmpty, "session-vazia"});
    // Larguras do navegador (240 e 460) e do cabeçalho da timeline (310 e 480); 1024x600 mostra o limite da janela
    for (const int width : {240, 460}) {
        shots.push_back({"espaco", 1920, 1080, Preview::none, juce::String{"larg-nav-"} + juce::String{width}, -1, 0, width, 0, true});
    }
    shots.push_back({"espaco", 1024, 600, Preview::none, "larg-nav-460-1024x600", -1, 0, 460, 0, true});
    for (const int width : {310, 480}) {
        shots.push_back({"espaco", 1920, 1080, Preview::none, juce::String{"larg-cab-"} + juce::String{width}, -1, 0, 0, width, true});
    }
    shots.push_back({"espaco", 1024, 600, Preview::none, "larg-cab-480-1024x600", -1, 0, 0, 480, true});
    shots.push_back({"espaco", 1024, 600, Preview::none, "larg-cab-310-1024x600", -1, 0, 0, 310, true});
    // efeitos: peça na cadeia e janela de cada um que tem tela (nomes fx-<tipo>-...)
    for (int i = 0; i < static_cast<int>(fx::fxSpecs().size()); ++i) {
        const auto kind = effectKindName(fx::fxSpecs()[static_cast<std::size_t>(i)].kind);
        const auto name = juce::String{"fx-"} + juce::String{kind};
        shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + "-cadeia", -1, 0, 0, 0, false, i});
        shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + "-janela", -1, 0, 0, 0, false, i});
        shots.push_back({"espaco", 1280, 720, Preview::fxWindow, name + "-janela-1280x720", -1, 0, 0, 0, false, i});
        shots.push_back({"royal", 1920, 1080, Preview::fxWindow, name + "-janela-royal", -1, 0, 0, 0, false, i});
        shots.push_back({"espaco", 1024, 600, Preview::fxChain, name + "-cadeia-1024x600", -1, 0, 0, 0, false, i});
        shots.push_back({"espaco", 1024, 600, Preview::fxWindow, name + "-janela-1024x600", -1, 0, 0, 0, false, i});
        const auto automatable = fx::fxSpecs()[static_cast<std::size_t>(i)].kind;
        if (automatable == EffectKind::amp) {
            shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + "-carregando-janela", -1, 0, 0, 0, false, i, 0, false, 0, false, true});
            shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + "-carregando-cadeia", -1, 0, 0, 0, false, i, 0, false, 0, false, true});
        }
        if (automatable == EffectKind::gate || automatable == EffectKind::amp) {
            shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + "-sinal-janela", -1, 0, 0, 0, false, i, 0, false, 0, true});
            shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + "-sinal-cadeia", -1, 0, 0, 0, false, i, 0, false, 0, true});
        }
        if (automatable == EffectKind::reverb || automatable == EffectKind::delay || automatable == EffectKind::eq8) {
            shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + "-automacao-janela", -1, 0, 0, 0, false, i, 0, true});
            shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + "-automacao-cadeia", -1, 0, 0, 0, false, i, 0, true});
        }
        const auto graph = fx::fxSpecs()[static_cast<std::size_t>(i)].graph;
        if (graph == fx::Graph::file || graph == fx::Graph::amp) {
            const char* const states[] = {"-ok", "-ausente", "-invalido"};
            // no amp o carregado é o próprio -cadeia/-janela (DAW_SNAPSHOT_NAM)
            for (int state = graph == fx::Graph::amp ? 2 : 1; state <= 3; ++state) {
                const juce::String suffix{states[state - 1]};
                shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + suffix + "-cadeia", -1, 0, 0, 0, false, i, state});
                shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + suffix + "-janela", -1, 0, 0, 0, false, i, state});
            }
        }
    }
    // Drum rack e Sampler SFZ: peça e janela em cada estado (ver setInstrument)
    const char* const instruments[] = {"drum", "drum-vazio", "drum-ausente", "sfz", "sfz-vazio", "sfz-ausente", "sfz-invalido", "sfz-faltam"};
    for (int state = 1; state <= 8; ++state) {
        const juce::String name{instruments[state - 1]};
        shots.push_back({"espaco", 1920, 1080, Preview::fxChain, name + "-cadeia", -1, 0, 0, 0, false, -1, 0, false, state});
        shots.push_back({"espaco", 1920, 1080, Preview::fxWindow, name + "-janela", -1, 0, 0, 0, false, -1, 0, false, state});
    }
    shots.push_back({"espaco", 1920, 1080, Preview::instrumentMenu, "instrumento-menu", -1, 0, 0, 0, false, -1, 0, false, 9});
    shots.push_back({"espaco", 1024, 600, Preview::fxChain, "drum-cadeia-1024x600", -1, 0, 0, 0, false, -1, 0, false, 1});
    shots.push_back({"royal", 1920, 1080, Preview::fxWindow, "sfz-janela-royal", -1, 0, 0, 0, false, -1, 0, false, 4});
    // escolha de instrumento (mockups Ins*, MenuInstrumento) e carga de VST (Car*)
    struct Scene {
        Preview preview;
        const char* name;
        int inst;
    };
    const Scene scenes[] = {{Preview::fxChain, "ins-sem-instrumento", 10},
                            {Preview::fxChain, "ins-vst", 11},
                            {Preview::instrumentPick, "ins-menu", 4},
                            {Preview::instrumentPick, "ins-menu-sem", 10},
                            {Preview::instrumentPick, "ins-menu-vst", 11},
                            {Preview::instrumentSearch, "ins-busca", 4},
                            {Preview::instrumentNotFound, "ins-nada", 4},
                            {Preview::instrumentLoading, "car-trocando", 4},
                            {Preview::instrumentLoading, "car-primeiro", 10},
                            {Preview::instrumentSlow, "car-demora", 4},
                            {Preview::instrumentFailed, "car-falha", 10},
                            {Preview::instrumentList, "ins-lista", 4},
                            {Preview::instrumentDrag, "ins-arrasta", 4},
                            {Preview::instrumentDragNew, "ins-arrasta-nova", 4},
                            {Preview::instrumentMixerLoading, "car-mixer", 4},
                            {Preview::instrumentMixerFailed, "car-mixer-falha", 10},
                            {Preview::noticePlaced, "ins-trocado", 4},
                            {Preview::noticeRemoved, "ins-tirado", 10},
                            {Preview::noticeFailed, "car-falhou", 4},
                            {Preview::noticeAudio, "ins-faixa-audio", 4}};
    for (const auto& scene : scenes) {
        shots.push_back({"espaco", 1920, 1080, scene.preview, scene.name, -1, 0, 0, 0, false, -1, 0, false, scene.inst});
    }
    for (const auto* theme : {"realeza", "marinho", "royal"}) {
        shots.push_back({theme, 1920, 1080, Preview::instrumentPick, juce::String{"ins-menu-"} + theme, -1, 0, 0, 0, false, -1,
                         0, false, 4});
    }
    shots.push_back({"espaco", 1024, 600, Preview::fxChain, "ins-sem-1024x600", -1, 0, 0, 0, false, -1, 0, false, 10});
    shots.push_back({"espaco", 1024, 600, Preview::instrumentPick, "ins-menu-1024x600", -1, 0, 0, 0, false, -1, 0, false, 4});
    shots.push_back({"espaco", 1024, 600, Preview::instrumentLoading, "car-1024x600", -1, 0, 0, 0, false, -1, 0, false, 4});
    shots.push_back({"espaco", 1920, 1080, Preview::mixerFull, "ins-mixer", -1, 0, 0, 0, false, -1, 0, false, 4});
    shots.push_back({"espaco", 1920, 1080, Preview::trackMenu, "ins-faixa-menu", -1, 0, 0, 0, false, -1, 0, false, 4});
    // Faixas: 1, 7 e 20, em 1024x600, 1920x1080 e 3840x2160 (no fim: o exemplo volta depois de cada cena)
    const std::vector<std::pair<int, int>> trackSizes{{1024, 600}, {1920, 1080}, {3840, 2160}};
    for (const int count : {1, 7, 20}) {
        for (const auto& [width, height] : trackSizes) {
            const auto prefix = juce::String{count} + "faixas-";
            const auto size = juce::String{width} + "x" + juce::String{height};
            shots.push_back({"espaco", width, height, Preview::none, prefix + "timeline-" + size, -1, count});
            shots.push_back({"espaco", width, height, Preview::mixerFull, prefix + "mixer-tela-" + size, -1, count});
            shots.push_back({"espaco", width, height, Preview::session, prefix + "session-" + size, -1, count});
        }
    }
    // zoom out no limite: projeto do exemplo (40 compassos) e um clipe no compasso 600 (rótulos dobram). Por último: move um clipe.
    for (const auto preview : {Preview::zoomOut, Preview::zoomOutLong}) {
        for (const auto& [width, height] : std::vector<std::pair<int, int>>{{1024, 600}, {1920, 1080}}) {
            const juce::String name = preview == Preview::zoomOut ? "zoom-max-" : "zoom-max-longo-";
            shots.push_back({"espaco", width, height, preview, name + juce::String{width} + "x" + juce::String{height}, -1, 0, 0, 0, preview == Preview::zoomOut});
        }
    }
    return shots;
}

// Escreve um WAV mudo: o clipe importado tem a duração do compasso (96 BPM, 4/4), e a forma de onda é a do design.
bool writeSilence(const juce::File& file, double seconds, bool impulse = false)
{
    constexpr double kRate = 8000.0;
    const int samples = static_cast<int>(std::lround(seconds * kRate));
    auto* stream = new juce::FileOutputStream(file);
    if (!stream->openedOk()) {
        delete stream;
        return false;
    }
    stream->setPosition(0);
    stream->truncate();
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer{format.createWriterFor(stream, kRate, 1, 16, {}, 0)};
    if (writer == nullptr) {
        return false;
    }
    juce::AudioBuffer<float> silence{1, samples};
    silence.clear();
    if (impulse) {
        silence.setSample(0, 0, 1.0f);  // IR de um impulso: o gabinete aceita o arquivo
    }
    return writer->writeFromAudioSampleBuffer(silence, 0, samples);
}

// Arquivo do mudo: a duração entra no nome, para dois clipes com o mesmo nome nunca dividirem um WAV de outro tamanho.
juce::File silenceFile(const juce::File& media, const char* name, double seconds)
{
    // a duração vai na pasta: o nome do clipe na tela é o do arquivo
    const auto folder = media.getChildFile(juce::String(seconds, 1) + "s");
    folder.createDirectory();
    return folder.getChildFile(juce::String::fromUTF8(name) + ".wav");
}

// Mudo do clipe: se o arquivo já existe (o exemplo voltando), não reescreve: o motor pode tê-lo aberto.
bool ensureSilence(const juce::File& file, double seconds)
{
    return file.existsAsFile() || writeSilence(file, seconds);
}

// Biblioteca de timbres do snapshot: fica na pasta de saída se DAW_TIMBRES_DIR não veio do ambiente (nunca em Documentos).
void ensureTimbreLibrary(const juce::File& outputDir)
{
    if (juce::SystemStats::getEnvironmentVariable("DAW_TIMBRES_DIR", {}).isNotEmpty()) {
        return;
    }
    const auto folder = outputDir.getChildFile(juce::String::fromUTF8("timbres-lib"));
    folder.createDirectory();
#if JUCE_WINDOWS
    _putenv_s("DAW_TIMBRES_DIR", folder.getFullPathName().toRawUTF8());
#else
    setenv("DAW_TIMBRES_DIR", folder.getFullPathName().toRawUTF8(), 1);
#endif
}

void setEnvironment(const char* name, const juce::File& value)
{
#if JUCE_WINDOWS
    _putenv_s(name, value.getFullPathName().toRawUTF8());
#else
    setenv(name, value.getFullPathName().toRawUTF8(), 1);
#endif
}

void clearTimbres(Backend& backend)
{
    for (const auto& timbre : backend.timbres().list()) {
        backend.timbres().remove(timbre.id);
    }
}

// Os 15 timbres do design (mockup Navegador). Cada um é montado numa faixa temporária, salvo e a faixa sai.
// Surf de mola aponta o gabinete para um arquivo que some depois de salvo: fica ausente, como no design.
void seedTimbres(Backend& backend, const juce::File& outputDir)
{
    struct Seed {
        const char* name;
        const char* group;
        bool favorite;
        bool instrument;  // sampler: faixa MIDI
        std::vector<EffectKind> chain;
        bool missingIr;
    };
    using K = EffectKind;
    const std::vector<Seed> seeds{
        {"Violão de praia", "Violão", true, false, {K::eq3, K::reverb}, false},
        {"Dedilhado seco", "Violão", false, false, {K::compressor, K::eq3}, false},
        {"Quarto à tarde", "Violão", false, false, {K::reverb, K::delay}, false},
        {"Base de estrada", "Guitarra", true, false, {K::drive, K::amp, K::cabinet, K::geq10, K::compressor}, false},
        {"Limpo com eco", "Guitarra", false, false, {K::amp, K::delay}, false},
        {"Solo sujo", "Guitarra", false, false, {K::drive, K::amp, K::cabinet, K::delay, K::reverb}, false},
        {"Surf de mola", "Guitarra", false, false, {K::amp, K::cabinet, K::reverb}, true},
        {"Rig de palco", "Guitarra", false, false, {K::drive, K::cabinet, K::compressor}, false},
        {"Piano de palco", "Piano", false, true, {K::compressor, K::reverb}, false},
        {"Piano de igreja", "Piano", true, true, {K::reverb}, false},
        {"Piano de sala", "Piano", false, true, {K::eq3}, false},
        {"Baixo redondo", "Outros", false, false, {K::eq5, K::compressor}, false},
        {"Voz de frente", "Outros", true, false, {K::eq3, K::compressor, K::reverb}, false},
        {"Bateria de sala", "Outros", false, false, {K::compressor, K::eq5}, false},
        {"Kit de ensaio", "Outros", false, false, {K::compressor}, false},
    };
    clearTimbres(backend);
    const auto ir = outputDir.getChildFile(juce::String::fromUTF8("ir-sumido.wav"));
    for (const auto& seed : seeds) {
        const auto added = backend.tracks().add(seed.instrument ? TrackKind::midi : TrackKind::audio, "Semente");
        if (!added.ok()) {
            std::cerr << "snapshot: semente " << seed.name << ": " << added.error().message << std::endl;
            continue;
        }
        const auto track = added.value();
        if (seed.instrument) {
            backend.samplers().add(track);
        }
        for (const auto kind : seed.chain) {
            const auto effect = backend.effects().add(track, kind);
            if (!effect.ok()) {
                std::cerr << "snapshot: semente " << seed.name << ": efeito " << effectKindName(kind) << " não adicionado" << std::endl;
                continue;
            }
            if (seed.missingIr && kind == K::cabinet) {
                writeSilence(ir, 0.1, true);
                backend.effects().setIr(effect.value(), toPath(ir).string());
            }
        }
        const auto saved = backend.timbres().save(track, seed.name, seed.group, seed.favorite, false);
        if (!saved.ok()) {
            std::cerr << "snapshot: timbre " << seed.name << ": " << saved.error().message << std::endl;
        }
        backend.tracks().remove(track);
    }
    ir.deleteFile();
}

Id trackNamed(Backend& backend, const char* name, bool& found)
{
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            if (track.name == name) {
                found = true;
                return track.id;
            }
        }
    }
    found = false;
    return Id{};
}

std::string timbreIdNamed(Backend& backend, const char* name)
{
    for (const auto& timbre : backend.timbres().list()) {
        if (timbre.name == name) {
            return timbre.id;
        }
    }
    return {};
}

// Cadeia da faixa Guitarra nas cenas de diálogo: Salvar (Amplificador), Salvar igual (Base de estrada),
// Trocar (Base de estrada alterada) e Trocar ausente (Amplificador, sem timbre). Nas outras cenas, a faixa fica sem plugins.
void prepareTimbreScene(Backend& backend, Preview preview)
{
    bool found = false;
    const auto guitarra = trackNamed(backend, "Guitarra", found);
    if (!found) {
        return;
    }
    if (const auto effects = backend.effects().list(guitarra); effects.ok()) {
        for (const auto& effect : effects.value()) {
            backend.effects().remove(effect.id);
        }
    }
    const auto addAmp = [&] { backend.effects().add(guitarra, EffectKind::amp); };
    switch (preview) {
        case Preview::timbreSalva:
        case Preview::timbreTrocaAusente: addAmp(); break;
        case Preview::timbreSalvaIgual:
        case Preview::timbreMinimaSalva:
        case Preview::timbreFaixa: backend.timbres().apply(timbreIdNamed(backend, "Base de estrada"), guitarra); break;
        case Preview::timbreFaixaAusente: backend.timbres().apply(timbreIdNamed(backend, "Surf de mola"), guitarra); break;
        case Preview::timbreArrasta:
        case Preview::timbreSoltaMixer:
        case Preview::timbreSoltaCheio:
        case Preview::timbreSoltaSession:
        case Preview::timbreSoltaNao: addAmp(); break;
        case Preview::timbreAplicado:
        case Preview::timbreTiraMenu: backend.timbres().apply(timbreIdNamed(backend, "Base de estrada"), guitarra); break;
        case Preview::timbreMixer: backend.timbres().apply(timbreIdNamed(backend, "Surf de mola"), guitarra); break;
        case Preview::timbreAlturas: {
            const std::pair<const char*, const char*> on[] = {
                {"Bateria", "Bateria de sala"}, {"Baixo", "Baixo redondo"}, {"Teclado", "Voz de frente"}, {"Guitarra", "Base de estrada"}};
            for (const auto& [track, timbre] : on) {
                bool present = false;
                const auto id = trackNamed(backend, track, present);
                if (present) {
                    backend.timbres().apply(timbreIdNamed(backend, timbre), id);
                }
            }
            break;
        }
        case Preview::timbreTema:
        case Preview::timbreMinima:
        case Preview::timbreTroca:
        case Preview::timbreFaixaAlterada:
        case Preview::timbreFaixaMenu:
        case Preview::timbreMinimaTroca: {
            backend.timbres().apply(timbreIdNamed(backend, "Base de estrada"), guitarra);
            // alteração na cadeia: o drive sobe 3 dB, então o timbre fica "alterado"
            if (const auto effects = backend.effects().list(guitarra); effects.ok() && !effects.value().empty()) {
                if (const auto* spec = fx::specOf(EffectKind::drive)) {
                    const auto& control = spec->controls.front();
                    backend.effects().setParam(effects.value().front().id, control.key, fx::toEngine(control.map, control.def + 3.0));
                }
            }
            break;
        }
        default: backend.timbres().detach(guitarra); break;  // as outras cenas não mostram timbre na faixa
    }
}

// Cenas da Session (mockup Grade): clipes de áudio (WAV mudo) e MIDI nas faixas do exemplo.
void populateSessionSlots(Backend& backend, const juce::File& media)
{
    struct SlotSpec {
        const char* track;
        int scene;
        const char* clip;  // vazio = clipe MIDI
    };
    const std::vector<SlotSpec> slots{
        {"Bateria", 0, "bateria_intro"}, {"Bateria", 1, "bateria_verso"}, {"Bateria", 2, "bateria_refrão"},
        {"Bateria", 3, "bateria_ponte"}, {"Bateria", 4, "bateria_verso2"}, {"Bateria", 5, "bateria_refrão"},
        {"Bateria", 6, "bateria_fim"},   {"Baixo", 1, ""},  {"Baixo", 2, ""},  {"Baixo", 3, ""},
        {"Baixo", 4, ""},                {"Baixo", 5, ""},  {"Teclado", 0, ""}, {"Teclado", 1, ""},
        {"Teclado", 2, ""},              {"Teclado", 4, ""}, {"Teclado", 5, ""}, {"Teclado", 6, ""},
        {"Guitarra", 1, "guitarra_take2"}, {"Guitarra", 2, "guitarra_refrão"}, {"Guitarra", 5, "guitarra_refrão"},
    };
    if (const auto scenes = backend.session().ensureScenes(12); !scenes.ok()) {
        std::cerr << "snapshot: cenas: " << scenes.error().message << std::endl;
        return;
    }
    const auto trackId = [&backend](const char* name) -> std::optional<Id> {
        if (const auto tracks = backend.tracks().list(); tracks.ok()) {
            for (const auto& track : tracks.value()) {
                if (track.name == name) {
                    return track.id;
                }
            }
        }
        return std::nullopt;
    };
    for (const auto& slot : slots) {
        const auto id = trackId(slot.track);
        if (!id) {
            continue;
        }
        if (slot.clip[0] == '\0') {
            backend.session().addMidiClip(*id, slot.scene, daw::Beats{8.0});
            continue;
        }
        const auto file = silenceFile(media, slot.clip, 2.5);
        if (!ensureSilence(file, 2.5) || !backend.session().importAudio(*id, slot.scene, toPath(file)).ok()) {
            std::cerr << "snapshot: slot " << slot.clip << " não importado" << std::endl;
        }
    }
}

// Faixa com um clipe que tem sinal (os do exemplo são mudos): é o que o editor de áudio abre.
void addSignalClip(Backend& backend, const juce::File& outputDir)
{
    bool found = false;
    trackNamed(backend, "Voz take", found);
    if (found) {
        return;
    }
    const auto file = outputDir.getChildFile("voz_take.wav");
    constexpr double kRate = 8000.0;
    juce::AudioBuffer<float> buffer{1, static_cast<int>(kRate * 10.0)};
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const double t = i / kRate;
        const double burst = std::exp(-std::fmod(t, 0.625) * 5.0);
        buffer.setSample(0, i, static_cast<float>(std::sin(juce::MathConstants<double>::twoPi * 180.0 * t) * 0.8 * burst));
    }
    auto stream = std::make_unique<juce::FileOutputStream>(file);
    juce::WavAudioFormat format;
    std::unique_ptr<juce::AudioFormatWriter> writer{format.createWriterFor(stream.get(), kRate, 1, 16, {}, 0)};
    if (writer == nullptr) {
        return;
    }
    stream.release();
    writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    writer.reset();
    if (const auto track = backend.tracks().add(daw::TrackKind::audio, "Voz take"); track.ok()) {
        backend.clips().importAudio(track.value(), toPath(file), daw::Beats{0.0});
    }
}

bool isSessionPreview(Preview preview)
{
    return preview == Preview::session || preview == Preview::sessionMidi || preview == Preview::sessionMenu ||
           preview == Preview::sessionColour || preview == Preview::sessionMany;
}

// As faixas que só o mockup Grade tem (Pad, Voz armada, Coro muda) e os clipes delas.
void addSessionTracks(Backend& backend, const juce::File& media)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok() || std::any_of(tracks.value().begin(), tracks.value().end(), [](const auto& t) { return t.name == "Coro"; })) {
        return;
    }
    const auto pad = backend.tracks().add(daw::TrackKind::midi, "Pad");
    const auto voice = backend.tracks().add(daw::TrackKind::audio, "Voz");
    const auto choir = backend.tracks().add(daw::TrackKind::audio, "Coro");
    if (!pad.ok() || !voice.ok() || !choir.ok()) {
        return;
    }
    for (const int scene : {0, 1, 2, 3, 5, 6}) {
        backend.session().addMidiClip(pad.value(), scene, daw::Beats{8.0});
    }
    const auto file = silenceFile(media, "coro_refr\xc3\xa3o", 2.5);
    if (ensureSilence(file, 2.5)) {
        for (const int scene : {2, 5}) {
            backend.session().importAudio(choir.value(), scene, toPath(file));
        }
    }
    backend.tracks().arm(voice.value(), true);
    backend.mixer().setMute(choir.value(), true);
}

// Nomes dos clipes MIDI (não há porta de renomear) e os estados que pedem o transporte rodando.
void demoSession(session::SessionModel& model)
{
    const std::map<juce::String, std::vector<const char*>> names{
        {"Baixo", {"", "Baixo verso", "Baixo refr\xc3\xa3o", "Baixo ponte", "Baixo verso", "Baixo refr\xc3\xa3o"}},
        {"Teclado", {"Teclado A", "Teclado A", "Teclado B", "", "Teclado A", "Teclado B", "Teclado fim"}},
        {"Pad", {"Pad", "Pad", "Pad", "Pad", "", "Pad", "Pad fim"}}};
    for (const auto& track : model.tracks) {
        const auto found = names.find(track.name);
        for (int scene = 0; found != names.end() && scene < static_cast<int>(found->second.size()); ++scene) {
            const auto clip = model.clips.find({track.id, scene});
            if (clip != model.clips.end()) {
                clip->second.name = juce::String::fromUTF8(found->second[static_cast<std::size_t>(scene)]);
            }
        }
        const auto launch = [&model, &track](int scene, LaunchState state) {
            if (model.clipAt(track.id, scene) != nullptr) {
                model.launches[{track.id, scene}] = state;
                model.inSession.insert(track.id);
            }
        };
        if (track.name == "Bateria" || track.name == "Teclado") {
            launch(1, LaunchState::playing);
        } else if (track.name == "Baixo") {
            launch(1, LaunchState::stopping);
            launch(2, LaunchState::queued);
        } else if (track.name == "Pad") {
            launch(1, LaunchState::stopping);
        } else if (track.name == "Coro") {
            model.inSession.insert(track.id);
        }
    }
}

// Níveis e picos de exemplo (sem dispositivo de áudio os medidores ficam vazios).
void demoMixer(MixerModel& model)
{
    double level = -4.0;
    for (auto& channel : model.channels) {
        channel.levelDb = level;
        channel.peakDb = level + 3.0;
        level = level <= -14.0 ? -4.0 : level - 2.5;
    }
    model.master.levelDb = -2.0;
    model.master.peakDb = -0.2;
}

// Deixa exatamente N faixas: tira as que passam e acrescenta "Faixa k" (MIDI a cada três).
void setTrackCount(Backend& backend, int count)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok()) {
        return;
    }
    const auto& list = tracks.value();
    for (auto i = static_cast<std::size_t>(count); i < list.size(); ++i) {
        backend.tracks().remove(list[i].id);
    }
    for (auto i = list.size(); i < static_cast<std::size_t>(count); ++i) {
        backend.tracks().add(i % 3 == 0 ? daw::TrackKind::midi : daw::TrackKind::audio, "Faixa " + std::to_string(i + 1));
    }
}

// Projeto de exemplo das telas (o mesmo do mockup Main, com 4 faixas). Só roda em projeto novo.
void populateSampleProject(Backend& backend, const juce::File& media)
{
    struct ClipSpec {
        double bar;    // compasso inicial, a partir de 1
        double bars;   // duração em compassos
        const char* name;
    };
    struct TrackSpec {
        const char* name;
        bool midi;
        double db;
        double pan;
        std::vector<ClipSpec> clips;
    };
    // Projeto novo traz uma faixa padrão ("Track 1"): sai antes de montar o exemplo.
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            backend.tracks().remove(track.id);
        }
    }
    if (const auto tempo = daw::Bpm::from(96.0)) {
        backend.transport().setTempo(*tempo);
    }
    backend.transport().setLoop(daw::Beats{32.0}, daw::Beats{64.0});
    backend.transport().setLoopEnabled(true);
    media.createDirectory();
    const std::vector<TrackSpec> specs{
        {"Bateria", false, -3.0, 0.0, {{1, 4, "bateria_intro"}, {5, 8, "bateria_verso"}, {13, 8, "bateria_verso"}, {21, 8, "bateria_refrão"}}},
        {"Baixo", true, -5.5, 0.0, {{5, 8, ""}, {13, 8, ""}, {21, 8, ""}}},
        {"Teclado", true, -8.0, -0.2, {{1, 8, ""}, {9, 8, ""}, {21, 8, ""}}},
        {"Guitarra", false, -9.5, 0.35, {{5, 8, "guitarra_take2"}, {21, 10, "guitarra_refrão"}}},
    };
    for (const auto& spec : specs) {
        const auto added = backend.tracks().add(spec.midi ? daw::TrackKind::midi : daw::TrackKind::audio, spec.name);
        if (!added.ok()) {
            std::cerr << "snapshot: faixa " << spec.name << ": " << added.error().message << std::endl;
            continue;
        }
        const auto id = added.value();
        if (const auto gain = daw::GainDb::from(spec.db)) {
            backend.mixer().setGain(id, *gain);
        }
        if (const auto pan = daw::Pan::from(spec.pan)) {
            backend.mixer().setPan(id, *pan);
        }
        for (const auto& clip : spec.clips) {
            const daw::Beats at{(clip.bar - 1.0) * 4.0};
            const daw::Beats length{clip.bars * 4.0};
            if (spec.midi) {
                backend.clips().addMidi(id, at, length);
                continue;
            }
            const auto file = silenceFile(media, clip.name, clip.bars * 2.5);
            if (!ensureSilence(file, clip.bars * 2.5) || !backend.clips().importAudio(id, toPath(file), at).ok()) {
                std::cerr << "snapshot: clipe " << clip.name << " não importado" << std::endl;
            }
        }
    }
    populateSessionSlots(backend, media);
}

// O que falta do projeto do mockup Main para comparar lado a lado (cenas cmp-*): Pad, Voz, Coro,
// cadeias de efeito, ícones e a agulha em 13.3.1.
void populateDesignProject(Backend& backend, const juce::File& media)
{
    addSessionTracks(backend, media);
    bool found = false;
    const auto pad = trackNamed(backend, "Pad", found);
    if (found) {
        backend.clips().addMidi(pad, daw::Beats{0.0}, daw::Beats{48.0});
        backend.clips().addMidi(pad, daw::Beats{64.0}, daw::Beats{48.0});
        if (const auto gain = daw::GainDb::from(-14.0)) {
            backend.mixer().setGain(pad, *gain);
        }
    }
    const auto clipAt = [&](const char* track, const char* name, double bar, double bars, double db, double pan) {
        const auto id = trackNamed(backend, track, found);
        if (!found) {
            return;
        }
        const auto file = silenceFile(media, name, bars * 2.5);
        if (ensureSilence(file, bars * 2.5)) {
            backend.clips().importAudio(id, toPath(file), daw::Beats{(bar - 1.0) * 4.0});
        }
        if (const auto gain = daw::GainDb::from(db)) {
            backend.mixer().setGain(id, *gain);
        }
        if (const auto value = daw::Pan::from(pan)) {
            backend.mixer().setPan(id, *value);
        }
    };
    clipAt("Voz", "Gravando", 9, 4, -4.0, 0.0);
    clipAt("Coro", "coro_refr\xc3\xa3o", 21, 8, -12.0, -0.45);
    const auto chain = [&](const char* track, std::initializer_list<EffectKind> kinds) {
        const auto id = trackNamed(backend, track, found);
        if (found) {
            for (const auto kind : kinds) {
                addEffectWithDefaults(backend, id, kind);
            }
        }
    };
    using K = EffectKind;
    chain("Bateria", {K::compressor, K::eq3, K::drive, K::eq5});
    chain("Baixo", {K::drive});
    chain("Guitarra", {K::amp});
    chain("Voz", {K::geq10, K::compressor, K::delay});
    const std::pair<const char*, const char*> icons[] = {{"Bateria", "bateria"}, {"Baixo", "baixo"}, {"Teclado", "teclado"},
        {"Guitarra", "guitarra"}, {"Pad", "sintetizador"}, {"Voz", "microfone-de-estudio"}, {"Coro", "coro"}};
    for (const auto& [track, icon] : icons) {
        const auto id = trackNamed(backend, track, found);
        if (found) {
            backend.tracks().setIcon(id, std::string{icon});
        }
    }
    const std::pair<const char*, MonitorMode> monitors[] = {{"Teclado", MonitorMode::on}, {"Voz", MonitorMode::automatic}};
    for (const auto& [track, mode] : monitors) {
        const auto id = trackNamed(backend, track, found);
        if (found) {
            backend.tracks().setMonitor(id, mode);
        }
    }
    backend.transport().seek(daw::Seconds{31.25});
}

// Estado de exemplo dos quadros do mockup: placa, transporte, zoom, níveis e clipe selecionado.
void applyDesignDemo(Backend& backend, MainView& view, Preview preview)
{
    const bool empty = preview == Preview::timelineEmpty;
    view.setDemoTransport(
        [empty](TransportView& t) {
            t.sampleRate = 48000.0;
            t.hasInput = true;
            t.cpu = empty ? 0.04 : 0.12;
            if (!empty) {
                t.state = TransportState::recording;
                t.metronome = true;
            }
        },
        "Behringer UMC2");
    if (empty) {
        backend.transport().setLoopEnabled(false);
        backend.transport().seek(daw::Seconds{0.0});
        return;
    }
    if (preview == Preview::fxChain) {  // quadro EfCadeia: a cadeia da faixa Voz
        bool present = false;
        const auto voz = trackNamed(backend, "Voz", present);
        if (present) {
            view.timeline().selectRow(voz, juce::ModifierKeys{});
        }
    }
    view.timeline().setDemo(preview == Preview::none ? 20.0 : 32.0,
                            {{"Bateria", {-3.0, -0.7}}, {"Baixo", {-6.0, -3.8}}, {"Teclado", {-9.0, -6.4}},
                             {"Guitarra", {-10.0, -7.9}}, {"Pad", {-13.0, -10.8}}, {"Voz", {-4.0, -2.0}}, {"", {-3.0, -0.2}}});
    if (preview == Preview::fxChain) {
        return;
    }
    // o quadro principal mostra o segundo "Teclado A" (compasso 9) selecionado
    bool found = false;
    const auto teclado = trackNamed(backend, "Teclado", found);
    if (const auto clips = backend.clips().list(); found && clips.ok()) {
        for (const auto& clip : clips.value()) {
            if (clip.track == teclado && clip.start.value == 32.0) {
                view.timeline().selectClip(clip.id);
            }
        }
    }
}
}  // namespace

// Grupo "Harmonia" (Teclado e Guitarra) só nas cenas de grupo; vazio tira todas as faixas.
// A primeira faixa fica só com o efeito da cena, nos padrões do design.
// Pasta de modelos do desenho (AmpNam.dc.html), com cópias do mesmo .nam; a tela do amp passa a listar dela.
juce::File fillModelLibrary(const juce::File& model, const juce::File& media)
{
    const auto root = media.getChildFile("Modelos");
    for (const char* name : {"Alto ganho/peso_moderno", "Alto ganho/solo_saturado", "Baixo/baixo_valvula", "Baixo/captura_velha",
                             "Crunch/crunch_antigo", "Crunch/crunch_combo", "Limpo/limpo_cristal", "Limpo/limpo_quente"}) {
        const auto file = root.getChildFile(juce::String{name} + ".nam");
        file.getParentDirectory().createDirectory();
        model.copyFileTo(file);
    }
    FxView::libraryOverride = root;
    return root.getChildFile("Crunch/crunch_antigo.nam");
}

void setOnlyEffect(Backend& backend, const fx::Spec& spec, const juce::File& media)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok() || tracks.value().empty()) {
        return;
    }
    const auto first = tracks.value().front().id;
    if (const auto effects = backend.effects().list(first); effects.ok()) {
        for (const auto& effect : effects.value()) {
            backend.effects().remove(effect.id);
        }
    }
    if (const auto added = backend.effects().add(first, spec.kind); added.ok()) {
        for (const auto& control : spec.controls) {
            backend.effects().setParam(added.value(), control.key, fx::toEngine(control.map, control.def), true);
        }
        if (spec.bandButtons) {
            applyBandSettings(backend, added.value(), false, true);
        }
        // Só para conferir a tela do amp com modelo: caminho de um .nam na variável de ambiente.
        FxView::libraryOverride = media.getChildFile("Modelos");
        const auto model = juce::SystemStats::getEnvironmentVariable("DAW_SNAPSHOT_NAM", {});
        if (spec.kind == EffectKind::amp && model.isNotEmpty()) {
            backend.effects().setIr(added.value(), fillModelLibrary(juce::File{model}, media).getFullPathName().toStdString());
        }
    }
}

// Cena do mixer com efeitos: quatro na primeira faixa (um desligado) e um na segunda.
void addSampleEffects(Backend& backend)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok() || tracks.value().size() < 2) {
        return;
    }
    const auto first = tracks.value()[0].id;
    for (const auto kind : {EffectKind::compressor, EffectKind::eq3, EffectKind::delay, EffectKind::reverb}) {
        addEffectWithDefaults(backend, first, kind);
    }
    addEffectWithDefaults(backend, tracks.value()[1].id, EffectKind::drive);
    addEffectWithDefaults(backend, tracks.value()[1].id, EffectKind::amp);
    if (const auto effects = backend.effects().list(first); effects.ok() && effects.value().size() > 2) {
        backend.effects().setEnabled(effects.value()[2].id, false);
    }
}

// Curva de dois pontos (25% a 75% do intervalo) em parâmetros do efeito da primeira faixa.
void addSampleAutomation(Backend& backend)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok() || tracks.value().empty()) {
        return;
    }
    const auto track = tracks.value().front().id;
    const auto targets = backend.automation().targets(track);
    if (!targets.ok()) {
        return;
    }
    for (const auto& info : targets.value()) {
        const auto& param = info.target.param;
        if (info.target.kind == AutomationTarget::Kind::plugin &&
            (param == "room size" || param == "wet level" || param == "filter" || param == "b3-gain")) {
            backend.automation().add(track, info.target, AutomationPoint{Beats{0.0}, 0.25});
            backend.automation().add(track, info.target, AutomationPoint{Beats{8.0}, 0.75});
        }
    }
}

// Impulso sintético (43 ms, decaimento com um eco) só para o snapshot do gabinete.
void writeImpulse(const juce::File& file)
{
    juce::AudioBuffer<float> buffer{1, 2048};
    buffer.clear();
    juce::Random random{7};
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float decay = std::exp(-static_cast<float>(i) / 160.0f);
        buffer.setSample(0, i, i == 0 ? 0.8f : 0.25f * decay * (random.nextFloat() * 2.0f - 1.0f));
    }
    file.deleteFile();
    auto* stream = new juce::FileOutputStream(file);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer{stream->openedOk() ? wav.createWriterFor(stream, 48000.0, 1, 24, {}, 0)
                                                                       : nullptr};
    if (writer == nullptr) {
        delete stream;  // sem writer o stream continua nosso
        return;
    }
    writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
}

// Leva o gabinete ou o amp da primeira faixa ao estado pedido (no amp, só com a pasta de modelos preenchida). Os estados de erro saem de um desfazer: troca A por B,
// estraga A no disco e desfaz (o projeto volta a apontar para A).
void setIrState(Backend& backend, int state, const juce::File& media)
{
    const auto tracks = backend.tracks().list();
    if (!tracks.ok() || tracks.value().empty()) {
        return;
    }
    const auto effects = backend.effects().list(tracks.value().front().id);
    if (!effects.ok() || effects.value().empty()) {
        return;
    }
    const auto id = effects.value().front().id;
    const bool amp = effects.value().front().kind == EffectKind::amp;
    const auto a = media.getChildFile(amp ? "Modelos/Crunch/crunch_antigo.nam" : "gab_4x12_fechado.wav");
    const auto b = media.getChildFile(amp ? "Modelos/Crunch/crunch_combo.nam" : "gab_2x12_aberto.wav");
    if (!amp) {
        writeImpulse(a);
        writeImpulse(b);
    } else if (!a.existsAsFile() || !b.existsAsFile()) {
        return;  // sem DAW_SNAPSHOT_NAM não há modelo para estragar
    }
    backend.effects().setIr(id, a.getFullPathName().toStdString());
    if (state == 1) {
        return;
    }
    backend.effects().setIr(id, b.getFullPathName().toStdString());
    if (state == 2) {
        a.deleteFile();
    } else {
        a.replaceWithText("isto nao e um arquivo valido");
    }
    backend.history().undo();
}

void prepareScene(Backend& backend, Preview preview, const juce::File& media)
{
    if (isSessionPreview(preview)) {
        addSessionTracks(backend, media);
    }
    std::optional<Id> group;
    std::optional<Id> teclado;
    std::optional<Id> guitarra;
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            if (track.kind == TrackKind::group) {
                group = track.id;
            } else if (track.name == "Teclado") {
                teclado = track.id;
            } else if (track.name == "Guitarra") {
                guitarra = track.id;
            }
        }
    }
    if (preview == Preview::timelineEmpty || preview == Preview::mixerFullEmpty || preview == Preview::sessionEmpty) {
        if (const auto tracks = backend.tracks().list(); tracks.ok()) {
            for (const auto& track : tracks.value()) {
                backend.tracks().remove(track.id);
            }
        }
        return;
    }
    if (preview == Preview::zoomOutLong) {
        if (const auto clips = backend.clips().list(); clips.ok() && !clips.value().empty()) {
            const auto& first = clips.value().front();
            backend.clips().move(first.id, first.track, Beats{2400.0});
        }
    }
    // 20 faixas no total (mockup Session com muitas faixas): completa com faixas extras
    if (preview == Preview::sessionMany) {
        if (const auto tracks = backend.tracks().list(); tracks.ok()) {
            for (auto i = tracks.value().size(); i < 20; ++i) {
                backend.tracks().add(i % 3 == 0 ? daw::TrackKind::midi : daw::TrackKind::audio, "Faixa " + std::to_string(i + 1));
            }
        }
    }
    // solo só na cena do mixer (Teclado); nas outras, nenhuma faixa fica em solo
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            const bool solo = (preview == Preview::mixerSolo || preview == Preview::mixerFullSolo) && track.name == "Teclado";
            if (track.kind != TrackKind::group && track.solo != solo) {
                backend.mixer().setSolo(track.id, solo);
            }
        }
    }
    const bool needGroup = preview == Preview::groupOpen || preview == Preview::groupCollapsed || preview == Preview::groupMenu ||
                           preview == Preview::mixerFullGroup || preview == Preview::mixerFullGroupShut;
    if (needGroup && !group && teclado && guitarra) {
        backend.groups().add("Harmonia", {*teclado, *guitarra});
    } else if (!needGroup && group) {
        backend.groups().remove(*group);
    }

    // cores do design (CorFaixa, CorClipe): paleta do tema nas faixas; nas outras cenas, cor do tema
    const bool colours = preview == Preview::colourTrack || preview == Preview::colourClip;
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            if (track.kind == TrackKind::group) {
                continue;
            }
            std::optional<juce::String> name;
            if (track.name == "Bateria") {
                name = "paleta-10";
            } else if (track.name == "Baixo") {
                name = "paleta-19";
            } else if (track.name == "Teclado") {
                name = "paleta-12";
            }
            std::optional<Colour> value;
            if (colours && track.name == "Guitarra") {
                value = Colour::from("#00C2A8");
            } else if (colours && name) {
                value = Colour::from(std::string{"#"} + token(*name).toDisplayString(false).toStdString());
            }
            backend.tracks().setColour(track.id, value);
            // ícones: só nas cenas de ícone e na base (faixas com nome de instrumento do catálogo)
            std::optional<std::string> icon;
            if (preview == Preview::iconTrack || preview == Preview::none || preview == Preview::heights || preview >= Preview::navSamples) {
                if (track.name == "Bateria") {
                    icon = "bateria";
                } else if (track.name == "Baixo") {
                    icon = "baixo";
                } else if (track.name == "Guitarra") {
                    icon = "guitarra";
                } else if (track.name == "Teclado") {
                    icon = "teclado";
                }
            }
            backend.tracks().setIcon(track.id, icon);
            if ((preview == Preview::autoLane || preview == Preview::autoLaneTall) && track.name == "Baixo") {
                const AutomationTarget volume{AutomationTarget::Kind::volume};
                backend.automation().select(track.id, volume);
                const double beats[] = {0.0, 8.0, 16.0, 24.0, 40.0, 48.0, 64.0};
                const double levels[] = {0.5, 0.8, 0.35, 0.6, 0.9, 0.3, 0.55};
                for (std::size_t index = 0; index < 7; ++index) {
                    backend.automation().add(track.id, volume, AutomationPoint{Beats{beats[index]}, levels[index]});
                }
            }
        }
    }
}

// Som curto sintético (tom que cai + ruído) para os pads e o piano do snapshot.
void writeHit(const juce::File& file, double seconds, double hz, double decay, int seed)
{
    const int frames = static_cast<int>(seconds * 44100.0);
    juce::AudioBuffer<float> buffer{1, frames};
    juce::Random random{seed};
    for (int i = 0; i < frames; ++i) {
        const double t = i / 44100.0;
        const double tone = std::sin(juce::MathConstants<double>::twoPi * hz * t) * 0.6 + (random.nextDouble() - 0.5) * 0.8;
        buffer.setSample(0, i, static_cast<float>(tone * std::exp(-t * decay)));
    }
    file.deleteFile();
    auto stream = std::make_unique<juce::FileOutputStream>(file);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer{stream->openedOk() ? wav.createWriterFor(stream.get(), 44100.0, 1, 16, {}, 0)
                                                                       : nullptr};
    if (writer != nullptr) {
        stream.release();
        writer->writeFromAudioSampleBuffer(buffer, 0, frames);
    }
}

// Deixa uma só faixa MIDI com o instrumento no estado pedido: 1 drum rack cheio, 2 vazio, 3 sample ausente;
// 4 Sampler SFZ tocável, 5 sem arquivo, 6 ausente, 7 inválido, 8 faltam amostras.
void setInstrument(Backend& backend, int state, const juce::File& media)
{
    if (const auto tracks = backend.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            backend.tracks().remove(track.id);
        }
    }
    const bool drum = state <= 3;
    const auto track = backend.tracks().add(TrackKind::midi, drum ? "Bateria" : "Teclado");
    if (!track.ok()) {
        return;
    }
    if (state == 9) {  // faixa MIDI ainda sem instrumento
        return;
    }
    if (state == 10 || state == 11) {  // sem instrumento (10) ou com um VST (11), com um efeito
        addEffectWithDefaults(backend, track.value(), EffectKind::delay);
        for (const auto& plugin : backend.plugins().known()) {
            if (state == 11 && plugin.instrument) {
                backend.instruments().choose(track.value(), {InstrumentSource::vst, plugin.identifier, plugin.name});
                return;
            }
        }
        return;
    }
    const auto added = backend.instruments().add(track.value(), drum ? InstrumentKind::drumRack : InstrumentKind::sfz);
    if (!added.ok()) {
        std::cerr << "snapshot: instrumento: " << added.error().message << std::endl;
        return;
    }
    const auto id = added.value();
    media.createDirectory();
    if (drum && state != 2) {
        struct Pad {
            const char* name;
            double volume, pan, tune, hz, decay;
        };
        const Pad pads[kDrumPads] = {{"bumbo_seco", 0, 0, 0, 55, 12}, {"aro_seco", -6, 0, 0, 800, 40},
                                     {"caixa_madeira", -1.5, 0, 0, 180, 9}, {"palma_sala", -8, 12, 0, 900, 14},
                                     {"caixa_fita", -4, 0, -2, 160, 8}, {"tom_grave", -5, 25, 0, 90, 5},
                                     {"chimbal_fechado", -9, -18, 0, 6000, 45}, {"tom_medio", -5, 8, 0, 130, 6},
                                     {"chimbal_pedal", -12, -18, 0, 5000, 50}, {"tom_agudo", -5, -14, 0, 190, 7},
                                     {"chimbal_aberto", -10, -18, 0, 6500, 6}, {nullptr, 0, 0, 0, 0, 0},
                                     {"prato_ataque", -7, -30, 0, 4000, 2}, {nullptr, 0, 0, 0, 0, 0},
                                     {nullptr, 0, 0, 0, 0, 0}, {"prato_conducao", -9, 32, 0, 3000, 3}};
        for (int i = 0; i < kDrumPads; ++i) {
            const auto& pad = pads[i];
            if (pad.name == nullptr) {
                continue;
            }
            const auto file = media.getChildFile(juce::String{pad.name} + ".wav");
            writeHit(file, 0.6, pad.hz, pad.decay, i + 1);
            backend.instruments().setPadSample(id, i, toPath(file));
            backend.instruments().setPad(id, i, "volume", pad.volume, true);
            backend.instruments().setPad(id, i, "pan", pad.pan, true);
            backend.instruments().setPad(id, i, "tune", pad.tune, true);
        }
        backend.instruments().setPad(id, 8, "mute", 1.0, true);
        if (state == 3) {
            const auto gone = media.getChildFile("sumiu.wav");
            writeHit(gone, 0.2, 200, 20, 3);
            backend.instruments().setPadSample(id, 2, toPath(gone));
            backend.instruments().info(id);
            gone.deleteFile();
            backend.history().undo();  // troca e desfaz não apaga: aponta o pad para o arquivo que sumiu
            backend.history().redo();
        }
    }
    if (!drum && state != 5) {
        const auto sfz = media.getChildFile(state == 7 ? "captura_velha.sfz" : "piano_sala.sfz");
        if (state == 7) {
            sfz.replaceWithText("isto nao e um sfz");
        } else {
            juce::String text;
            for (int i = 0; i < 4; ++i) {
                const int low = 21 + i * 22, high = i == 3 ? 108 : low + 21;
                const auto name = "piano_" + juce::String{i} + ".wav";
                writeHit(media.getChildFile(name), 1.0, 110.0 * (i + 1), 3.0, 40 + i);
                if (state == 8 && i == 2) {
                    text << "<region> sample=" << name << " lokey=65 hikey=72 pitch_keycenter=68\n";
                    text << "<region> sample=falta.wav lokey=73 hikey=76 pitch_keycenter=74\n";
                    text << "<region> sample=" << name << " lokey=77 hikey=86 pitch_keycenter=80\n";
                    continue;
                }
                text << "<region> sample=" << name << " lokey=" << low << " hikey=" << high << " pitch_keycenter=" << (low + 10)
                     << "\n";
            }
            sfz.replaceWithText(text);
        }
        backend.instruments().setSfz(id, toPath(sfz));
        const std::pair<const char*, double> values[] = {{"attack", 4.0},  {"decay", 900.0}, {"sustain", 70.0},
                                                         {"release", 420.0}, {"fine", -8.0},  {"volume", -4.0}};
        for (const auto& [key, value] : values) {
            backend.instruments().setValue(id, key, value, true);
        }
        if (state == 6) {
            backend.instruments().info(id);
            sfz.moveFileTo(media.getChildFile("piano_guardado.sfz"));
            backend.instruments().setSfz(id, toPath(sfz));
        }
    }
    for (int i = 0; i < 1000; ++i) {  // a carga é em outra thread
        const auto info = backend.instruments().info(id);
        if (!info.ok() || !info.value().busy) {
            break;
        }
        juce::Thread::sleep(10);
    }
}

// Biblioteca de samples, favoritos e marcadores do mockup Navegador, tudo dentro da pasta de saída.
void seedNavigator(const juce::File& outputDir)
{
    const auto root = outputDir.getChildFile("biblioteca");
    struct Seed {
        const char* path;
        double seconds;
        int colour;
        bool favourite;
    };
    const Seed seeds[] = {{"Bateria/Bumbos/bumbo_seco", 1, 20, false}, {"Bateria/Bumbos/bumbo_fundo", 1, 0, false},
                          {"Bateria/Caixas/caixa_madeira", 1, 0, true}, {"Bateria/Pratos/prato_seco", 1, 0, false},
                          {"Bateria/Loops/groove_96", 10, 20, false}, {"Ambientes/chuva_telhado", 42, 14, false},
                          {"Ambientes/estalo_vinil", 12, 0, false}, {"Ambientes/ruido_fita", 30, 0, true},
                          {"Vozes/coro_aberto", 8, 16, true}, {"Vozes/palma_sala", 1, 0, false}};
    juce::String marks;
    for (const auto& seed : seeds) {
        const auto file = root.getChildFile(juce::String{seed.path} + ".wav");
        file.getParentDirectory().createDirectory();
        if (!file.existsAsFile()) {
            writeHit(file, seed.seconds, 80.0, 6.0 / seed.seconds, 7);
        }
        if (seed.colour != 0 || seed.favourite) {
            marks << "marca\t" << (seed.favourite ? "1" : "0") << "\t" << seed.colour << "\t" << file.getFullPathName() << "\n";
        }
    }
    const auto settings = outputDir.getChildFile("navegador");
    settings.createDirectory();
    const auto downloads = outputDir.getChildFile("Downloads");
    downloads.createDirectory();
    marks << "lugares\nlugar\tBiblioteca\nlugar\t" << juce::String::fromUTF8("Gravações") << "\nlugar\t"
          << downloads.getFullPathName() << "\n";
    settings.getChildFile("navegador.txt").replaceWithText(marks, false, false, "\n");
    setEnvironment("DAW_NAVIGATOR_DIR", settings);
    setEnvironment("DAW_LIBRARY_DIR", root);
}

// Cronometra um arquivo de áudio grande na timeline (DAW_SNAPSHOT_WAV): importar, pintar e repintar já com os picos.
int measureLongAudio(Backend& backend, const juce::File& outputDir, const juce::File& wav)
{
    const auto elapsed = [](double since) { return juce::Time::getMillisecondCounterHiRes() - since; };
    const auto track = backend.tracks().add(TrackKind::audio, "Onda longa");
    if (!track.ok()) {
        std::cerr << "snapshot: " << track.error().message << std::endl;
        return 1;
    }
    auto start = juce::Time::getMillisecondCounterHiRes();
    const auto clip = backend.clips().importAudio(track.value(), toPath(wav), daw::Beats{0.0});
    std::cout << "importar: " << elapsed(start) << " ms" << std::endl;
    if (!clip.ok()) {
        std::cerr << "snapshot: " << clip.error().message << std::endl;
        return 1;
    }
    FitView fit(backend);
    fit.setBounds(0, 0, 1920, 1032);
    fit.setVisible(true);
    start = juce::Time::getMillisecondCounterHiRes();
    fit.createComponentSnapshot(fit.getLocalBounds(), false);
    std::cout << "primeira pintura: " << elapsed(start) << " ms" << std::endl;
    start = juce::Time::getMillisecondCounterHiRes();
    for (std::int64_t last = -1; backend.waveforms().revision() != last && elapsed(start) < 120000.0;) {
        last = backend.waveforms().revision();
        juce::Thread::sleep(500);
    }
    std::cout << "picos lidos em segundo plano: " << elapsed(start) << " ms" << std::endl;
    start = juce::Time::getMillisecondCounterHiRes();
    const auto image = fit.createComponentSnapshot(fit.getLocalBounds(), false);
    std::cout << "repintura com a onda: " << elapsed(start) << " ms" << std::endl;
    juce::FileOutputStream stream{outputDir.getChildFile("onda-longa.png")};
    juce::PNGImageFormat png;
    return stream.openedOk() && png.writeImageToStream(image, stream) ? 0 : 1;
}

int runSnapshot(const juce::File& outputDir, bool openAudio)
{
    if (!outputDir.createDirectory().wasOk()) {
        std::cerr << juce::String::fromUTF8("snapshot: não consegui criar a pasta ") << outputDir.getFullPathName() << std::endl;
        return 1;
    }
    Backend backend{openAudio};
    const auto project = outputDir.getChildFile(juce::String::fromUTF8("Estrada à noite.tracktionedit"));
    const bool fresh = !project.existsAsFile();
    const auto opened = project.existsAsFile() ? backend.project().open(toPath(project))
                                              : backend.project().create(toPath(project));
    if (!opened.ok()) {
        std::cerr << "snapshot: " << opened.error().message << std::endl;
        return 1;
    }

    const auto longWav = juce::SystemStats::getEnvironmentVariable("DAW_SNAPSHOT_WAV", {});
    if (longWav.isNotEmpty()) {
        return measureLongAudio(backend, outputDir, juce::File(longWav));
    }
    TimelineView::designWaves = true;  // as cenas seguem o desenho do mockup
    if (fresh) {
        populateSampleProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
    }
    ensureTimbreLibrary(outputDir);
    seedNavigator(outputDir);
    seedTimbres(backend, outputDir);
    const auto only = juce::SystemStats::getEnvironmentVariable("DAW_SNAPSHOT_SOMENTE", {});  // só as cenas com este prefixo
    int written = 0;
    for (const auto& shot : shotList()) {
        if (only.isNotEmpty() && !shot.name.startsWith(only)) {
            continue;
        }
        ThemeStore::instance().select(shot.theme, false);
        FxView::demoSignal = shot.signal;
        FxView::demoLoading = shot.loading;
        if (shot.preview == Preview::timbreNavVazio) {
            clearTimbres(backend);
        }
        if (shot.sample) {
            populateSampleProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        prepareScene(backend, shot.preview, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        prepareTimbreScene(backend, shot.preview);
        if (shot.preview == Preview::clipAudio) {
            addSignalClip(backend, outputDir);
        }
        const bool withEffects = shot.preview == Preview::effectList || shot.preview == Preview::mixerFullEffects;
        if (withEffects) {
            addSampleEffects(backend);
        }
        if (shot.fx >= 0) {
            setOnlyEffect(backend, fx::fxSpecs()[static_cast<std::size_t>(shot.fx)],
                          outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        if (shot.automate) {
            addSampleAutomation(backend);
        }
        if (shot.signal) {
            if (const auto tracks = backend.tracks().list(); tracks.ok() && !tracks.value().empty()) {
                if (const auto effects = backend.effects().list(tracks.value().front().id);
                    effects.ok() && !effects.value().empty() && effects.value().front().kind == EffectKind::amp) {
                    backend.effects().setParam(effects.value().front().id, "gate", -50.0);
                }
            }
        }
        if (shot.ir > 0) {
            setIrState(backend, shot.ir, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        if (shot.inst > 0) {
            setInstrument(backend, shot.inst, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        if (shot.tracks > 0) {
            setTrackCount(backend, shot.tracks);
        }
        const bool design = shot.name.startsWith("cmp-");
        if (design && shot.preview != Preview::timelineEmpty) {
            populateDesignProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        FitView fit(backend);
        fit.setBounds(0, 0, shot.width, shot.height);
        fit.setVisible(true);
        if (shot.navigator >= 0) {
            fit.view().setNavigatorOpen(shot.navigator == 1);
        }
        if (shot.navWidth > 0) {
            fit.view().setNavigatorWidth(shot.navWidth, false);
        }
        if (shot.headerWidth > 0) {
            fit.view().setTimelineHeaderWidth(shot.headerWidth);
        }
        fit.view().session().setDemo(demoSession);
        if (shot.name.startsWith("base-") || (design && shot.preview != Preview::timelineEmpty)) {
            fit.view().bottomPanel().setMixerDemo(demoMixer);
        }
        if (design) {
            applyDesignDemo(backend, fit.view(), shot.preview);
        }
        fit.view().applyPreview(shot.preview);
        if (!shot.options.empty()) {
            fit.view().showOptionsDemo(shot.options, demoFacts(shot.state), shot.state == "lista" ? "buffer" : "");
        }
        if (shot.preview == Preview::clipAudio) {  // os picos são lidos em segundo plano
            fit.createComponentSnapshot(fit.getLocalBounds(), false);
            for (std::int64_t last = -1; backend.waveforms().revision() != last;) {
                last = backend.waveforms().revision();
                juce::Thread::sleep(200);
            }
        }
        if (design && shot.navigator == 1) {
            fit.view().applyPreview(Preview::navSamples);
        }
        if (!shot.update.empty()) {
            fit.view().showUpdateDemo("0.1.0", demoUpdate(shot.update));
        }
        const auto image = fit.createComponentSnapshot(fit.getLocalBounds(), false);
        const auto file = outputDir.getChildFile(shot.name + ".png");
        juce::FileOutputStream stream{file};
        if (stream.openedOk()) {
            stream.setPosition(0);
            stream.truncate();
            juce::PNGImageFormat png;
            if (png.writeImageToStream(image, stream)) {
                ++written;
            }
        }
        if (design) {
            populateSampleProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        if (shot.tracks > 0 || withEffects || shot.inst > 0 || shot.preview == Preview::timbreAlturas) {
            populateSampleProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
        }
        if (shot.preview == Preview::timbreNavVazio) {
            seedTimbres(backend, outputDir);
        }
    }
    // Tela de inicialização (mockups Ab*): não faz parte da janela principal.
    struct SplashShot {
        juce::String theme, name;
        splash::Stage stage;
        bool noAudio;
        int side;
        const char* project;
    };
    std::vector<SplashShot> splashes{
        {"mercurio", "abertura-audio", splash::Stage::audio, false, 560, "Estrada à noite"},
        {"mercurio", "abertura-midi", splash::Stage::midi, false, 560, "Estrada à noite"},
        {"mercurio", "abertura-plugins", splash::Stage::plugins, false, 560, "Estrada à noite"},
        {"mercurio", "abertura-projeto", splash::Stage::project, false, 560, "Estrada à noite"},
        {"mercurio", "abertura-vazio", splash::Stage::project, false, 560, ""},
        {"mercurio", "abertura-aviso", splash::Stage::project, true, 560, "Estrada à noite"},
        {"mercurio", "abertura-minima-aviso", splash::Stage::project, true, 480, "Estrada à noite"}};
    for (const auto* theme : {"espaco", "realeza", "marinho", "royal"}) {
        splashes.push_back({theme, juce::String{"abertura-tema-"} + theme, splash::Stage::plugins, false, 560, ""});
    }
    for (const auto& scene : splashes) {
        if (only.isNotEmpty() && !scene.name.startsWith(only)) {
            continue;
        }
        ThemeStore::instance().select(scene.theme, false);
        Splash view{scene.project};
        view.setSize(scene.side, scene.side);
        view.setStage(scene.stage);
        if (scene.noAudio) {
            view.setNoAudio();
        }
        const auto file = outputDir.getChildFile(scene.name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream{file};
        juce::PNGImageFormat png;
        if (stream.openedOk() && png.writeImageToStream(view.createComponentSnapshot(view.getLocalBounds(), false), stream)) {
            ++written;
        }
    }
    // a cena "vazio" tira as faixas: devolve o exemplo para o próximo snapshot
    if (const auto tracks = backend.tracks().list(); tracks.ok() && tracks.value().empty()) {
        populateSampleProject(backend, outputDir.getChildFile(juce::String::fromUTF8("midia")));
    }
    std::cout << "snapshot: " << written << " imagens em " << outputDir.getFullPathName() << std::endl;
    ThemeStore::instance().select("espaco", false);
    return written > 0 ? 0 : 1;
}
}  // namespace daw::ui
