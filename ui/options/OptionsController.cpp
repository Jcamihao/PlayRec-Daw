#include "ui/options/OptionsController.h"

#include "core/ChannelTracks.h"
#include "engine/Backend.h"
#include "ui/options/Behaviour.h"
#include "ui/options/PreferencesStore.h"
#include "ui/shell/ProjectsFolder.h"
#include "ui/theme/ThemeStore.h"
#include "ui/update/Updates.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace daw::ui {
namespace {
using options::Row;

std::string utf(const juce::String& text)
{
    return text.toStdString();
}

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

std::filesystem::path pathOf(const std::string& text)
{
    return std::filesystem::path{std::u8string{text.begin(), text.end()}};
}

std::string textOf(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

// Dois bipes curtos num WAV temporário, tocados pela pré-escuta na saída escolhida.
juce::File testSound()
{
    const auto file = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("playrec-teste-saida.wav");
    constexpr double rate = 48000.0;
    juce::AudioBuffer<float> buffer(2, static_cast<int>(rate * 0.9));
    buffer.clear();
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const double t = i / rate;
        const double local = std::fmod(t, 0.45);
        if (local < 0.3) {
            const double envelope = std::min({1.0, local / 0.01, (0.3 - local) / 0.05});
            const auto value = static_cast<float>(0.2 * envelope * std::sin(6.283185307 * (t < 0.45 ? 440.0 : 660.0) * t));
            buffer.setSample(0, i, value);
            buffer.setSample(1, i, value);
        }
    }
    file.deleteFile();
    juce::WavAudioFormat format;
    auto stream = file.createOutputStream();
    if (stream != nullptr) {
        const std::unique_ptr<juce::AudioFormatWriter> writer{
            format.createWriterFor(stream.get(), rate, 2, 16, {}, 0)};
        if (writer != nullptr) {
            stream.release();  // o escritor passa a ser o dono
            writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
        }
    }
    return file;
}
}  // namespace

OptionsController::OptionsController(Backend& backend, Host host) : backend_(backend), host_(std::move(host))
{
    view_.onClose = [this] { host_.close(); };
    view_.onSection = [this](const std::string& section) { open(section); };
    view_.onWarning = [this] {
        host_.report(backend_.devices().selectOutput(wantedOutput_));
        reload();
        refresh();
    };
    view_.onAction = [this](const Row& row, int arg, const juce::String& text) { act(row, arg, text); };
}

OptionsController::~OptionsController() = default;

void OptionsController::open(const std::string& section)
{
    previewing_ = false;
    const auto& wanted = section.empty() ? preferences().section : section;
    section_ = options::sections[static_cast<std::size_t>(options::sectionIndex(wanted))].id;
    if (section_ != preferences().section) {
        PreferencesStore::instance().update([this](Preferences& p) { p.section = section_; });
    }
    reload();
    refresh();
}

void OptionsController::preview(const std::string& section, options::Facts facts)
{
    previewing_ = true;
    section_ = section;
    facts_ = std::move(facts);
    refresh();
}

void OptionsController::reload()
{
    if (previewing_) {
        return;
    }
    facts_.outputs.clear();
    facts_.inputDevices.clear();
    facts_.midi.clear();
    facts_.drivers.clear();
    facts_.rates.clear();
    facts_.buffers.clear();
    if (section_ == "audio" || section_ == "midi") {
        if (const auto devices = backend_.devices().list(); devices.ok()) {
            for (const auto& device : devices.value()) {
                if (device.midi) {
                    facts_.midi.push_back({device.name, device.enabled});
                } else {
                    (device.input ? facts_.inputDevices : facts_.outputs).push_back(device.name);
                }
            }
        }
    }
    facts_.driver = -1;
    facts_.rate = 0.0;
    facts_.buffer = 0;
    facts_.driverPanel = false;
    facts_.separateInput = false;
    const auto setup = backend_.audioSetup().current();
    if (const auto drivers = backend_.audioSetup().drivers(); drivers.ok()) {
        for (const auto kind : drivers.value()) {
            if (setup.ok() && kind == setup.value().driver) {
                facts_.driver = static_cast<int>(facts_.drivers.size());
            }
            facts_.drivers.push_back(daw::driverLabel(kind));
        }
    }
    if (setup.ok()) {
        facts_.rates = setup.value().sampleRates;
        facts_.rate = setup.value().sampleRate;
        facts_.buffers = setup.value().bufferSizes;
        facts_.buffer = setup.value().bufferSize;
        facts_.driverPanel = setup.value().hasControlPanel;
        facts_.separateInput = setup.value().driver != daw::DriverKind::Asio;
    }
    if (section_ == "modelos") {
        readModels();
    }
    // known() e blocked() copiam as listas do motor: só na seção que as mostra.
    facts_.pluginFolders.clear();
    facts_.blocked.clear();
    if (section_ == "plugins") {
        const auto known = backend_.plugins().known();
        facts_.scan.known = static_cast<int>(known.size());
        const auto addFolder = [&](const juce::File& folder, bool removable) {
            options::FolderFact fact{utf(folder.getFullPathName()), 0, removable, !folder.isDirectory()};
            for (const auto& plugin : known) {
                if (juce::File::isAbsolutePath(utf(plugin.file)) && juce::File{utf(plugin.file)}.isAChildOf(folder)) {
                    ++fact.plugins;
                }
            }
            facts_.pluginFolders.push_back(fact);
        };
        const auto programs = juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory);
        addFolder(programs.getChildFile("Common Files/VST3"), false);
        for (const auto& folder : splitLines(preferences().vstFolders)) {
            addFolder(juce::File{utf(folder)}, true);
        }
        for (const auto& folder : host_.userFolders()) {
            addFolder(juce::File{utf(textOf(folder))}, false);
        }
        for (const auto& file : backend_.plugins().blocked()) {
            facts_.blocked.push_back(textOf(file));
        }
    }
}

void OptionsController::readModels()
{
    const auto app = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    facts_.stemPython = app.getChildFile("stems/python/python.exe").existsAsFile();
    facts_.stemInstaller = app.getChildFile("instalador/PlayRecStems.exe").existsAsFile();
    facts_.stemGpu = juce::File{"C:\\Windows\\System32\\nvcuda.dll"}.existsAsFile();
    facts_.stemFission = backend_.stems().installed(StemModel::fission);
    facts_.stemFour = backend_.stems().installed(StemModel::htdemucs4);
    facts_.stemSix = backend_.stems().installed(StemModel::htdemucs6);
    facts_.stemRoformer = backend_.stems().installed(StemModel::roformerHybrid);
    facts_.stemDrumsep = backend_.stems().installed(StemModel::drumSplit);
    facts_.stemVoices = backend_.stems().installed(StemModel::vocalsSplit);
    facts_.stemGuitars = backend_.stems().installed(StemModel::guitarSplit);
}

void OptionsController::refresh()
{
    const auto& prefs = preferences();
    if (!previewing_) {
        const auto state = backend_.transport().state();
        facts_.recording = state.ok() && state.value() == daw::TransportState::recording;
        facts_.playing = state.ok() && state.value() == daw::TransportState::playing;
        const auto status = backend_.devices().status();
        facts_.output = status.output;
        facts_.input = status.input;
        if (!status.output.empty()) {
            wantedOutput_ = status.output;
        }
        facts_.missingDevice = status.output.empty() ? wantedOutput_ : std::string{};
        facts_.testing = backend_.preview().playing();
        facts_.inputs.clear();
        const auto channels = backend_.devices().inputChannels();
        for (const auto& channel : channels) {
            facts_.inputs.push_back({channel.label, inputName(prefs, channel.key), !inputHidden(prefs, channel.key)});
        }
        const auto tracks = backend_.tracks().list();
        facts_.channelsWithoutTrack =
            tracks.ok() ? static_cast<int>(daw::tracksForChannels(channels, tracks.value(), prefs).size()) : -1;
        auto& store = ThemeStore::instance();
        facts_.animations = store.animationsChosen();
        facts_.followWindows = prefs.followWindows;
        const auto count = backend_.transport().countIn();
        facts_.countIn = count.ok() ? static_cast<int>(count.value()) : 0;
        const auto quantise = backend_.session().quantisation();
        facts_.quantisation = quantise.ok() ? static_cast<int>(quantise.value()) : -1;
        facts_.projectsFolder = utf(projectsFolder().getFullPathName());
        facts_.libraryFolder = utf(libraryFolder().getFullPathName());
        const auto progress = backend_.plugins().scanProgress();
        facts_.scan.running = progress.running;
        facts_.scan.current = progress.current;
        facts_.scan.done = progress.done;
        facts_.scan.total = progress.total;
        facts_.projectName = utf(host_.projectName());
        const auto tempo = backend_.transport().tempo();
        facts_.bpm = tempo.ok() ? tempo.value().value() : 0.0;
        facts_.version = DAW_VERSION;
        facts_.update = host_.updates().fact();
        facts_.copied = copiedAt_ != 0 && juce::Time::getMillisecondCounter() - copiedAt_ < 1500;
    }
    OptionsView::Content content;
    content.section = section_;
    content.warning = options::warningFor(section_, facts_);
    if (section_ == "audio" && !facts_.missingDevice.empty()) {
        content.warningButton = "Procurar de novo";
    }
    content.groups = options::buildSection(section_, prefs, facts_);
    view_.show(std::move(content));
}

void OptionsController::tick()
{
    if (previewing_) {
        return;
    }
    const bool scanning = backend_.plugins().scanProgress().running;
    if (wasScanning_ && !scanning) {
        reload();
    }
    wasScanning_ = scanning;
    if (section_ == "modelos") {
        readModels();  // o assistente instala por fora, com o app aberto
    }
    refresh();
}

void OptionsController::startScan()
{
    auto folders = host_.userFolders();
    for (const auto& folder : splitLines(preferences().vstFolders)) {
        folders.push_back(pathOf(folder));
    }
    host_.report(backend_.plugins().startScan(folders));
    wasScanning_ = true;
}

void OptionsController::chooseFolder(const juce::String& title, std::function<void(const std::string&)> picked)
{
    chooser_ = std::make_unique<juce::FileChooser>(title);
    const juce::WeakReference<OptionsController> self{this};
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [self, picked](const juce::FileChooser& chooser) {
                              const auto folder = chooser.getResult();
                              if (self == nullptr || folder == juce::File{}) {
                                  return;
                              }
                              picked(utf(folder.getFullPathName()));
                              self->reload();
                              self->refresh();
                              self->host_.changed();
                          });
}

void OptionsController::testOutput()
{
    host_.report(backend_.preview().play(pathOf(utf(testSound().getFullPathName()))));
}

void OptionsController::copyData()
{
    juce::String text;
    text << "PlayRec DAW " << DAW_VERSION << ", Windows 64 bits\n"
         << juce::SystemStats::getOperatingSystemName() << "\n";
    if (const auto setup = backend_.audioSetup().current(); setup.ok()) {
        text << utf(daw::driverLabel(setup.value().driver)) << ", " << utf(setup.value().device) << ", "
             << juce::String(setup.value().sampleRate) << " Hz, " << setup.value().bufferSize << " amostras\n";
    }
    juce::SystemClipboard::copyTextToClipboard(text);
    copiedAt_ = juce::Time::getMillisecondCounter();
}

void OptionsController::actAudio(const Row& row, int arg)
{
    const auto at = [arg](const auto& list) { return list[static_cast<std::size_t>(arg)]; };
    if (row.id == "driver") {
        if (const auto drivers = backend_.audioSetup().drivers(); drivers.ok()) {
            host_.report(backend_.audioSetup().selectDriver(at(drivers.value())));
        }
        wantedOutput_.clear();
    } else if (row.id == "disp" || row.id == "dispEntrada") {
        const bool input = row.id == "dispEntrada";
        const auto previous = input ? facts_.input : facts_.output;
        const auto name = input ? at(facts_.inputDevices) : at(facts_.outputs);
        const auto status = input ? backend_.devices().selectInput(name) : backend_.devices().selectOutput(name);
        if (!status.ok() && !previous.empty()) {
            // Não abriu: volta o anterior e mostra o motivo.
            input ? (void)backend_.devices().selectInput(previous) : (void)backend_.devices().selectOutput(previous);
        } else if (status.ok() && !input) {
            wantedOutput_ = name;
        }
        host_.report(status);
    } else if (row.id == "taxa") {
        host_.report(backend_.audioSetup().setSampleRate(at(facts_.rates)));
    } else if (row.id == "buffer") {
        host_.report(backend_.audioSetup().setBufferSize(at(facts_.buffers)));
    } else if (row.id == "teste") {
        testOutput();
    } else if (row.id == "painel") {
        host_.report(backend_.audioSetup().showControlPanel());
    }
}

void OptionsController::act(const Row& row, int arg, const juce::String& text)
{
    if (previewing_) {
        return;
    }
    const auto& id = row.id;
    auto& store = PreferencesStore::instance();
    const auto set = [&store](auto Preferences::* member, auto value) {
        store.update([&](Preferences& p) { p.*member = value; });
    };
    const bool on = arg == 1;

    if (id == "driver" || id == "disp" || id == "dispEntrada" || id == "taxa" || id == "buffer" || id == "teste"
        || id == "painel") {
        actAudio(row, arg);
    } else if (id == "entrada") {
        const auto channels = backend_.devices().inputChannels();
        if (row.index < static_cast<int>(channels.size())) {
            const auto& key = channels[static_cast<std::size_t>(row.index)].key;
            store.update([&](Preferences& p) {
                if (text.isNotEmpty() || arg == 1) {
                    setInputName(p, key, utf(text.trim()));
                } else {
                    setInputHidden(p, key, row.on);
                }
            });
        }
    } else if (id == "faixasCanais") {
        const auto colour = newTrackColour();
        const auto created = daw::createChannelTracks(backend_.devices(), backend_.tracks(), preferences(), colour);
        host_.report(created.ok() ? daw::Status{std::monostate{}} : daw::Status{created.error()});
    } else if (id == "porta") {
        host_.report(row.on ? backend_.devices().disableMidiInput(row.label)
                            : backend_.devices().enableMidiInput(row.label));
    } else if (id == "escala") {
        set(&Preferences::interfaceScale, stepped(interfaceScaleRange, preferences().interfaceScale, arg));
        juce::Desktop::getInstance().setGlobalScaleFactor(static_cast<float>(preferences().interfaceScale) / 100.0f);
    } else if (id == "grade") {
        set(&Preferences::gridStrength, stepped(gridStrengthRange, preferences().gridStrength, arg));
        ThemeStore::instance().sendChangeMessage();
    } else if (id == "anim") {
        ThemeStore::instance().setAnimationsEnabled(on);
    } else if (id == "segue") {
        set(&Preferences::followWindows, on);
    } else if (id == "corfaixa") {
        set(&Preferences::newTrackColour, arg);
    } else if (id == "corclipe") {
        set(&Preferences::newClipColour, arg);
        ThemeStore::instance().sendChangeMessage();
    } else if (id == "formato") {
        set(&Preferences::recordBits, recordBitChoices[static_cast<std::size_t>(arg)]);
        backend_.devices().setRecordBits(preferences().recordBits);
    } else if (id == "contagem") {
        host_.report(backend_.transport().setCountIn(static_cast<daw::CountIn>(arg)));
    } else if (id == "pegada") {
        set(&Preferences::pickupWait, on);
    } else if (id == "quantiza") {
        set(&Preferences::recordQuantise, recordQuantiseChoices[static_cast<std::size_t>(arg)]);
        backend_.transport().setRecordQuantise(preferences().recordQuantise);
    } else if (id == "segueand") {
        set(&Preferences::followTempo, on);
        backend_.clips().setImportFollowsTempo(on);
    } else if (id == "proxcena") {
        set(&Preferences::advanceScene, on);
        backend_.session().setAdvanceOnLaunch(on);
    } else if (id == "monitor") {
        set(&Preferences::newTrackMonitor, arg);
    } else if (id == "armaum") {
        set(&Preferences::armExclusive, on);
    } else if (id == "soloum") {
        set(&Preferences::soloExclusive, on);
    } else if (id == "fade") {
        set(&Preferences::edgeFade, on);
        backend_.clips().setEdgeFade(on);
    } else if (id == "disparo") {
        host_.report(backend_.session().setQuantisation(static_cast<daw::Quantisation>(arg)));
    } else if (id == "pprojetos" || id == "pbib") {
        const auto member = id == "pbib" ? &Preferences::libraryFolder : &Preferences::projectsFolder;
        chooseFolder(id == "pbib" ? "Pasta da biblioteca" : "Pasta dos projetos",
                     [member](const std::string& folder) {
                         PreferencesStore::instance().update([&](Preferences& p) { p.*member = folder; });
                     });
    } else if (id == "copia") {
        set(&Preferences::autosaveMinutes, autosaveChoices[static_cast<std::size_t>(arg)]);
    } else if (id == "abrir") {
        set(&Preferences::openLastProject, arg == 0);
    } else if (id == "vstpasta") {
        if (row.index < static_cast<int>(facts_.pluginFolders.size())) {
            const auto path = facts_.pluginFolders[static_cast<std::size_t>(row.index)].path;
            store.update([&](Preferences& p) {
                auto folders = splitLines(p.vstFolders);
                std::erase(folders, path);
                p.vstFolders = joinLines(folders);
            });
        }
    } else if (id == "procura") {
        set(&Preferences::scanOnStart, on);
    } else if (id == "escan") {
        if (arg == 0) {
            chooseFolder("Pasta de VST3", [](const std::string& folder) {
                PreferencesStore::instance().update([&](Preferences& p) {
                    auto folders = splitLines(p.vstFolders);
                    if (std::find(folders.begin(), folders.end(), folder) == folders.end()) {
                        folders.push_back(folder);
                    }
                    p.vstFolders = joinLines(folders);
                });
            });
        } else if (arg == 1) {
            startScan();
        } else {
            backend_.plugins().cancelScan();
        }
    } else if (id == "ruim") {
        if (row.index < static_cast<int>(facts_.blocked.size())) {
            backend_.plugins().unblock(pathOf(facts_.blocked[static_cast<std::size_t>(row.index)]));
            startScan();
        }
    } else if (id == "abrejan") {
        set(&Preferences::openPluginWindow, on);
    } else if (id == "varias") {
        set(&Preferences::manyPluginWindows, on);
    } else if (id == "esconde") {
        set(&Preferences::hideOtherPluginWindows, on);
    } else if (id == "bpm") {
        if (const auto tempo = daw::Bpm::from(std::round(facts_.bpm) + arg)) {
            host_.report(backend_.transport().setTempo(*tempo));
        }
    } else if (id == "instalarstems") {
        juce::File::getSpecialLocation(juce::File::currentExecutableFile)
            .getSiblingFile("instalador/PlayRecStems.exe")
            .startAsProcess();
    } else if (id == "modostems") {
        set(&Preferences::stemsMode, arg == 0 ? 4 : 6);
    } else if (id == "ondestems") {
        set(&Preferences::stemsCpu, arg == 1);
    } else if (id == "marca") {
        copyData();
    } else if (id == "veratual") {
        set(&Preferences::checkUpdatesOnStart, on);
    } else if (id == "licencas") {
        facts_.showLicences = !facts_.showLicences;
    } else if (row.type == options::RowType::update) {
        const auto pressed = row.options[static_cast<std::size_t>(arg)];
        const bool window = pressed == "Ver o que muda" || pressed == "Abrir janela" || pressed == "Ver detalhes";
        if (window || pressed == "Instalar e reabrir") {
            host_.showUpdate();
        }
        if (!window) {
            host_.updates().press(pressed);
        }
    }
    reload();
    refresh();
    host_.changed();
}
}  // namespace daw::ui
