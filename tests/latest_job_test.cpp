// g++ -std=c++20 -Wall -Wextra -Werror -pthread -I. tests/latest_job_test.cpp
#include "core/LatestJob.h"

#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

namespace {
void waitFor(const std::atomic<bool>& flag)
{
    while (!flag) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
}  // namespace

int main()
{
    std::atomic<bool> release{false}, firstDone{false}, secondDone{false}, sawCancel{false};
    {
        daw::LatestJob<int> job;
        assert(!job.active() && !job.take());

        // o primeiro fica preso numa etapa: começar o segundo não pode esperar por ele
        job.start(
            [&](daw::LoadControl& control) {
                waitFor(release);
                sawCancel = control.cancel.load();
                return 1;
            },
            [&] { firstDone = true; });
        assert(job.active() && !job.take());
        job.start(
            [](daw::LoadControl& control) {
                control.percent = 100;
                return 2;
            },
            [&] { secondDone = true; });
        waitFor(secondDone);
        assert(job.percent() == 100);
        const auto result = job.take();
        assert(result && *result == 2);
        assert(!job.active() && !job.take());

        release = true;
        waitFor(firstDone);
        assert(sawCancel);
        assert(!job.take());  // o resultado descartado não volta

        // cancelar não espera e não entrega resultado
        release = false;
        firstDone = false;
        job.start(
            [&](daw::LoadControl&) {
                waitFor(release);
                return 3;
            },
            [&] { firstDone = true; });
        job.cancel();
        assert(!job.active() && !job.take());
        release = true;
    }
    assert(firstDone);  // o destrutor esperou a thread cancelada

    std::cout << "latest_job_test ok\n";
    return 0;
}
