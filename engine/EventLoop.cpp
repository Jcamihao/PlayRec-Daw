#include "engine/EventLoop.h"

#include <juce_events/juce_events.h>

#include <utility>

namespace daw {
struct EventLoop::Impl {
    juce::ScopedJuceInitialiser_GUI juceRuntime;
};

EventLoop::EventLoop() : impl_(std::make_unique<Impl>()) {}

EventLoop::~EventLoop() = default;

void EventLoop::run()
{
    juce::MessageManager::getInstance()->runDispatchLoop();
}

void EventLoop::post(std::function<void()> task)
{
    juce::MessageManager::callAsync(std::move(task));
}

void EventLoop::quit()
{
    juce::MessageManager::getInstance()->stopDispatchLoop();
}
}  // namespace daw
