// g++ -std=c++20 -Wall -Wextra -Werror -I. tests/wave_map_test.cpp
#include "core/WaveMap.h"

#include <cstdio>

using namespace daw;

namespace {
int failures = 0;
void check(std::pair<double, double> got, double from, double to, const char* what)
{
    const bool ok = std::fabs(got.first - from) < 1e-9 && std::fabs(got.second - to) < 1e-9;
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += ok ? 0 : 1;
}
}  // namespace

int main()
{
    check(sourceSpan({10.0}, 2.0, 3.0), 2.0, 3.0, "clipe simples");
    check(sourceSpan({10.0, 5.0}, 2.0, 3.0), 7.0, 8.0, "com offset (dividido ou take)");
    check(sourceSpan({10.0, 1.0, 2.0}, 2.0, 3.0), 6.0, 8.0, "esticado: velocidade 2");
    check(sourceSpan({10.0, 0.0, 1.0, 1.0, 4.0}, 5.0, 6.0), 2.0, 3.0, "segunda volta do loop");
    check(sourceSpan({10.0, 0.0, 1.0, 1.0, 4.0}, 3.5, 4.5), 1.0, 5.0, "coluna que atravessa a volta");
    return failures == 0 ? 0 : 1;
}
