#pragma once

#include <functional>
#include <memory>

namespace daw {
// Loop de mensagens do motor. Criar e rodar na thread principal.
class EventLoop {
public:
    EventLoop();
    ~EventLoop();

    void run();
    void post(std::function<void()> task);  // pode ser chamado de outra thread
    void quit();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}  // namespace daw
