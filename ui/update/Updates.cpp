#include "ui/update/Updates.h"

#include "core/UpdateKey.h"
#include "ui/theme/Fonts.h"
#include "ui/theme/ThemeStore.h"
#include "ui/widgets/KeyButton.h"

#include <atomic>

namespace daw::ui {
namespace {
constexpr int kPad = 24;
constexpr int kBusyRetryMs = 2000;

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

juce::String utf8(const char* text)
{
    return juce::String::fromUTF8(text);
}
}  // namespace

// "Versão X disponível": novidades, andamento e os dois botões.
class UpdateDialog : public juce::Component {
public:
    UpdateDialog(const juce::String& version, const juce::String& notes)
        : title_(utf8("Versão ") + version + utf8(" disponível")), primary_("Atualizar"), later_("Depois")
    {
        notes_.setMultiLine(true);
        notes_.setReadOnly(true);
        notes_.setCaretVisible(false);
        notes_.setFont(fonts::text(13.0f, 400));
        notes_.setColour(juce::TextEditor::backgroundColourId, token("campo"));
        notes_.setColour(juce::TextEditor::textColourId, token("texto"));
        notes_.setText(notes, false);
        addAndMakeVisible(notes_);
        for (auto* button : {&primary_, &later_}) {
            button->setTextPx(13.0f);
            button->setPadding(16);
            addAndMakeVisible(*button);
        }
        later_.setParts({KeyButton::Part::ofText("Depois")});
        primary_.setRole(KeyButton::Role::solid);
        primary_.onClick = [this] {
            if (onPrimary) {
                const auto action = onPrimary;  // a ação pode trocar o próprio onPrimary
                action();
            }
        };
        later_.onClick = [this] { if (onLater) onLater(); };
        setPrimary("Atualizar agora");
        setSize(460, 320);
    }

    std::function<void()> onPrimary, onLater;

    void setPrimary(const juce::String& text)
    {
        primary_.setParts({KeyButton::Part::ofText(text)});
        primary_.setVisible(text.isNotEmpty());
        resized();
    }

    void setStatus(const juce::String& status)
    {
        status_ = status;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(token("superficie-2"));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(token("borda"));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
        g.setColour(token("texto"));
        g.setFont(fonts::title(20.0f));
        g.drawText(title_, juce::Rectangle<float>{24.0f, 24.0f, 412.0f, 26.0f}, juce::Justification::centredLeft, true);
        g.setColour(token("texto-apoio"));
        g.setFont(fonts::text(13.0f, 400));
        g.drawText(status_, juce::Rectangle<float>{24.0f, 230.0f, 412.0f, 20.0f}, juce::Justification::centredLeft, true);
    }

    void resized() override
    {
        notes_.setBounds(kPad, 62, getWidth() - 2 * kPad, 160);
        const int y = getHeight() - kPad - 36;
        primary_.setBounds(getWidth() - kPad - primary_.preferredWidth(), y, primary_.preferredWidth(), 36);
        const int right = primary_.isVisible() ? primary_.getX() - 8 : getWidth() - kPad;
        later_.setBounds(right - later_.preferredWidth(), y, later_.preferredWidth(), 36);
    }

private:
    juce::String title_, status_;
    juce::TextEditor notes_;
    KeyButton primary_, later_;
};

// Uma tarefa de rede por vez, fora da thread da janela.
class Updates::Worker : public juce::Thread {
public:
    explicit Worker(std::function<void(const std::atomic<bool>&)> job) : juce::Thread("atualizacao"), job_(std::move(job))
    {
        startThread();
    }
    ~Worker() override
    {
        cancel_ = true;
        stopThread(-1);  // os tempos limite da rede são curtos
    }
    void run() override { job_(cancel_); }

private:
    std::function<void(const std::atomic<bool>&)> job_;
    std::atomic<bool> cancel_{false};
};

Updates::Updates(Host host)
    : host_(std::move(host)), updater_({DAW_UPDATE_URL, update::publicKeyHex, DAW_VERSION})
{
}

Updates::~Updates()
{
    masterReference.clear();
    worker_.reset();
}

void Updates::check(bool manual)
{
    if (dialog_ != nullptr && dialog_->getParentComponent() != nullptr) {
        return;
    }
    if (worker_ != nullptr && worker_->isThreadRunning()) {
        return;
    }
    const juce::WeakReference<Updates> self{this};
    worker_ = std::make_unique<Worker>([this, self, manual](const std::atomic<bool>& cancel) {
        const auto result = updater_.check(cancel);
        juce::MessageManager::callAsync([self, manual, result] {
            if (self == nullptr) {
                return;
            }
            if (!result.ok()) {
                if (manual) {
                    self->host_.notice(utf8("Não deu para procurar atualizações"), utf(result.error().message), true);
                }
            } else if (!result.value()) {
                if (manual) {
                    self->host_.notice(utf8("Você já está na versão mais nova"), utf8("Versão ") + DAW_VERSION, false);
                }
            } else {
                self->found_ = result.value();
                self->offer();
            }
        });
    });
}

void Updates::timerCallback()
{
    offer();
}

// Só abre o aviso com o transporte parado e sem outro diálogo; senão tenta de novo depois.
void Updates::offer()
{
    stopTimer();
    if (!found_) {
        return;
    }
    if (host_.busy() || host_.modalOpen()) {
        startTimer(kBusyRetryMs);
        return;
    }
    auto dialog = std::make_unique<UpdateDialog>(utf(found_->version), utf(found_->notes));
    dialog_ = dialog.get();
    dialog->onPrimary = [this] { download(); };
    dialog->onLater = [this] {
        worker_.reset();  // cancela o download em andamento
        host_.close();
    };
    host_.show(std::move(dialog));
}

void Updates::download()
{
    const auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                            .getChildFile("PlayRec DAW/atualizacoes");
    worker_.reset();
    folder.deleteRecursively();  // sobras de versões anteriores
    dialog_->setPrimary({});
    dialog_->setStatus("Baixando...");
    const juce::WeakReference<Updates> self{this};
    const auto manifest = *found_;
    const std::filesystem::path target{folder.getFullPathName().toWideCharPointer()};
    worker_ = std::make_unique<Worker>([this, self, manifest, target](const std::atomic<bool>& cancel) {
        int last = -1;
        const auto result = updater_.download(
            manifest, target,
            [self, &last](std::uint64_t done, std::uint64_t total) {
                const int percent = static_cast<int>(done * 100 / total);
                if (percent != last) {
                    last = percent;
                    juce::MessageManager::callAsync([self, percent] {
                        if (self != nullptr && self->dialog_ != nullptr) {
                            self->dialog_->setStatus("Baixando... " + juce::String{percent} + "%");
                        }
                    });
                }
            },
            cancel);
        juce::MessageManager::callAsync([self, result] {
            if (self == nullptr || self->dialog_ == nullptr || self->dialog_->getParentComponent() == nullptr) {
                return;
            }
            if (!result.ok()) {
                self->dialog_->setStatus(utf(result.error().message));
                self->dialog_->setPrimary("Tentar de novo");
                return;
            }
            const juce::File setup{juce::String{result.value().wstring().c_str()}};
            self->dialog_->setStatus("Baixado e conferido. O app fecha para instalar.");
            self->dialog_->setPrimary("Instalar e reabrir");
            self->dialog_->onPrimary = [target = self.get(), setup] { target->install(setup); };
        });
    });
}

void Updates::install(const juce::File& setup)
{
    // Antes do "salvar?": ele pararia a gravação em curso.
    if (host_.busy()) {
        dialog_->setStatus(utf8("Pare a reprodução ou a gravação para instalar."));
        return;
    }
    const juce::WeakReference<Updates> self{this};
    host_.close();
    host_.runIfSaved([self, setup] {
        if (self == nullptr) {
            return;
        }
        const auto status = self->updater_.launch(*self->found_, std::filesystem::path{setup.getFullPathName().toWideCharPointer()},
                                                  L"/SILENT /NORESTART /NOCLOSEAPPLICATIONS /REABRIR=1");
        if (status.ok()) {
            self->host_.quit();
        } else {
            self->host_.notice(utf8("Atualização não instalada"), utf(status.error().message), true);
        }
    });
}
}  // namespace daw::ui
