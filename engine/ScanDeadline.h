#pragma once

#include <chrono>
#include <functional>
#include <future>
#include <thread>

namespace daw {
// Chama onExpired, em outra thread, se o objeto ainda existir quando o prazo vencer.
class ScanDeadline {
public:
    ScanDeadline(std::chrono::seconds limit, std::function<void()> onExpired)
        : watcher_([this, limit, onExpired = std::move(onExpired), done = done_.get_future()] {
              if (done.wait_for(limit) == std::future_status::timeout) {
                  expired_ = true;
                  onExpired();
              }
          })
    {
    }

    ~ScanDeadline() { finish(); }

    // Encerra a vigia e diz se o prazo venceu.
    bool finish()
    {
        if (watcher_.joinable()) {
            done_.set_value();
            watcher_.join();
        }
        return expired_;
    }

private:
    bool expired_ = false;  // lido só depois do join
    std::promise<void> done_;
    std::thread watcher_;  // por último: usa os membros acima
};
}  // namespace daw
