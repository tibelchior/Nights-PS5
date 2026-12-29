// Offline replacement for steam_api.dll and SteamMetricsSDK.dll. The PS5 has no
// Steam client, so the game is told that it started and that the player owns it
// (ISteamApps::BIsSubscribed). The port is for people who bought the game on Steam.
//
// Interface methods are thiscall (callee pops). Slots come from the call sites in
// Nights.exe; an unlisted slot returns 0 and pops nothing. UserStats and Friends
// are NULL (the game checks), so achievements and leaderboards are off.
#include "../shim.h"

using namespace shim;

namespace {

constexpr uint32_t kSlots = 512;

// Stand-in method bodies, one per argument-byte count the game uses. A guest
// vtable entry must be a guest-callable address, which resolve_export gives.
uint32_t method_addr(const char* name) { return resolve_export("steam_api.dll", name, 0); }

struct SlotDef {
    uint32_t slot;
    const char* method;  // shim registered below
};

uint32_t make_object(std::initializer_list<SlotDef> slots) {
    const uint32_t dflt = method_addr("OfflineMethod0");
    const uint32_t vtbl = rt::heap_alloc(4 * kSlots, true);
    for (uint32_t i = 0; i < kSlots; ++i) wr32(vtbl + 4 * i, dflt);
    for (const SlotDef& s : slots) wr32(vtbl + 4 * s.slot, method_addr(s.method));
    const uint32_t obj = rt::heap_alloc(16, true);
    wr32(obj, vtbl);
    return obj;
}

uint32_t g_apps = 0, g_user = 0, g_utils = 0, g_metrics = 0;

}  // namespace

SHIM_DEFINE(imp_steam_api_OfflineMethod0, steam_api, "OfflineMethod0", 0, 0) { return 0; }
SHIM_DEFINE(imp_steam_api_OfflineMethod4, steam_api, "OfflineMethod4", 0, 4) { return 0; }
SHIM_DEFINE(imp_steam_api_OfflineTrue, steam_api, "OfflineTrue", 0, 0) { return 1; }
// ISteamUser::GetSteamID(CSteamID* out), as MSVC compiles it.
SHIM_DEFINE(imp_steam_api_OfflineGetSteamID, steam_api, "OfflineGetSteamID", 0, 4) {
    if (a[0]) {
        wr32(a[0], 1);
        wr32(a[0] + 4, 0x01100001);
    }
    return a[0];
}

CDECL(steam_api, SteamAPI_Init) { return 1; }
CDECL(steam_api, SteamAPI_Shutdown) { return 0; }
CDECL(steam_api, SteamAPI_RunCallbacks) { return 0; }
CDECL(steam_api, SteamAPI_RegisterCallback) { return 0; }
CDECL(steam_api, SteamAPI_UnregisterCallback) { return 0; }
CDECL(steam_api, SteamAPI_RegisterCallResult) { return 0; }
CDECL(steam_api, SteamAPI_UnregisterCallResult) { return 0; }
CDECL(steam_api, SteamApps) {
    if (!g_apps) g_apps = make_object({{0, "OfflineTrue"}});  // BIsSubscribed
    return g_apps;
}
CDECL(steam_api, SteamUser) {
    // 1 BLoggedOn() -> false, 2 GetSteamID(out)
    if (!g_user) g_user = make_object({{2, "OfflineGetSteamID"}});
    return g_user;
}
CDECL(steam_api, SteamUtils) {
    // 9 GetAppID(), 10 SetOverlayNotificationPosition(pos)
    if (!g_utils) g_utils = make_object({{10, "OfflineMethod4"}});
    return g_utils;
}
CDECL(steam_api, SteamFriends) { return 0; }
CDECL(steam_api, SteamUserStats) { return 0; }

// Usage analytics: accepted and dropped.
SHIM_DEFINE(imp_steammetricssdk__GetInstance_MetricsAgent_SteamMetricsSDK__SAPAV12_XZ, steammetricssdk,
            "?GetInstance@MetricsAgent@SteamMetricsSDK@@SAPAV12@XZ", 0, 0) {
    if (!g_metrics) g_metrics = rt::heap_alloc(64, true);
    return g_metrics;
}
SHIM_DEFINE(imp_steammetricssdk__Initialize_MetricsAgent_SteamMetricsSDK__QAEXPBDH0_Z, steammetricssdk,
            "?Initialize@MetricsAgent@SteamMetricsSDK@@QAEXPBDH0@Z", 0, 12) { return 0; }
SHIM_DEFINE(imp_steammetricssdk__LogEvent_MetricsAgent_SteamMetricsSDK__QAEXPBD00_Z, steammetricssdk,
            "?LogEvent@MetricsAgent@SteamMetricsSDK@@QAEXPBD00@Z", 0, 12) { return 0; }
SHIM_DEFINE(imp_steammetricssdk__CleanInstance_MetricsAgent_SteamMetricsSDK__SAXXZ, steammetricssdk,
            "?CleanInstance@MetricsAgent@SteamMetricsSDK@@SAXXZ", 0, 0) { return 0; }
