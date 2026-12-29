// PS5 entry point. An installed title sees its own folder as /app0: the player's
// Steam "NiGHTS into Dreams" folder is copied into it, and log, saves and settings
// go to /app0/data. SDL's dummy video driver stands for the display (ps5_vulkan.cpp
// presents); the pad and sound are the console's own (ps5_console.cpp).
#include <SDL3/SDL.h>

#include <dirent.h>
#include <pthread.h>
#include <sys/stat.h>
#include <unistd.h>

#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "platform.h"
#include "ps5_console.h"
#include "recomp/host.h"
#include "recomp/modules.h"
#include "vfs.h"

namespace shim {
void post_message(uint32_t hwnd, uint32_t msg, uint32_t wp, uint32_t lp);
void setup_config(int width, int height);
void setup_fps();
}
namespace rt {
namespace { std::string g_game_dir; }
std::string game_dir() { return g_game_dir; }
void set_game_dir(const std::string& d) { g_game_dir = d; }
}  // namespace rt

namespace platform {
namespace {
// SDL's window calls belong to the main thread, which pumps events.
template <typename F>
void on_main(F&& f) {
    if (SDL_IsMainThread()) { f(); return; }
    SDL_RunOnMainThread([](void* p) { (*static_cast<F*>(p))(); }, &f, true);
}
}  // namespace
// One window, standing for the display.
Window create_window(int width, int height, const char* title) {
    static SDL_Window* w = nullptr;
    on_main([&] {
        if (!w) w = SDL_CreateWindow(title, width, height, 0);
        if (!w) rt::log("SDL_CreateWindow failed: %s", SDL_GetError());
    });
    return w;
}
void destroy_window(Window) {}
void set_window_size(Window w, int width, int height) { on_main([&] { SDL_SetWindowSize(static_cast<SDL_Window*>(w), width, height); }); }
void show_window(Window w, bool show) {
    on_main([&] {
        if (show) SDL_ShowWindow(static_cast<SDL_Window*>(w));
    });
}
void drawable_size(Window w, int* width, int* height) {
    on_main([&] { SDL_GetWindowSizeInPixels(static_cast<SDL_Window*>(w), width, height); });
}
void set_fullscreen(Window, bool) {}
void display_size(int* width, int* height) { *width = 3840; *height = 2160; }
const std::vector<DisplayMode>& display_modes() {
    static const std::vector<DisplayMode> modes = {
        {640, 480, 60, 1},    {800, 600, 60, 1},    {1024, 768, 60, 1},  {1280, 720, 60, 1},
        {1920, 1080, 60, 1},  {2560, 1440, 60, 1},  {3840, 2160, 60, 1}};
    return modes;
}
Renderer renderer() { return Renderer::DX9; }
void gpu_checkpoint() {}
bool prompt_text(const std::string&, const std::string&, const std::string&, std::string&) { return false; }
bool metalfx_supported() { return false; }
bool metalfx_enabled() { return false; }
void set_metalfx_enabled(bool) {}
}  // namespace platform

// DXVK (the console build) asks these; its statistics and the keyboard are not used here.
extern "C" bool dirt3_ps5_hud_enabled() { return false; }
extern "C" bool dirt3_ps5_keyboard_active() { return ps5::keyboard_active(); }
extern "C" int dirt3_ps5_keyboard_state(char* out, int capacity, int* row, int* col) {
    return ps5::keyboard_state(out, capacity, row, col);
}

namespace {

// boot.txt in the data folder: how far the start got, readable even when the log is empty.
std::string g_data = "/app0/data";
void mark(const std::string& what) {
    static bool fresh = true;
    if (FILE* f = std::fopen((g_data + "/boot.txt").c_str(), fresh ? "w" : "a")) {
        std::fprintf(f, "%s\n", what.c_str());
        std::fclose(f);
        fresh = false;
    }
}

bool has_exe(const std::string& dir) {
    DIR* d = opendir(dir.c_str());
    if (!d) return false;
    bool found = false;
    while (dirent* e = readdir(d)) {
        std::string n = e->d_name;
        for (char& c : n) c = char(std::tolower((unsigned char)c));
        found = found || n == "nights.exe";
    }
    closedir(d);
    return found;
}
// The folder itself, or one level down (any name).
std::string find_game(const std::string& root) {
    if (has_exe(root)) return root;
    std::string found;
    if (DIR* d = opendir(root.c_str())) {
        while (dirent* e = readdir(d)) {
            if (e->d_name[0] == '.') continue;
            const std::string sub = root + "/" + e->d_name;
            if (found.empty() && has_exe(sub)) found = sub;
        }
        closedir(d);
    }
    return found;
}

std::atomic<bool> g_done{false};

void* game_main(void*) {
    rt::install_crash_handler();
    X86* c = rt::create_main_thread();
    const uint32_t entry = rt::g_modules[0].info->entry;
    rt::log("entering guest at 0x%08X", entry);
    const int r = int(rt::invoke(c, entry, {}, true));
    rt::log("guest entry returned %d", r);
    ps5::quit(r);
}

}  // namespace

int main(int, char**) {
    mkdir(g_data.c_str(), 0777);
    mark("main");
    // stderr carries the whole log; line buffered so a crash keeps what came before.
    std::rename((g_data + "/nights.log").c_str(), (g_data + "/nights.prev.log").c_str());
    if (std::freopen((g_data + "/nights.log").c_str(), "w", stderr)) std::setvbuf(stderr, nullptr, _IOLBF, 0);

    std::string dir;
    for (const char* root : {"/app0", "/data/homebrew/PPSA99821", "/data/nights"})
        if (dir.empty()) dir = find_game(root);
    if (dir.empty()) {
        mark("game folder not found: copy your Steam \"NiGHTS Into Dreams\" folder into /data/homebrew/PPSA99821");
        sleep(2);
        return 2;
    }
    mark("game folder " + dir);
    rt::set_game_dir(dir);
    vfs::set_data_dir(g_data);
    // The game renders at 4K; <data>/output can name 1080 or 1440 instead (ps5_vulkan.cpp
    // picks the display mode from the same file).
    unsigned height = 2160;
    if (FILE* f = std::fopen((g_data + "/output").c_str(), "r")) {
        unsigned v = 0;
        if (std::fscanf(f, "%u", &v) == 1 && (v == 1080 || v == 1440)) height = v;
        std::fclose(f);
    }
    shim::setup_config(int(height * 16 / 9), int(height));  // data/UserConfig.cfg and Keyboard.cfg
    shim::setup_fps();
    // <data>/env.txt: KEY=VALUE lines (debug switches).
    if (FILE* f = std::fopen((g_data + "/env.txt").c_str(), "r")) {
        char line[1024];
        while (std::fgets(line, sizeof line, f)) {
            std::string l = line;
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r' || l.back() == ' ')) l.pop_back();
            const size_t eq = l.find('=');
            if (!l.empty() && l[0] != '#' && eq != std::string::npos) setenv(l.substr(0, eq).c_str(), l.substr(eq + 1).c_str(), 1);
        }
        std::fclose(f);
    }
    setenv("DXVK_WSI_DRIVER", "SDL3", 0);
    setenv("DXVK_SHADER_CACHE_PATH", g_data.c_str(), 0);
    setenv("DXVK_SHADER_CACHE_NAME", "nights", 0);
    // Hints, not environment variables: SDL in a title does not see setenv.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) { mark(std::string("SDL_Init: ") + SDL_GetError()); return 1; }
    mark("SDL started");
    if (!rt::mem_init()) { mark("mem_init failed"); return 1; }
    std::string err;
    if (!rt::load_all(dir, err)) { rt::log("error: %s", err.c_str()); mark("load failed: " + err); sleep(2); return 1; }
    mark("image loaded");
    (void)chdir(dir.c_str());

    pthread_attr_t attr;
    pthread_attr_init(&attr);
    rt::set_host_stack(&attr, 64u << 20);  // direct memory in a title (runtime/src/thread.cpp)
    ps5::hide_splash();  // or the launch background stays over the game's frames
    pthread_t game;
    if (const int rc = pthread_create(&game, &attr, game_main, nullptr)) { mark("game thread failed " + std::to_string(rc)); return 1; }
    mark("game thread started");
    while (!g_done) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 10) && e.type == SDL_EVENT_QUIT) shim::post_message(0, 0x10 /*WM_CLOSE*/, 0, 0);
    }
    ps5::quit(0);
}
