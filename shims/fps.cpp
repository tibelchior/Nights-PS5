// 60 fps. The game's logic runs at 60 Hz but it updates twice per drawn frame and
// limits itself to 30 fps. As Colon-D's nights-60-fps mod does, the second update is
// skipped and the limiter waits for a 60th of a second (tools/patch_lifted.py flips
// the two branches that depended on the second update). An empty file "fps30" in the
// data folder brings the original behaviour back.
#include <chrono>
#include <cstdio>
#include <thread>

#include "recomp/host.h"
#include "shim.h"
#include "vfs.h"

extern "C" {
int nights_fps60 = 1;
void f_0040B000_orig(X86* c);  // one update of the game
void f_0040B0F0_orig(X86* c);  // the frame limiter

void f_0040B000(X86* c) {
    if (nights_fps60 && rd32(c->esp) == 0x0040A55Eu) {  // the main loop's second call
        c->esp += 4;
        return;
    }
    f_0040B000_orig(c);
}

void f_0040B0F0(X86* c) {
    if (!nights_fps60) {
        f_0040B0F0_orig(c);
        return;
    }
    using clock = std::chrono::steady_clock;
    static clock::time_point next = clock::now();
    next += std::chrono::nanoseconds(1000000000 / 60);
    const auto now = clock::now();
    if (next > now) std::this_thread::sleep_until(next);
    else next = now;  // behind: do not try to catch up
    c->esp += 4;
}
}

namespace shim {
void setup_fps() {
    if (FILE* f = std::fopen((vfs::data_dir() + "/fps30").c_str(), "r")) {
        std::fclose(f);
        nights_fps60 = 0;
    }
    rt::log("fps: %d", nights_fps60 ? 60 : 30);
}
}  // namespace shim
