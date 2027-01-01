#include "ui/update/Updates.h"

#include "core/UpdateKey.h"

#include <atomic>

namespace daw::ui {
namespace {
using options::UpdateState;

juce::String utf(const std::string& text)
{
    return juce::String::fromUTF8(text.c_str());
}

juce::String utf8(const char* text)
{
    return juce::String::fromUTF8(text);
}
}  // namespace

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

void Updates::set(UpdateState state)
{
    fact_.state = state;
    host_.changed();
}

void Updates::preview(options::UpdateFact fact)
{
    fact_ = std::move(fact);
    host_.changed();
}

void Updates::check(bool manual)
{
    if (worker_ != nullptr && worker_->isThreadRunning()) {
        return;
    }
    // Já baixada (ou marcada para o fechar): não perde o que foi feito.
    if (fact_.state == UpdateState::ready || fact_.state == UpdateState::scheduled) {
        return;
    }
    if (manual) {
        set(UpdateState::checking);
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
                    self->fact_.message = result.error().message;
                    self->set(UpdateState::error);
                }
            } else if (!result.value()) {
                self->set(UpdateState::current);
            } else {
                self->found_ = result.value();
                auto& fact = self->fact_;
                fact.version = self->found_->version;
                fact.sizeMb = static_cast<int>((self->found_->size + 500000) / 1000000);
                fact.notes.clear();
                for (const auto& line : juce::StringArray::fromLines(utf(self->found_->notes))) {
                    const auto text = line.trimCharactersAtStart("-*· ").trim();
                    if (text.isNotEmpty()) {
                        fact.notes.push_back(text.toStdString());
                    }
                }
                self->set(UpdateState::available);
                if (!manual) {
                    self->host_.found();
                }
            }
        });
    });
}

void Updates::press(const std::string& button)
{
    if (button == "Verificar agora" || button == "Tentar de novo") {
        check(true);
    } else if (button == "Agora não") {
        set(UpdateState::later);
    } else if (button == "Ver de novo") {
        set(UpdateState::available);
    } else if (button == "Baixar") {
        download();
    } else if (button == "Cancelar") {
        worker_.reset();
        set(UpdateState::available);
    } else if (button == "Ao fechar o app") {
        set(UpdateState::scheduled);
    } else if (button == "Instalar agora") {
        set(UpdateState::ready);
    } else if (button == "Instalar e reabrir") {
        install(true);
    }
}

void Updates::download()
{
    if (!found_) {
        return;
    }
    const auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                            .getChildFile("PlayRec DAW/atualizacoes");
    worker_.reset();
    folder.deleteRecursively();  // sobras de versões anteriores
    fact_.percent = 0;
    set(UpdateState::downloading);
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
                        if (self != nullptr && self->fact_.state == UpdateState::downloading) {
                            self->fact_.percent = percent;
                            self->host_.changed();
                        }
                    });
                }
            },
            cancel);
        juce::MessageManager::callAsync([self, result] {
            if (self == nullptr || self->fact_.state != UpdateState::downloading) {
                return;
            }
            if (!result.ok()) {
                self->fact_.message = result.error().message;
                self->set(UpdateState::error);
                return;
            }
            self->setup_ = juce::File{juce::String{result.value().wstring().c_str()}};
            self->set(UpdateState::ready);
        });
    });
}

void Updates::install(bool reopen)
{
    // Antes do "salvar?": ele pararia a gravação em curso.
    if (host_.busy()) {
        host_.notice(utf8("Atualização não instalada"), utf8("Pare a reprodução ou a gravação para instalar."), true);
        return;
    }
    const juce::WeakReference<Updates> self{this};
    host_.runIfSaved([self, reopen] {
        if (self == nullptr) {
            return;
        }
        const auto status = self->updater_.launch(
            *self->found_, std::filesystem::path{self->setup_.getFullPathName().toWideCharPointer()},
            reopen ? L"/SILENT /NORESTART /NOCLOSEAPPLICATIONS /REABRIR=1" : L"/SILENT /NORESTART /NOCLOSEAPPLICATIONS");
        if (status.ok()) {
            self->host_.quit();
        } else {
            self->host_.notice(utf8("Atualização não instalada"), utf(status.error().message), true);
        }
    });
}

void Updates::installScheduled()
{
    if (fact_.state != UpdateState::scheduled || !found_) {
        return;
    }
    fact_.state = UpdateState::current;  // uma vez só
    updater_.launch(*found_, std::filesystem::path{setup_.getFullPathName().toWideCharPointer()},
                    L"/SILENT /NORESTART /NOCLOSEAPPLICATIONS");
}
}  // namespace daw::ui
