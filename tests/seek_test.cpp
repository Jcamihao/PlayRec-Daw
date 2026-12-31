#include "core/Seek.h"

#include <cstdio>
#include <cstdlib>

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FALHOU: %s\n", what);
        std::exit(1);
    }
}

int main()
{
    using namespace daw;
    check(snapToGrid(5.4, 1.0, false) == 5.0, "prende ao tempo");
    check(snapToGrid(5.6, 4.0, false) == 4.0, "prende ao compasso");
    check(snapToGrid(5.4, 1.0, true) == 5.4, "Alt/Shift não prende");
    check(snapToGrid(-3.0, 1.0, true) == 0.0, "nunca antes do início");
    check(rulerGrid(20.0) == 1.0 && rulerGrid(4.0) == 4.0, "grade pelo zoom");
    check(secondsAt(8.0, 120.0) == 4.0, "tempos em segundos");
    check(!followScroll(10.0, 0.0, 32.0), "visível não rola");
    check(followScroll(31.0, 0.0, 32.0) == 31.0 - 1.6, "passou de 95%: pagina");
    check(followScroll(2.0, 40.0, 32.0).value_or(-1.0) - 0.4 < 1e-9, "antes da vista: volta");
    check(followScroll(2.0, 40.0, 32.0).value_or(-1.0) - 0.4 > -1e-9, "antes da vista: volta");
    check(followScroll(0.0, 40.0, 32.0) == 0.0, "não passa do início");
    std::puts("ok");
}
