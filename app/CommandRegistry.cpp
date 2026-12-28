#include "app/CommandRegistry.h"

#include "app/ConsoleInput.h"

#include <algorithm>
#include <cctype>
#include <exception>
#include <future>
#include <iostream>
#include <memory>
#include <thread>
#include <utility>

namespace daw {
namespace {
// Separa por espaços; aspas duplas agrupam nomes e caminhos com espaço.
Arguments tokenize(const std::string& line)
{
    Arguments tokens;
    std::string current;
    bool quoted = false;
    bool pending = false;
    for (const char c : line) {
        if (c == '"') {
            quoted = !quoted;
            pending = true;
        } else if (!quoted && std::isspace(static_cast<unsigned char>(c))) {
            if (pending) {
                tokens.push_back(std::exchange(current, {}));
                pending = false;
            }
        } else {
            current += c;
            pending = true;
        }
    }
    if (pending) {
        tokens.push_back(std::move(current));
    }
    return tokens;
}
}  // namespace

void CommandRegistry::add(std::string name, std::string help, CommandHandler handler)
{
    commands_.push_back({std::move(name), std::move(help), std::move(handler)});
}

void CommandRegistry::run(EventLoop& loop)
{
    quitRequested_ = false;
    std::thread reader([this, &loop] {
        std::string line;
        bool quit = false;
        while (!quit && readLine(line)) {
            auto done = std::make_shared<std::promise<bool>>();
            auto finished = done->get_future();
            loop.post([this, line, done] {
                execute(line);
                done->set_value(quitRequested_);
            });
            quit = finished.get();
        }
        loop.post([&loop] { loop.quit(); });
    });
    loop.run();
    reader.join();
}

void CommandRegistry::execute(const std::string& line)
{
    auto arguments = tokenize(line);
    if (arguments.empty()) {
        return;
    }
    const auto name = arguments.front();
    arguments.erase(arguments.begin());

    if (name == "quit") {
        quitRequested_ = true;
        return;
    }
    if (name == "help") {
        printHelp();
        return;
    }
    const auto command = std::find_if(commands_.begin(), commands_.end(),
                                      [&name](const Command& c) { return c.name == name; });
    if (command == commands_.end()) {
        std::cout << "erro: comando desconhecido (help)" << std::endl;
        return;
    }
    try {
        const auto status = command->handler(arguments);
        std::cout << (status.ok() ? "ok" : "erro: " + status.error().message) << std::endl;
    } catch (const std::exception& exception) {
        std::cout << "erro: " << exception.what() << std::endl;
    }
}

void CommandRegistry::printHelp() const
{
    for (const auto& command : commands_) {
        std::cout << command.help << '\n';
    }
    std::cout << "quit" << std::endl;
}
}  // namespace daw
