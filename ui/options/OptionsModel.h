#pragma once

#include "core/Preferences.h"

#include <array>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

// Conteúdo de cada seção da janela Opções (design Opcoes.dc.html): o que a tela mostra, a partir das
// preferências e dos fatos lidos do motor. Puro: sem JUCE, testado em tests/options_model_test.cpp.
namespace daw::ui::options {
struct Section {
    const char* id;
    const char* title;
};
inline constexpr std::array<Section, 9> sections{{{"audio", "Áudio"}, {"midi", "MIDI e teclado"},
                                                  {"aparencia", "Aparência"}, {"gravacao", "Gravação e clipes"},
                                                  {"arquivos", "Arquivos"}, {"plugins", "Plugins VST"},
                                                  {"modelos", "Modelos de IA"},
                                                  {"projeto", "Projeto"}, {"sobre", "Sobre"}}};

inline int sectionIndex(const std::string& id)
{
    for (std::size_t i = 0; i < sections.size(); ++i) {
        if (id == sections[i].id) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

enum class RowType { choice, toggle, number, info, button, folder, note, input, midiPort, themes, pluginFolder,
                     scan, blocked, brand, update, licences };

struct Row {
    RowType type = RowType::info;
    std::string id{};
    std::string label{};
    std::string note{};
    std::vector<std::string> options{};  // choice e toggle
    int selected = -1;
    std::string value{};                 // number, info, e o texto de choice fora da lista
    std::string button{};                // button, folder, blocked
    bool on = false;                   // input, midiPort
    bool disabled = false;
    bool soon = false;                 // ainda não existe: desligado, com "em breve"
    int index = 0;                     // qual entrada, porta, pasta ou arquivo
};

struct Group {
    std::string title;
    std::vector<Row> rows;
};

struct InputFact {
    std::string channel;  // "Entrada 1"
    std::string name;     // nome dado pelo usuário
    bool on = true;
};

struct MidiFact {
    std::string name;
    bool on = false;
};

struct FolderFact {
    std::string path;
    int plugins = 0;
    bool removable = false;
    bool missing = false;
};

enum class UpdateState { unchecked, current, checking, available, downloading, ready, error, failed, signature };

struct UpdateFact {
    UpdateState state = UpdateState::unchecked;
    std::string version;  // a nova
    int sizeMb = 0;
    int percent = 0;
    std::vector<std::string> notes;
    std::string message;    // erro
    std::string checkedAt;  // hora da última verificação que deu certo, "18:40"
};

struct ScanFact {
    bool running = false;
    std::string current;
    int done = 0, total = 0;
    int known = 0;
};

// Fatos do motor e da máquina, lidos pela tela antes de montar a seção.
struct Facts {
    bool recording = false;
    // Áudio
    std::vector<std::string> drivers;
    int driver = -1;
    std::vector<std::string> outputs, inputDevices;
    std::string output, input;
    bool separateInput = false;  // fora do ASIO a entrada é outro dispositivo
    std::vector<double> rates;
    double rate = 0.0;
    std::vector<int> buffers;
    int buffer = 0;
    bool driverPanel = false;
    std::string missingDevice;  // o dispositivo escolhido não responde
    bool testing = false;
    std::vector<InputFact> inputs;
    int channelsWithoutTrack = -1;  // -1 sem projeto
    std::vector<MidiFact> midi;
    // Aparência
    bool animations = true, followWindows = true;
    // Gravação
    int countIn = 0;       // 0 desligada, 1, 2 compassos
    int quantisation = -1; // 0 nenhuma, 1 um tempo, 2 um compasso; -1 sem projeto
    // Arquivos
    std::string projectsFolder, libraryFolder;
    // Plugins
    std::vector<FolderFact> pluginFolders;
    ScanFact scan;
    std::vector<std::string> blocked;  // caminhos
    // Projeto
    std::string projectName;
    double bpm = 0.0;
    // Sobre
    std::string version;
    UpdateFact update;
    bool copied = false, showLicences = false;
    bool playing = false;
    // Modelos de IA (Separar Stems)
    bool stemPython = false, stemInstaller = false, stemGpu = false;
    bool stemFission = false, stemFour = false, stemSix = false, stemRoformer = false;
    bool stemDrumsep = false, stemVoices = false, stemGuitars = false;
};

inline std::string comma(std::string text)
{
    for (auto& c : text) {
        if (c == '.') {
            c = ',';
        }
    }
    return text;
}

inline std::string rateLabel(double hz)
{
    char text[32];
    std::snprintf(text, sizeof text, "%g", hz / 1000.0);
    return comma(text) + " kHz";
}

// Ida e volta do buffer (entrada + saída), como no design.
inline std::string bufferDelay(int buffer, double rate)
{
    if (buffer <= 0 || rate <= 0.0) {
        return "--";
    }
    char text[32];
    std::snprintf(text, sizeof text, "%.1f", buffer * 2.0 * 1000.0 / rate);
    return comma(text) + " ms";
}

inline std::string fileName(const std::string& path)
{
    const auto slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// Aviso amarelo no topo da seção; vazio sem aviso.
inline std::string warningFor(const std::string& section, const Facts& facts)
{
    if (section == "audio" && !facts.missingDevice.empty()) {
        return facts.missingDevice + " não responde. Confira o cabo USB ou escolha outro dispositivo.";
    }
    if (facts.recording && (section == "audio" || section == "gravacao")) {
        return "Gravando agora. Pare a gravação para mudar dispositivo, entradas, taxa, buffer ou formato.";
    }
    return {};
}

namespace detail {
inline Row choice(std::string id, std::string label, std::vector<std::string> options, int selected, std::string note = {})
{
    Row row{RowType::choice, std::move(id), std::move(label), std::move(note), std::move(options), selected};
    if (selected >= 0 && selected < static_cast<int>(row.options.size())) {
        row.value = row.options[static_cast<std::size_t>(selected)];
    }
    return row;
}

inline Row toggle(std::string id, std::string label, bool on, std::string note = {})
{
    return {RowType::toggle, std::move(id), std::move(label), std::move(note), {"Desligado", "Ligado"}, on ? 1 : 0};
}

inline Row plain(RowType type, std::string id, std::string label = {}, std::string note = {})
{
    return {type, std::move(id), std::move(label), std::move(note)};
}

inline Row button(std::string id, std::string label, std::string text, std::string note = {})
{
    auto row = plain(RowType::button, std::move(id), std::move(label), std::move(note));
    row.button = std::move(text);
    return row;
}

inline Row soon(Row row)
{
    row.soon = row.disabled = true;
    return row;
}

template <class T, class Label>
Row listed(std::string id, std::string label, const std::vector<T>& values, const T& current, Label&& name,
           std::string note = {})
{
    std::vector<std::string> options;
    int selected = -1;
    for (std::size_t i = 0; i < values.size(); ++i) {
        options.push_back(name(values[i]));
        if (values[i] == current) {
            selected = static_cast<int>(i);
        }
    }
    return choice(std::move(id), std::move(label), std::move(options), selected, std::move(note));
}

inline std::vector<Group> audio(const Facts& f)
{
    const auto same = [](const std::string& text) { return text; };
    Group device{"Dispositivo", {}};
    device.rows.push_back(choice("driver", "Sistema de áudio", f.drivers, f.driver));
    auto out = listed("disp", "Dispositivo", f.outputs, f.output, same);
    if (!f.missingDevice.empty()) {
        out.value = f.missingDevice + " (desligada)";
    } else if (out.selected < 0) {
        out.value = "Escolha um dispositivo";
    }
    device.rows.push_back(out);
    if (f.separateInput) {
        auto in = listed("dispEntrada", "Dispositivo de entrada", f.inputDevices, f.input, same);
        if (in.selected < 0) {
            in.value = "Escolha uma entrada";
        }
        device.rows.push_back(in);
    }
    device.rows.push_back(soon(choice("saida", "Saída principal", {"Saídas 1 e 2"}, 0)));
    auto test = button("teste", "Testar a saída", f.testing ? "Tocando..." : "Tocar um som");
    test.disabled = f.output.empty();
    device.rows.push_back(test);
    if (f.driverPanel) {
        device.rows.push_back(button("painel", "Painel do driver", "Configurar driver"));
    }

    Group inputs{"Entradas em uso", {}};
    inputs.rows.push_back(plain(RowType::note, "entradasNota", {},
                                f.inputs.empty() ? "Nenhum canal de entrada aberto."
                                                 : "O nome aparece na escolha de entrada da faixa. "
                                                   "Entrada desligada some dessa escolha."));
    if (!f.inputs.empty()) {
        const int free = f.channelsWithoutTrack;
        auto create = button("faixasCanais", "Uma faixa por canal de entrada", "Criar faixas",
                             free < 0    ? "Abra um projeto antes."
                             : free == 0 ? "Todos os canais já têm faixa."
                             : free == 1 ? "Falta 1 canal. Não arma nem liga o monitor."
                                         : "Faltam " + std::to_string(free)
                                               + " canais. Não arma nem liga o monitor.");
        create.disabled = f.recording || free <= 0;
        inputs.rows.push_back(create);
    }
    for (std::size_t i = 0; i < f.inputs.size(); ++i) {
        auto row = plain(RowType::input, "entrada", f.inputs[i].channel);
        row.value = f.inputs[i].name;
        row.on = f.inputs[i].on;
        row.index = static_cast<int>(i);
        row.disabled = f.recording;
        inputs.rows.push_back(row);
    }

    Group speed{"Desempenho", {}};
    speed.rows.push_back(listed("taxa", "Taxa de amostragem", f.rates, f.rate, rateLabel));
    speed.rows.push_back(listed(
        "buffer", "Tamanho do buffer", f.buffers, f.buffer,
        [](int samples) { return std::to_string(samples) + " amostras"; },
        "Menor responde mais rápido. Maior pesa menos no processador."));
    auto delay = plain(RowType::info, "atraso", "Atraso do buffer, ida e volta");
    delay.value = bufferDelay(f.buffer, f.rate);
    speed.rows.push_back(delay);

    if (f.recording) {
        for (auto* group : {&device, &speed}) {
            for (auto& row : group->rows) {
                if (row.id != "atraso") {
                    row.disabled = true;
                }
            }
        }
    }
    return {device, inputs, speed};
}

inline std::vector<Group> midi(const Facts& f, bool pickupWait)
{
    Group ports{"Portas MIDI", {}};
    if (f.midi.empty()) {
        ports.rows.push_back(plain(RowType::note, "semPortas", {}, "Nenhuma porta MIDI encontrada."));
    }
    for (std::size_t i = 0; i < f.midi.size(); ++i) {
        auto row = plain(RowType::midiPort, "porta", f.midi[i].name, f.midi[i].on ? "Ligada" : "Não usada");
        row.on = f.midi[i].on;
        row.index = static_cast<int>(i);
        row.disabled = f.recording;
        ports.rows.push_back(row);
    }
    return {ports,
            {"Teclado do computador", {soon(toggle("tecmidi", "Tocar notas pelo teclado", false))}},
            {"Mapeamento",
             {soon(button("mapteclas", "Teclas do computador", "Mapear",
                          "Fecha esta janela e acende o que pode ser mapeado.")),
              soon(button("mapmidi", "Controles MIDI", "Mapear",
                          "Mexa no botão do teclado e clique no controle da tela.")),
              choice("pegada", "Ao mexer num controle mapeado", {"Pular para o valor", "Esperar passar pelo valor"},
                     pickupWait ? 1 : 0, "Esperar evita salto no volume quando o botão está em outra posição.")}}};
}

inline std::vector<Group> looks(const Preferences& p, const Facts& f)
{
    auto scale = plain(RowType::number, "escala", "Tamanho da interface");
    scale.value = std::to_string(p.interfaceScale) + "%";
    auto grid = plain(RowType::number, "grade", "Força da grade");
    grid.value = std::to_string(p.gridStrength) + "%";
    return {{"Tema", {plain(RowType::themes, "temas")}},
            {"Tela",
             {scale, grid, toggle("anim", "Animações", f.animations),
              toggle("segue", "Seguir o Windows", f.followWindows,
                     "Para as animações quando o Windows pede menos movimento.")}},
            {"Faixas e clipes novos",
             {choice("corfaixa", "Cor da faixa nova", {"Uma diferente por faixa", "Sempre a cor 1"}, p.newTrackColour),
              choice("corclipe", "Cor do clipe novo", {"A da faixa", "Uma diferente por clipe"}, p.newClipColour)}}};
}

inline std::vector<Group> recording(const Preferences& p, const Facts& f)
{
    const int bits = p.recordBits == 16 ? 0 : p.recordBits == 32 ? 2 : 1;
    auto format = choice("formato", "Formato do arquivo",
                         {"WAV, 16 bits", "WAV, 24 bits", "WAV, 32 bits flutuante"}, bits);
    format.disabled = f.recording;
    Row monitor = choice("monitor", "Monitor da faixa nova", {"Off", "Auto", "On"}, p.newTrackMonitor);
    monitor.type = RowType::toggle;
    // O motor conta 0, 1 ou 2 compassos; 4 ainda não existe.
    auto count = choice("contagem", "Contagem de entrada", {"Desligada", "1 compasso", "2 compassos"}, f.countIn);
    auto launch = choice("disparo", "Quantização dos disparos",
                         {"Nenhuma", "1 tempo", "1 compasso", "2 compassos", "4 compassos"}, f.quantisation);
    launch.disabled = f.quantisation < 0;
    int quantised = 0;
    for (std::size_t i = 0; i < recordQuantiseChoices.size(); ++i) {
        if (recordQuantiseChoices[i] == p.recordQuantise) {
            quantised = static_cast<int>(i);
        }
    }
    return {{"Gravar",
             {format, count,
              choice("quantiza", "Acertar o MIDI ao gravar", {"Desligado", "1/4", "1/8", "1/16", "1/32"}, quantised),
              monitor, toggle("armaum", "Armar uma faixa por vez", p.armExclusive, "Ctrl+clique arma mais de uma."),
              toggle("soloum", "Solo em uma faixa por vez", p.soloExclusive,
                     "Ctrl+clique põe solo em mais de uma.")}},
            {"Clipes de áudio",
             {toggle("segueand", "Seguir o andamento", p.followTempo,
                     "Vale para o áudio que você importar daqui em diante."),
              toggle("fade", "Fade curto nas bordas", p.edgeFade, "Tira o estalo no começo e no fim do clipe.")}},
            {"Session", {launch, toggle("proxcena", "Ir para a próxima cena ao disparar", p.advanceScene)}}};
}

inline std::vector<Group> files(const Preferences& p, const Facts& f)
{
    const auto folder = [](std::string id, std::string label, std::string path) {
        auto row = plain(RowType::folder, std::move(id), std::move(label), std::move(path));
        row.button = "Trocar pasta";
        return row;
    };
    const std::vector<int> minutes(autosaveChoices.begin(), autosaveChoices.end());
    return {{"Pastas",
             {folder("pprojetos", "Projetos", f.projectsFolder),
              soon(folder("pgrav", "Gravações", "Dentro da pasta de cada projeto")),
              folder("pbib", "Biblioteca", f.libraryFolder)}},
            {"Projetos",
             {listed("copia", "Cópia automática", minutes, p.autosaveMinutes,
                     [](int m) { return m == 0 ? std::string{"Nunca"} : "A cada " + std::to_string(m) + " minutos"; },
                     "Fica numa pasta ao lado. Não salva por cima do projeto."),
              choice("abrir", "Ao abrir o app", {"Abrir o último projeto", "Começar um projeto vazio"},
                     p.openLastProject ? 0 : 1)}}};
}

inline std::vector<Group> plugins(const Preferences& p, const Facts& f)
{
    Group folders{"Pastas de VST3", {}};
    for (std::size_t i = 0; i < f.pluginFolders.size(); ++i) {
        const auto& item = f.pluginFolders[i];
        const auto note = item.missing      ? std::string{"Pasta ausente"}
                          : item.plugins == 1 ? std::string{"1 plugin"}
                                              : std::to_string(item.plugins) + " plugins";
        auto row = plain(RowType::pluginFolder, "vstpasta", item.path, note);
        row.on = item.missing;
        row.button = item.removable ? "Tirar" : "";
        row.index = static_cast<int>(i);
        folders.rows.push_back(row);
    }
    folders.rows.push_back(toggle("procura", "Procurar plugins novos ao abrir", p.scanOnStart));
    auto scan = plain(RowType::scan, "escan");
    if (f.scan.running) {
        scan.on = true;
        scan.label = f.scan.current.empty() ? "Escaneando" : "Escaneando: " + f.scan.current;
        scan.value = std::to_string(f.scan.done) + " de " + std::to_string(f.scan.total);
        scan.selected = f.scan.total > 0 ? f.scan.done * 100 / f.scan.total : 0;
    } else {
        scan.value = std::to_string(f.scan.known) + (f.scan.known == 1 ? " plugin conhecido" : " plugins conhecidos");
    }
    folders.rows.push_back(scan);

    Group bad{"Com problema", {}};
    for (std::size_t i = 0; i < f.blocked.size(); ++i) {
        auto row = plain(RowType::blocked, "ruim", fileName(f.blocked[i]),
                         "Travou ao ser escaneado. O app segue sem ele.");
        row.button = "Tentar de novo";
        row.index = static_cast<int>(i);
        row.disabled = f.scan.running;
        bad.rows.push_back(row);
    }
    if (bad.rows.empty()) {
        bad.rows.push_back(plain(RowType::note, "semRuins", {}, "Nenhum. Todos os plugins abriram."));
    }
    return {folders, bad,
            {"Janelas de plugin",
             {toggle("abrejan", "Abrir a janela ao inserir", p.openPluginWindow),
              toggle("varias", "Várias janelas abertas", p.manyPluginWindows, "Desligado, abrir uma fecha a anterior."),
              toggle("esconde", "Esconder as de outras faixas", p.hideOtherPluginWindows,
                     "Mostra só as janelas da faixa escolhida.")}}};
}

inline std::vector<Group> models(const Preferences& p, const Facts& f)
{
    const auto state = [](std::string id, std::string label, bool installed, std::string note) {
        auto row = plain(RowType::info, std::move(id), std::move(label), std::move(note));
        row.value = installed ? "Instalado" : "Falta instalar";
        return row;
    };
    auto install = button("instalarstems", "Instalar ou reparar",
                          f.stemInstaller ? "Abrir o assistente" : "Indisponível",
                          f.stemInstaller ? "Baixa o Python e os modelos. Pede permissão de administrador."
                                          : "O assistente vem com o instalador do PlayRec DAW.");
    install.disabled = !f.stemInstaller;
    auto mode = choice("modostems", "Modo ao abrir", {"4 instrumentos", "6 instrumentos"}, p.stemsMode == 4 ? 0 : 1);
    auto device = choice("ondestems", "Onde processar", {"Placa de vídeo", "Processador"},
                         f.stemGpu && !p.stemsCpu ? 0 : 1, f.stemGpu ? "" : "Não há placa NVIDIA neste computador.");
    device.disabled = !f.stemGpu;
    return {{"Instalação",
             {state("python", "Python e bibliotecas", f.stemPython, "Fica ao lado do app; não mexe no Python do sistema."),
              install}},
            {"Modelos",
             {state("mfission", "Stem Fission (4 instrumentos)", f.stemFission, "Só com placa NVIDIA."),
              state("mfour", "htdemucs (4 instrumentos)", f.stemFour, "Reserva do modo de 4."),
              state("msix", "htdemucs 6s (6 instrumentos)", f.stemSix, "Inclui guitarra e piano."),
              state("mroformer", "Roformer híbrido", f.stemRoformer, "Usado só pelo console."),
              state("mdrumsep", "DrumSep (Detalhar Bateria)", f.stemDrumsep, "Só uso não comercial."),
              state("mvozes", "Karaoke RoFormer (Detalhar Voz)", f.stemVoices, "Licença GPL-3.0."),
              state("mguitarra", "Mel-Band RoFormer (Detalhar Guitarra)", f.stemGuitars, "Licença OpenRAIL++.")}},
            {"Separar Stems", {mode, device}}};
}

inline std::vector<Group> project(const Facts& f)
{
    const auto title = f.projectName.empty() ? std::string{"Nenhum projeto aberto"} : "Só em " + f.projectName;
    auto tempo = plain(RowType::number, "bpm", "Andamento");
    if (f.bpm > 0.0) {
        char text[32];
        std::snprintf(text, sizeof text, "%.2f", f.bpm);
        tempo.value = comma(text) + " BPM";
    } else {
        tempo.value = "--";
        tempo.disabled = true;
    }
    return {{title,
             {soon(choice("tom", "Tom", {"C"}, 0)), soon(choice("modo", "Escala", {"Menor"}, 0)),
              soon(toggle("usatom", "Usar o tom do projeto", false)), tempo,
              soon(choice("comp", "Fórmula de compasso", {"4/4"}, 0))}}};
}

// Cartão da atualização: value = título, note = detalhe, options = botões (button = o de destaque),
// selected = botão preso, on/index = barra, label = novidades.
inline Row updateCard(const Facts& f)
{
    const auto& u = f.update;
    auto row = plain(RowType::update, "at-nunca");
    const auto named = "Versão " + u.version;
    switch (u.state) {
    case UpdateState::unchecked:
        row.value = "Procurar uma versão nova";
        row.note = "Nada é baixado sem você mandar.";
        row.options = {"Procurar agora"};
        break;
    case UpdateState::current:
        row.id = "at-emdia";
        row.value = "Você está na versão mais nova";
        row.note = u.checkedAt.empty() ? "" : "Verificado hoje às " + u.checkedAt + ".";
        row.options = {"Procurar de novo"};
        break;
    case UpdateState::checking:
        row.id = "at-vendo";
        row.value = "Procurando uma versão nova";
        row.note = "Leva poucos segundos.";
        break;
    case UpdateState::available:
        row.id = "at-nova";
        row.value = named + " disponível";
        row.note = "Download de " + std::to_string(u.sizeMb) + " MB. Você tem a " + f.version + ".";
        row.options = {"Baixar", "Ver o que muda"};
        row.button = "Ver o que muda";
        break;
    case UpdateState::downloading:
        // O download confere o arquivo antes de terminar: em 100% é isso que está acontecendo.
        if (u.percent >= 100) {
            row.id = "at-vendo";
            row.value = "Conferindo a assinatura";
            row.note = "O app confere se o arquivo veio do PlayRec.";
            break;
        }
        row.id = "at-baixando";
        row.value = "Baixando a versão " + u.version;
        row.note = std::to_string(u.sizeMb * u.percent / 100) + " de " + std::to_string(u.sizeMb)
                   + " MB. Pode continuar trabalhando.";
        row.options = {"Cancelar", "Abrir janela"};
        row.on = true;
        row.index = u.percent;
        break;
    case UpdateState::ready:
        row.id = "at-pronta";
        row.value = named + " pronta para instalar";
        if (f.recording || f.playing) {
            row.note = f.recording ? "Pare a gravação para instalar." : "Pare a música para instalar.";
            row.options = {"Abrir janela"};
        } else {
            row.note = "O app fecha, instala e abre de novo.";
            row.options = {"Ver o que muda", "Instalar e reabrir"};
            row.button = "Instalar e reabrir";
        }
        break;
    case UpdateState::error: {
        // "não foi possível conectar" e "rede indisponível" são falta de internet; o resto diz o que foi.
        const bool offline = u.message.find("conectar") != std::string::npos
                             || u.message.find("rede ") != std::string::npos;
        row.id = "at-erro";
        row.value = offline ? "Sem conexão com a internet" : "Não deu para verificar";
        row.note = offline ? "O app funciona normalmente sem ela." : u.message;
        row.options = {"Tentar de novo"};
        break;
    }
    case UpdateState::failed:
    case UpdateState::signature:
        row.id = "at-erro";
        row.value = u.state == UpdateState::failed ? "O download parou" : "O arquivo não passou na conferência";
        row.note = u.state == UpdateState::failed ? u.message + ". Nada foi instalado."
                                                  : "Ele foi apagado, e nada foi instalado.";
        row.options = {"Ver detalhes", "Tentar de novo"};
        break;
    }
    return row;
}

inline std::vector<Group> about(const Preferences& p, const Facts& f)
{
    auto brand = plain(RowType::brand, "marca");
    brand.value = f.version;
    brand.button = f.copied ? "Copiado" : "Copiar dados";
    auto licences = button("licencas", "Licenças", f.showLicences ? "Esconder" : "Ver",
                           "Bibliotecas e fontes usadas no app.");
    Group help{"Ajuda e licenças",
               {soon(button("registros", "Registros do app", "Abrir pasta",
                            "Ajudam a achar a causa de um travamento.")),
                licences}};
    if (f.showLicences) {
        help.rows.push_back(plain(RowType::licences, "listalic"));
    }
    return {{"PlayRec DAW", {brand}},
            {"Atualização",
             {updateCard(f),
              toggle("veratual", "Verificar ao abrir o app", p.checkUpdatesOnStart,
                     "Uma vez por dia. Só baixa quando você mandar.")}},
            help};
}
}  // namespace detail

inline std::vector<Group> buildSection(const std::string& section, const Preferences& preferences, const Facts& facts)
{
    switch (sectionIndex(section)) {
    case 1: return detail::midi(facts, preferences.pickupWait);
    case 2: return detail::looks(preferences, facts);
    case 3: return detail::recording(preferences, facts);
    case 4: return detail::files(preferences, facts);
    case 5: return detail::plugins(preferences, facts);
    case 6: return detail::models(preferences, facts);
    case 7: return detail::project(facts);
    case 8: return detail::about(preferences, facts);
    default: return detail::audio(facts);
    }
}
}  // namespace daw::ui::options
