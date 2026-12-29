// macOS host: SDL3 owns the main thread (events, window), the game runs on its
// own thread. usage: nights <Steam game folder> [folder holding Nights.exe]
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>
#include <string>
#include <unistd.h>
#include <thread>

#include "platform.h"
#include "recomp/host.h"
#include "recomp/modules.h"
#include "vfs.h"

namespace shim {
void post_message(uint32_t hwnd, uint32_t msg, uint32_t wp, uint32_t lp);
uint32_t virtual_key(int scancode);
void setup_config(int width, int height);
void setup_fps();
}
namespace rt {
namespace { std::string g_game_dir; }
std::string game_dir() { return g_game_dir; }
void set_game_dir(const std::string& d) { g_game_dir = d; }
}  // namespace rt

namespace {
// The game handles keys as window messages too.
void forward_key(const SDL_KeyboardEvent& k) {
    const uint32_t vk = shim::virtual_key(k.scancode);
    if (std::getenv("DIRT3_INPUT_TRACE")) rt::log("window: key %s %s vk %u", k.down ? "down" : "up", SDL_GetScancodeName(k.scancode), vk);
    if (!vk) return;
    uint32_t lp = 1;
    if (k.repeat) lp |= 1u << 30;
    if (!k.down) lp |= 3u << 30;
    shim::post_message(0, k.down ? 0x100 /*WM_KEYDOWN*/ : 0x101 /*WM_KEYUP*/, vk, lp);
}
}  // namespace

namespace platform {
namespace {
template <typename F>
void on_main(F&& f) {
    if (SDL_IsMainThread()) { f(); return; }
    SDL_RunOnMainThread([](void* p) { (*static_cast<F*>(p))(); }, &f, true);
}
SDL_Window* sdl(Window w) { return static_cast<SDL_Window*>(w); }
}  // namespace

Window create_window(int width, int height, const char* title) {
    SDL_Window* w = nullptr;
    on_main([&] {
        w = SDL_CreateWindow(title, width, height, SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN);
        if (!w) rt::log("SDL_CreateWindow failed: %s", SDL_GetError());
    });
    return w;
}
void destroy_window(Window w) { on_main([&] { SDL_DestroyWindow(sdl(w)); }); }
void set_window_size(Window w, int width, int height) { on_main([&] { SDL_SetWindowSize(sdl(w), width, height); }); }
void show_window(Window w, bool show) {
    on_main([&] {
        if (!show) { SDL_HideWindow(sdl(w)); return; }
        SDL_ShowWindow(sdl(w));
        SDL_RaiseWindow(sdl(w));  // without keyboard focus the game reads no keys
    });
}
void drawable_size(Window w, int* width, int* height) { on_main([&] { SDL_GetWindowSizeInPixels(sdl(w), width, height); }); }
void set_fullscreen(Window w, bool fullscreen) { on_main([&] { SDL_SetWindowFullscreen(sdl(w), fullscreen); }); }
void display_size(int* width, int* height) { *width = 1920; *height = 1080; }
const std::vector<DisplayMode>& display_modes() {
    static const std::vector<DisplayMode> modes = {
        {640, 480, 60, 1}, {800, 600, 60, 1}, {1024, 768, 60, 1}, {1280, 720, 60, 1}, {1920, 1080, 60, 1}};
    return modes;
}
Renderer renderer() { return Renderer::DX9; }
void gpu_checkpoint() {}
bool prompt_text(const std::string&, const std::string&, const std::string&, std::string&) { return false; }
bool metalfx_supported() { return false; }
bool metalfx_enabled() { return false; }
void set_metalfx_enabled(bool) {}
}  // namespace platform

static std::atomic<bool> g_done{false};
static int g_result = 0;

static void* game_main(void*) {
    rt::install_crash_handler();
    X86* c = rt::create_main_thread();
    const uint32_t entry = rt::g_modules[0].info->entry;
    rt::log("entering guest at 0x%08X", entry);
    g_result = int(rt::invoke(c, entry, {}, true));
    rt::log("guest entry returned %d", g_result);
    g_done = true;
    return nullptr;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: %s <game folder> [exe folder]\n", argv[0]); return 2; }
    rt::set_game_dir(argv[1]);
    setenv("DXVK_WSI_DRIVER", "SDL3", 0);
    if (const char* d = std::getenv("NIGHTS_DATA_DIR")) vfs::set_data_dir(d);
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (std::getenv("NIGHTS_PORT_CONFIG")) { mkdir(vfs::data_dir().c_str(), 0777); shim::setup_config(1920, 1080); }
    shim::setup_fps();
    std::string err;
    if (!rt::mem_init()) return 1;
    if (!rt::load_all(argc > 2 ? argv[2] : argv[1], err)) { std::fprintf(stderr, "error: %s\n", err.c_str()); return 1; }

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 64u << 20);  // guest call depth nests host frames
    pthread_t game;
    pthread_create(&game, &attr, game_main, nullptr);
    // NIGHTS_RUN_SECONDS=<n>: leave after n seconds (unattended boot tests).
    const char* limit = std::getenv("NIGHTS_RUN_SECONDS");
    const Uint64 end = limit ? SDL_GetTicks() + 1000ull * std::strtoul(limit, nullptr, 10) : 0;
    while (!g_done && (!end || SDL_GetTicks() < end)) {
        SDL_Event e;
        if (!SDL_WaitEventTimeout(&e, 10)) continue;
        if (e.type == SDL_EVENT_QUIT) shim::post_message(0, 0x10 /*WM_CLOSE*/, 0, 0);
        if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) forward_key(e.key);
        if (std::getenv("DIRT3_INPUT_TRACE") &&
            (e.type == SDL_EVENT_WINDOW_FOCUS_GAINED || e.type == SDL_EVENT_WINDOW_FOCUS_LOST))
            rt::log("window: keyboard focus %s", e.type == SDL_EVENT_WINDOW_FOCUS_GAINED ? "gained" : "lost");
    }
    std::fflush(nullptr);
    _exit(g_result);
}
