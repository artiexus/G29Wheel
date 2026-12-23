// G29Wheel: Logitech G29 support for GTA V Enhanced story mode. Needs ScriptHookV.
#include "wheel.h"
#include "main.h"
#include "natives.h"
#include "enums.h"
#include <cstdarg>
#include <cstdio>
#include <string>

static HMODULE g_mod;
static std::wstring sibling(const wchar_t* ext) {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(g_mod, p, MAX_PATH);
    std::wstring s = p; return s.substr(0, s.find_last_of(L'.')) + ext;
}
static void logf(const char* fmt, ...) {
    static bool first = true;
    FILE* f = nullptr; _wfopen_s(&f, sibling(L".log").c_str(), first ? L"w" : L"a"); first = false;
    if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}

struct Config {
    float lockByClass[23];
    float range, lock, gamma, pedalDead, pedalAdz, steerAdz;
    bool ffb; logic::FfbCfg f; int button[25]; int pov[4];
};
static float num(const wchar_t* sec, const wchar_t* key, float def, float lo, float hi) {
    wchar_t b[64]; GetPrivateProfileStringW(sec, key, L"", b, 64, sibling(L".ini").c_str());
    wchar_t* end; float v = wcstof(b, &end);
    return end == b || !std::isfinite(v) ? def : logic::clampf(v, lo, hi);
}
static Config load() {
    Config c{};
    c.range = num(L"Steering", L"WheelRange", 900, 90, 1080);
    c.lock = num(L"Steering", L"FullLockAt", 480, 90, 1080);
    // Vehicle classes as numbered by the game, grouped into the names used in the ini.
    static const wchar_t* group[23] = { L"Cars", L"Cars", L"SUVs", L"Cars", L"Muscle", L"Classics", L"Sports", L"Super",
        L"Motorcycles", L"OffRoad", L"Trucks", L"Trucks", L"Vans", nullptr, nullptr, nullptr, nullptr, L"Trucks",
        L"Emergency", L"Trucks", L"Trucks", nullptr, L"Super" };
    for (int i = 0; i < 23; ++i) c.lockByClass[i] = group[i] ? num(L"FullLockByType", group[i], c.lock, 90, 1080) : c.lock;
    c.gamma = num(L"Steering", L"Curve", 1, .3f, 3);
    c.steerAdz = num(L"Steering", L"SkipGameDeadzone", 0, 0, .4f);
    c.pedalDead = num(L"Pedals", L"Deadzone", .03f, 0, .3f);
    c.pedalAdz = num(L"Pedals", L"SkipGameDeadzone", .25f, 0, .4f);
    c.ffb = num(L"ForceFeedback", L"Enabled", 1, 0, 1) != 0;
    c.f.centering = num(L"ForceFeedback", L"Centering", c.f.centering, 0, 1);
    c.f.slip = num(L"ForceFeedback", L"Slides", c.f.slip, 0, 2);
    c.f.damping = num(L"ForceFeedback", L"Damping", c.f.damping, 0, 1);
    c.f.rumble = num(L"ForceFeedback", L"Impacts", c.f.rumble, 0, 1);
    c.f.maxForce = num(L"ForceFeedback", L"MaxForce", c.f.maxForce, 0, 1);
    for (int i = 0; i < 25; ++i) c.button[i] = (int)num(L"Buttons", (L"Button" + std::to_wstring(i)).c_str(), -1, -1, 360);
    const wchar_t* d[] = { L"DpadUp", L"DpadRight", L"DpadDown", L"DpadLeft" };
    for (int i = 0; i < 4; ++i) c.pov[i] = (int)num(L"Buttons", d[i], -1, -1, 360);
    return c;
}

static ULONGLONG iniTime() {
    WIN32_FILE_ATTRIBUTE_DATA d{};
    if (!GetFileAttributesExW(sibling(L".ini").c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
}

static HWND gameWindow() {
    HWND out = nullptr;
    EnumWindows([](HWND w, LPARAM p) -> BOOL {
        DWORD pid; GetWindowThreadProcessId(w, &pid);
        if (pid == GetCurrentProcessId() && IsWindowVisible(w) && !GetWindow(w, GW_OWNER)) { *(HWND*)p = w; return FALSE; }
        return TRUE;
    }, (LPARAM)&out);
    return out;
}
static bool focused() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }

static void press(int control, float v = 1.f) { if (control >= 0) CONTROLS::_SET_CONTROL_NORMAL(0, control, v); }

static void ScriptMain() {
    static Wheel wheel;            // static: this script may be stopped without unwinding
    Config cfg = load();
    logic::Pedal gas, brake;
    ULONGLONG retry = 0, sent = 0, checked = 0, ini = iniTime();
    float lock = cfg.lock;
    float pvx = 0, pvy = 0, pvz = 0, jolt = 0;
    int lastVeh = 0; HRESULT told = S_OK;
    logf("G29Wheel started, game version id %d", (int)getGameVersion());

    for (;; WAIT(0)) {
        const ULONGLONG now = GetTickCount64();
        if (now - checked > 1000) {            // pick up ini changes while playing
            checked = now;
            const ULONGLONG t = iniTime();
            if (t && t != ini) { ini = t; cfg = load(); lastVeh = 0; logf("Settings reloaded"); }
        }
        if (!wheel.connected()) {
            if (now < retry) continue;
            retry = now + 3000;
            HWND w = gameWindow();
            if (!w) continue;
            if (!wheel.open(w, cfg.ffb)) {
                if (wheel.lastError != told) logf("Wheel not available (0x%08lX), retrying", told = wheel.lastError);
                continue;
            }
            gas = {}; brake = {}; told = S_OK;
            logf("G29 connected, force feedback %s (0x%08lX)", wheel.ffb ? "on" : "off", wheel.lastError);
        }
        if (!wheel.poll()) continue;
        const DIJOYSTATE2& s = wheel.state;
        const float g = gas.update(s.lY, cfg.pedalDead), b = brake.update(s.lRz, cfg.pedalDead);

        const Ped me = PLAYER::PLAYER_PED_ID();
        bool active = focused() && !UI::IS_PAUSE_MENU_ACTIVE() && PLAYER::IS_PLAYER_CONTROL_ON(PLAYER::PLAYER_ID());
        Vehicle veh = 0;
        if (active && PED::IS_PED_IN_ANY_VEHICLE(me, FALSE)) {
            veh = PED::GET_VEHICLE_PED_IS_IN(me, FALSE);
            const Hash m = ENTITY::GET_ENTITY_MODEL(veh);
            const bool ground = VEHICLE::IS_THIS_MODEL_A_CAR(m) || VEHICLE::IS_THIS_MODEL_A_BIKE(m) || VEHICLE::IS_THIS_MODEL_A_QUADBIKE(m);
            if (!ground || VEHICLE::GET_PED_IN_VEHICLE_SEAT(veh, -1) != me) active = false;
        }
        if (!active || !veh) {
            wheel.apply({}); lastVeh = 0; jolt = 0;
            if (active && (s.rgbButtons[3] & 0x80)) press(ControlEnter);   // Triangle on foot: get in
            continue;
        }

        if (veh != lastVeh) {
            const int cls = VEHICLE::GET_VEHICLE_CLASS(veh);
            lock = cls >= 0 && cls < 23 ? cfg.lockByClass[cls] : cfg.lock;
        }
        press(ControlVehicleMoveLeftRight, logic::antiDead(logic::steer(s.lX, cfg.range, lock, cfg.gamma), cfg.steerAdz));
        if (g > 0) press(ControlVehicleAccelerate, logic::antiDead(g, cfg.pedalAdz));
        if (b > 0) press(ControlVehicleBrake, logic::antiDead(b, cfg.pedalAdz));
        for (int i = 0; i < 25; ++i) if (s.rgbButtons[i] & 0x80) press(cfg.button[i]);
        if (LOWORD(s.rgdwPOV[0]) != 0xFFFF) press(cfg.pov[((s.rgdwPOV[0] + 4500) / 9000) % 4]);

        const Vector3 v = ENTITY::GET_ENTITY_SPEED_VECTOR(veh, TRUE);
        if (veh == lastVeh) {
            const float d = std::sqrt((v.x - pvx) * (v.x - pvx) + (v.y - pvy) * (v.y - pvy) + (v.z - pvz) * (v.z - pvz));
            jolt = (std::max)(jolt, logic::clampf((d - 1.f) / 6.f, 0.f, 1.f));  // sudden speed change = hit
        }
        lastVeh = veh; pvx = v.x; pvy = v.y; pvz = v.z;
        if (now - sent >= 15) {
            sent = now;
            wheel.apply(logic::force(v.x, v.y, jolt, ENTITY::IS_ENTITY_IN_AIR(veh) != 0, cfg.range, lock, cfg.f));
            jolt = jolt < .02f ? 0.f : jolt * .85f;
        }
    }
}

BOOL APIENTRY DllMain(HMODULE h, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_mod = h; scriptRegister(h, ScriptMain); }
    else if (reason == DLL_PROCESS_DETACH) scriptUnregister(h);
    return TRUE;
}
