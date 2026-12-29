#pragma once

#include "core/Status.h"
#include "engine/EventLoop.h"

#include <functional>
#include <string>
#include <vector>

namespace daw {
using Arguments = std::vector<std::string>;
using CommandHandler = std::function<Status(const Arguments&)>;

// Comandos de console: lê linhas em outra thread e executa no loop de mensagens.
class CommandRegistry {
public:
    void add(std::string name, std::string help, CommandHandler handler);
    void run(EventLoop& loop);  // volta após requestQuit() ou fim da entrada
    void requestQuit() { quitRequested_ = true; }

private:
    struct Command {
        std::string name;
        std::string help;
        CommandHandler handler;
    };

    void execute(const std::string& line);
    void printHelp() const;

    std::vector<Command> commands_;
    bool quitRequested_ = false;
};
}  // namespace daw
