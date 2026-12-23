// test.exe        maths checks + 3 s of live wheel readings (no forces)
// test.exe --ffb  also a gentle 4 s centring force
#include "wheel.h"
#include <cstdio>
#include <cstring>
static int bad = 0;
static void ok(bool c, const char* n) { printf("%s  %s\n", c ? "ok  " : "FAIL", n); if (!c) ++bad; }
static bool near_(float a, float b) { return std::fabs(a - b) < .01f; }
int main(int argc, char** argv) {
    using namespace logic;
    ok(near_(steer(32768, 900, 480, 1), 0), "wheel centred = straight");
    ok(near_(steer(0, 900, 480, 1), -1) && near_(steer(65535, 900, 480, 1), 1), "left is -1, right is +1");
    ok(near_(steer(32768 + 32768 * 240 / 900, 900, 480, 1), .5f), "half of full lock = half steering");
    Pedal p; ok(p.update(0, .03f) == 0 && p.update(32767, .03f) == 0, "untouched pedal ignored");
    p.update(65535, .03f); ok(near_(p.update(0, .03f), 1) && p.update(65000, .03f) == 0, "pedal full and resting");
    ok(antiDead(0, .25f) == 0 && near_(antiDead(.5f, .25f), .625f) && near_(antiDead(-1, .25f), -1), "deadzone skip");
    FfbCfg c;
    ok(force(0, 0, 0, false, 900, 480, c).spring < force(0, 30, 0, false, 900, 480, c).spring, "heavier at speed");
    ok(force(0, 30, 0, true, 900, 480, c).spring == 0, "light in the air");
    ok(force(5, 15, 0, false, 900, 480, c).offset > 0 && force(-5, 15, 0, false, 900, 480, c).offset < 0, "slide pulls into slide");
    c.centering = 1; Force m = force(500, 500, 1, false, 900, 480, c);
    ok(m.spring <= 7000 && m.rumble <= 7000 && std::labs(m.offset) <= 10000, "force cap holds");

    const bool ffb = argc > 1 && !strcmp(argv[1], "--ffb");
    HWND w = CreateWindowW(L"STATIC", L"G29 test", 0, 0, 0, 0, 0, nullptr, nullptr, nullptr, nullptr);
    Wheel g;
    bool o = g.open(w, ffb); ok(o, "G29 opened"); if (!o) { printf("error 0x%08lX\n", g.lastError); return 1; }
    if (ffb) ok(g.ffb, "force effects created");
    int n = 0; for (; n < 30 && g.poll(); ++n) {
        if (n % 10 == 0) printf("wheel %ld gas %ld brake %ld clutch %ld pov %ld\n", g.state.lX, g.state.lY, g.state.lRz, g.state.rglSlider[0], (long)g.state.rgdwPOV[0]);
        Sleep(100);
    }
    ok(n == 30, "live reading");
    if (ffb && g.ffb) { g.apply({ 0, 2500, 2000, 0 }); Sleep(4000); g.apply({}); }
    printf("%d failed\n", bad); return bad != 0;
}
