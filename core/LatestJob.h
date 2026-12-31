#pragma once

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

namespace daw {
// Acompanha um trabalho feito em outra thread: andamento de 0 a 100 e pedido de desistência.
struct LoadControl {
    std::atomic<int> percent{0};
    std::atomic<bool> cancel{false};
};

// Trabalho em segundo plano em que só o último pedido vale. Começar outro ou cancelar não espera o anterior:
// a thread velha termina sozinha e o resultado dela é descartado. Só o destrutor espera todas.
// Os métodos são de uma única thread (a de mensagens); Result precisa ter construtor padrão.
template <class Result>
class LatestJob {
public:
    LatestJob() = default;
    LatestJob(const LatestJob&) = delete;
    LatestJob& operator=(const LatestJob&) = delete;
    ~LatestJob() { shutdown(); }

    // work roda na outra thread; finished é chamado por ela quando o resultado já pode ser retirado com take().
    void start(std::function<Result(LoadControl&)> work, std::function<void()> finished)
    {
        cancel();
        current_ = std::make_unique<Job>();
        current_->thread = std::thread([job = current_.get(), work = std::move(work), finished = std::move(finished)] {
            job->result = work(job->control);
            job->done = true;
            finished();
        });
    }

    void cancel()
    {
        if (current_ != nullptr) {
            current_->control.cancel = true;
            retired_.push_back(std::move(current_));
        }
        reap();
    }

    // O resultado do último pedido, uma vez, quando ele terminou.
    std::optional<Result> take()
    {
        reap();
        if (current_ == nullptr || !current_->done) {
            return std::nullopt;
        }
        current_->thread.join();
        std::optional<Result> result{std::move(current_->result)};
        current_.reset();
        return result;
    }

    bool active() const { return current_ != nullptr; }
    int percent() const { return current_ != nullptr ? current_->control.percent.load() : 0; }

    // Cancela e espera todas as threads.
    void shutdown()
    {
        cancel();
        for (auto& job : retired_) {
            job->thread.join();
        }
        retired_.clear();
    }

private:
    struct Job {
        std::thread thread;
        LoadControl control;
        std::atomic<bool> done{false};
        Result result{};
    };

    // Junta as threads velhas que já terminaram, sem esperar as outras.
    void reap()
    {
        std::erase_if(retired_, [](const std::unique_ptr<Job>& job) {
            if (!job->done) {
                return false;
            }
            job->thread.join();
            return true;
        });
    }

    std::unique_ptr<Job> current_;
    std::vector<std::unique_ptr<Job>> retired_;
};
}  // namespace daw
