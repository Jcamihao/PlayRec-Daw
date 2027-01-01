#include "ui/fx/FxGlue.h"

#include "engine/Backend.h"
#include "ui/fx/AmpModels.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace daw::ui {
namespace {
juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
}  // namespace

FxGlue::FxGlue(Backend& backend, Id effect, const fx::Spec& spec, bool window, bool largeKnobs)
    : backend_(backend), effect_(effect), spec_(spec), window_(window)
{
    setWantsKeyboardFocus(true);
    if (demoSignal) {
        fillDemoSignal();
    }
    for (std::size_t i = 0; i < spec.controls.size(); ++i) {
        auto knob = std::make_unique<FxKnob>(spec.controls[i], largeKnobs);
        knob->onSet = [this, i](double shown, bool continuing) { set(static_cast<int>(i), shown, continuing); };
        knob->onGestureEnd = [this] { changed(); };
        addAndMakeVisible(*knob);
        knobs_.push_back(std::move(knob));
    }
    if (spec.bandButtons || spec.bandFaders) {
        outKnob_ = std::make_unique<FxKnob>(fx::outputControl(), false);
        outKnob_->onSet = [this](double db, bool continuing) {
            const auto status = backend_.effects().setParam(effect_, "out", db, continuing);
            if (!status.ok() && onStatus) {
                onStatus(status);
            }
            repaint();
        };
        outKnob_->onGestureEnd = [this] { changed(); };
        addAndMakeVisible(*outKnob_);
    }
}

void FxGlue::removeFile()
{
    const auto status = backend_.effects().setIr(effect_, {});
    if (status.ok()) {
        refresh();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

void FxGlue::setTrack(const juce::String& label, juce::Colour fill, juce::Colour ink)
{
    trackLabel_ = label;
    trackFill_ = fill;
    trackInk_ = ink;
    repaint();
}

double FxGlue::valueOf(const char* key) const
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        if (std::strcmp(spec_.controls[i].key, key) == 0) {
            return knobs_[i]->value();
        }
    }
    return 0.0;
}

bool FxGlue::refresh()
{
    const auto params = backend_.effects().params(effect_);
    if (!params.ok()) {
        return false;
    }
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        bool found = false;
        for (const auto& info : params.value()) {
            if (info.key == spec_.controls[i].key) {
                knobs_[i]->setValue(fx::fromEngine(spec_.controls[i].map, info.value));
                const auto [low, high] = fx::autoRange(spec_.controls[i], info.autoMin, info.autoMax);
                knobs_[i]->setAutomation(info.automated, low, high);
                found = true;
            }
        }
        if (spec_.kind == EffectKind::delay) {
            knobs_[i]->setDead(!found);  // delay de projeto antigo não tem o filtro
        }
    }
    for (const auto& info : params.value()) {
        if (outKnob_ && info.key == "out") {
            outKnob_->setValue(info.value);
            const auto [low, high] = fx::autoRange(fx::outputControl(), info.autoMin, info.autoMax);
            outKnob_->setAutomation(info.automated, low, high);
        }
        if (info.key == "type") {
            driveType_ = static_cast<int>(info.value + 0.5);
        }
    }
    if (spec_.graph == fx::Graph::file || spec_.graph == fx::Graph::amp) {
        if (const auto ir = backend_.effects().ir(effect_); ir.ok()) {
            irPath_ = ir.value().path;
            irError_ = ir.value().error;
            irDetail_ = ir.value().detail;
            irBrief_ = ir.value().brief;
            // só olha o disco quando o motor não carregou (refresh roda a 30 Hz)
            const bool exists = !ir.value().loaded && juce::File{juce::String::fromUTF8(irPath_.c_str())}.existsAsFile();
            irState_ = fx::irStateOf(irPath_, ir.value().loaded, exists);
            irInfoText_.clear();
            response_.clear();
            if (irState_ == fx::IrState::loaded && spec_.graph == fx::Graph::amp) {
                if (const auto curve = backend_.effects().response(effect_, 48000.0, fx::eqFreqs()); curve.ok()) {
                    response_ = curve.value();
                }
            } else if (irState_ == fx::IrState::loaded) {
                const double rate = ir.value().sampleRate, seconds = ir.value().seconds;
                irInfoText_ = fx::trimZeros(fx::decimal(rate / 1000.0, 1)) + " kHz, " + fx::format(fx::Unit::ms, seconds * 1000.0);
                if (const auto curve = backend_.effects().response(effect_, rate, fx::eqFreqs()); curve.ok()) {
                    response_ = curve.value();
                }
            }
        }
    }
    const bool wasLoading = loading();
    readLoad();
    readExtra();
    showKnobState();
    repaint();
    if (wasLoading && !loading()) {
        changed();  // o caminho novo entrou no projeto (por último: quem ouve relê a tela)
    }
    return true;
}

// Andamento da carga do modelo; ao terminar com erro, o motivo vai para a barra de status.
void FxGlue::readLoad()
{
    if (spec_.graph != fx::Graph::amp) {
        return;
    }
    if (demoLoading) {
        loadPercent_ = 40;
        loadPath_ = irPath_;
        return;
    }
    const auto load = backend_.effects().modelLoad(effect_);
    if (!load.ok()) {
        return;
    }
    const bool was = loading();
    loadPercent_ = load.value().active ? load.value().percent : -1;
    loadPath_ = load.value().path;
    if (was && !loading() && !load.value().error.empty() && onStatus) {
        onStatus(daw::Status{daw::Error{load.value().error}});
    }
}

void FxGlue::cancelLoad()
{
    const auto status = backend_.effects().cancelModelLoad(effect_);
    if (status.ok()) {
        refresh();
    } else if (onStatus) {
        onStatus(status);
    }
}

// Botões apagados com o efeito desligado e no amp sem modelo (o som passa limpo).
void FxGlue::showKnobState()
{
    const bool silent = spec_.graph == fx::Graph::amp && (irState_ != fx::IrState::loaded || loading());
    for (auto& knob : knobs_) {
        knob->setOn(on_ && !silent);
    }
    if (outKnob_) {
        outKnob_->setOn(on_);
    }
}

void FxGlue::timerCallback()
{
    if (!isShowing()) {
        return;
    }
    // ligado/desligado pode vir do undo ou do console
    bool found = false;
    if (const auto tracks = backend_.tracks().list(); tracks.ok()) {
        for (const auto& track : tracks.value()) {
            if (const auto effects = backend_.effects().list(track.id); effects.ok()) {
                for (const auto& info : effects.value()) {
                    if (info.id == effect_) {
                        found = true;
                        on_ = info.enabled;
                    }
                }
            }
        }
    }
    if (!found || !refresh()) {
        if (onClose) {
            onClose();
        }
        return;
    }
    if (const auto meter = backend_.effects().meter(effect_); meter.ok()) {
        // blocos parados = transporte parado: os medidores caem
        const bool live = meter.value().blocks != meter_.blocks;
        meter_ = meter.value();
        if (!live) {
            meter_.inDb = meter_.outDb = -100.0;
            meter_.reductionDb = 0.0;
        }
        history_.push(static_cast<float>(meter_.inDb), static_cast<float>(meter_.outDb));
    }
}

void FxGlue::set(int index, double shown, bool continuing)
{
    const auto& control = spec_.controls[static_cast<std::size_t>(index)];
    const auto params = backend_.effects().params(effect_);
    if (!params.ok()) {
        return;
    }
    for (const auto& info : params.value()) {
        if (info.key == control.key) {
            const double value = std::clamp(fx::toEngine(control.map, shown), info.min, info.max);
            const auto status = backend_.effects().setParam(effect_, control.key, value, continuing);
            if (!status.ok() && onStatus) {
                onStatus(status);
            }
        }
    }
    readExtra();  // a curva e os pontos do EQ acompanham o botão
    repaint();
}

void FxGlue::apply(bool preset)
{
    preset_ = preset;
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        const auto& control = spec_.controls[i];
        const double shown = preset ? control.preset : control.def;
        knobs_[i]->setValue(shown);
        set(static_cast<int>(i), shown, i > 0);
    }
    if (outKnob_) {
        outKnob_->setValue(0.0);
        backend_.effects().setParam(effect_, "out", 0.0, true);
    }
    resetExtra(preset);
    changed();
}

bool FxGlue::matches(bool preset) const
{
    for (std::size_t i = 0; i < spec_.controls.size(); ++i) {
        const auto& control = spec_.controls[i];
        if (std::abs(fx::toNorm(control, knobs_[i]->value()) - fx::toNorm(control, preset ? control.preset : control.def)) >
            0.004) {
            return false;
        }
    }
    if (outKnob_ && std::abs(outKnob_->value()) >= 0.05) {
        return false;
    }
    return true;
}

void FxGlue::changed()
{
    if (onChanged) {
        onChanged();
    }
}

void FxGlue::toggle()
{
    const auto status = backend_.effects().setEnabled(effect_, !on_);
    if (status.ok()) {
        on_ = !on_;
        showKnobState();
        repaint();
        changed();
    } else if (onStatus) {
        onStatus(status);
    }
}

void FxGlue::remove()
{
    const auto status = backend_.effects().remove(effect_);
    if (onStatus) {
        onStatus(status);
    }
    changed();
}

void FxGlue::showPresets()
{
    juce::PopupMenu menu;
    menu.addItem(1, utf8("Padr\xc3\xa3o"));
    menu.addItem(2, utf8(spec_.presetName));
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxGlue>(this)](int id) {
        if (safe != nullptr && id > 0) {
            safe->apply(id == 2);
        }
    });
}

void FxGlue::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem(1, utf8("Voltar ao padr\xc3\xa3o"));
    if (!window_) {
        menu.addItem(2, "Mover para a esquerda");
        menu.addItem(3, "Mover para a direita");
    }
    menu.addItem(4, "Remover efeito");
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxGlue>(this)](int id) {
        if (safe == nullptr) {
            return;
        }
        if (id == 1) {
            safe->apply(false);
        } else if ((id == 2 || id == 3) && safe->onShift) {
            safe->onShift(id == 2 ? -1 : 1);
        } else if (id == 4) {
            safe->remove();
        }
    });
}

juce::File FxGlue::libraryOverride;
bool FxGlue::demoSignal = false;
bool FxGlue::demoLoading = false;

// Palhetadas que decaem, como no desenho; a saída fecha abaixo de -50 dB. O snapshot não toca áudio.
void FxGlue::fillDemoSignal()
{
    constexpr int starts[] = {3, 18, 45, 54, 79};
    for (int i = 0; i < static_cast<int>(fxgraph::History::size); ++i) {
        float db = -56.0f + static_cast<float>(i % 3) * 2.0f;
        for (const int at : starts) {
            if (i >= at) {
                db = std::max(db, -9.0f - static_cast<float>(i - at) * 3.0f);
            }
        }
        history_.push(db, db >= -50.0f ? db : -100.0f);
    }
    meter_.inDb = -9.5;
    meter_.outDb = -9.5;
}

// Pasta de modelos do amp: Documentos/PlayRec DAW/Modelos.
juce::File FxGlue::ampLibrary()
{
    return libraryOverride != juce::File{}
               ? libraryOverride
               : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(nam::kLibraryFolder);
}

// Todos os .nam da biblioteca, na ordem da lista (raiz, depois grupos).
juce::Array<juce::File> FxGlue::libraryModels()
{
    const juce::File library = ampLibrary();
    const auto root = library.getFullPathName().toStdString();
    std::vector<nam::ModelItem> items;
    for (const auto& file : library.findChildFiles(juce::File::findFiles, true, "*.nam")) {
        if (const auto item = nam::makeItem(root, file.getFullPathName().toStdString())) {
            items.push_back(*item);
        }
    }
    juce::Array<juce::File> files;
    for (const auto& item : nam::ordered(items)) {
        files.add(juce::File{juce::String::fromUTF8(item.path.c_str())});
    }
    return files;
}

// Lista das setas e do menu: a biblioteca inteira (sem modelo, ou modelo dentro dela); fora dela, os .nam da pasta do modelo.
juce::Array<juce::File> FxGlue::siblingModels() const
{
    const juce::File current{juce::String::fromUTF8(shownPath().c_str())};
    if (shownPath().empty() || current.isAChildOf(ampLibrary())) {
        return libraryModels();
    }
    juce::Array<juce::File> files;
    if (current.getParentDirectory().isDirectory()) {
        files = current.getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.nam");
        files.sort();
    }
    return files;
}

// Menu dos modelos: com subpastas, cada grupo tem um título; o modelo atual vem marcado.
void FxGlue::showModelMenu(const juce::Array<juce::File>& files)
{
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    const auto root = ampLibrary().getFullPathName().toStdString();
    const auto groupOf = [&root](const juce::File& file) {
        const auto item = nam::makeItem(root, file.getFullPathName().toStdString());
        return item ? item->group : std::string{};
    };
    bool grouped = false;
    for (const auto& file : files) {
        grouped = grouped || !groupOf(file).empty();
    }
    juce::PopupMenu menu;
    std::string shown;
    for (int i = 0; i < files.size(); ++i) {
        const std::string group = groupOf(files[i]);
        if (grouped && group != shown) {
            if (!group.empty()) {
                menu.addSectionHeader(juce::String::fromUTF8(group.c_str()));
            }
            shown = group;
        }
        menu.addItem(i + 1, files[i].getFileName(), true, files[i] == current);
    }
    menu.showMenuAsync({}, [safe = juce::Component::SafePointer<FxGlue>(this), files](int id) {
        if (safe != nullptr && id > 0) {
            safe->setFile(files[id - 1]);
        }
    });
}

void FxGlue::chooseFile()
{
    const juce::File current{juce::String::fromUTF8(irPath_.c_str())};
    const auto start = current.getParentDirectory().isDirectory() ? current.getParentDirectory() : juce::File{};
    const bool amp = spec_.graph == fx::Graph::amp;
    chooser_ = std::make_unique<juce::FileChooser>(utf8(amp ? "Escolher modelo do amp" : "Escolher arquivo do gabinete IR"),
                                                   start, amp ? "*.nam" : "*.wav", true);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<FxGlue>(this)](const juce::FileChooser& chosen) {
                              const auto file = chosen.getResult();
                              if (safe != nullptr && file != juce::File{}) {
                                  safe->setFile(file);
                              }
                          });
}

void FxGlue::setFile(const juce::File& file)
{
    // Arquivo inválido: o motor recusa e o caminho antigo continua; o erro vai para a barra de status.
    // O modelo do amp carrega em segundo plano: changed() sai quando terminar (refresh).
    const bool amp = spec_.graph == fx::Graph::amp;
    const auto path = file.getFullPathName().toStdString();
    const auto status = amp ? backend_.effects().loadModel(effect_, path) : backend_.effects().setIr(effect_, path);
    if (status.ok()) {
        refresh();
        if (!amp) {
            changed();
        }
    } else if (onStatus) {
        onStatus(status);
    }
}

const char* FxGlue::fileExtension() const
{
    return spec_.graph == fx::Graph::amp ? "nam" : (spec_.graph == fx::Graph::file ? "wav" : nullptr);
}

bool FxGlue::isInterestedInFileDrag(const juce::StringArray& files)
{
    const auto* extension = fileExtension();
    return extension != nullptr && std::any_of(files.begin(), files.end(), [extension](const juce::String& name) {
               return juce::File{name}.hasFileExtension(extension);
           });
}

void FxGlue::filesDropped(const juce::StringArray& files, int, int)
{
    for (const auto& name : files) {
        const juce::File file{name};
        if (const auto* extension = fileExtension(); extension != nullptr && file.hasFileExtension(extension)) {
            setFile(file);
            return;
        }
    }
}
}  // namespace daw::ui
