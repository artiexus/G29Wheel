// Logitech G29 through DirectInput. Forces use the driver's own spring and damper effects:
// they always pull towards a position, so a wrong sign can never make the wheel run away.
#pragma once
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include "logic.h"

class Wheel {
public:
    DIJOYSTATE2 state{};
    HRESULT lastError = S_OK;
    bool ffb = false;

    ~Wheel() { close(); if (di) di->Release(); }
    bool connected() const { return dev != nullptr; }

    bool open(HWND wnd, bool wantFfb) {
        close();
        if (!di) {
            // Always the real system DLL: mod loaders often put a fake dinput8.dll in the game folder.
            HMODULE m = LoadLibraryExW(L"dinput8.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            using Fn = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
            Fn create = m ? (Fn)GetProcAddress(m, "DirectInput8Create") : nullptr;
            if (!create) return fail(E_NOINTERFACE);
            if (FAILED(lastError = create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION, IID_IDirectInput8W, (void**)&di, nullptr))) return false;
        }
        GUID id{};
        di->EnumDevices(DI8DEVCLASS_GAMECTRL, found, &id, DIEDFL_ATTACHEDONLY);
        if (id == GUID{}) return fail(DIERR_DEVICENOTREG);
        if (FAILED(lastError = di->CreateDevice(id, &dev, nullptr))) return false;
        dev->SetDataFormat(&c_dfDIJoystick2);
        lastError = dev->SetCooperativeLevel(wnd, DISCL_BACKGROUND | (wantFfb ? DISCL_EXCLUSIVE : DISCL_NONEXCLUSIVE));
        if (FAILED(lastError)) return fail(lastError);
        DIPROPRANGE r{}; r.diph = { sizeof r, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }; r.lMin = 0; r.lMax = 65535;
        dev->SetProperty(DIPROP_RANGE, &r.diph);
        if (wantFfb) {
            DIPROPDWORD ac{}; ac.diph = { sizeof ac, sizeof(DIPROPHEADER), 0, DIPH_DEVICE }; ac.dwData = DIPROPAUTOCENTER_OFF;
            dev->SetProperty(DIPROP_AUTOCENTER, &ac.diph);
        }
        if (FAILED(lastError = dev->Acquire())) return fail(lastError);
        if (wantFfb) ffb = makeEffects();
        return true;
    }

    bool poll() {
        if (!dev) return false;
        dev->Poll();
        HRESULT hr = dev->GetDeviceState(sizeof state, &state);
        if (hr == DIERR_INPUTLOST || hr == DIERR_NOTACQUIRED) {
            if (SUCCEEDED(dev->Acquire())) { startEffects(); last = {}; hr = dev->GetDeviceState(sizeof state, &state); }
        }
        if (FAILED(hr)) { close(); lastError = hr; return false; }
        return true;
    }

    void apply(const logic::Force& f) {
        if (!ffb) return;
        if (f.offset != last.offset || f.spring != last.spring) condition(spring, f.offset, f.spring);
        if (f.damper != last.damper) condition(damper, 0, f.damper);
        if (f.rumble != last.rumble) {
            DIPERIODIC p{ DWORD(f.rumble), 0, 0, 50000 };
            DIEFFECT e{ sizeof e }; e.cbTypeSpecificParams = sizeof p; e.lpvTypeSpecificParams = &p;
            sine->SetParameters(&e, DIEP_TYPESPECIFICPARAMS);
        }
        last = f;
    }

    void close() {
        for (auto** e : { &spring, &damper, &sine }) if (*e) { (*e)->Stop(); (*e)->Release(); *e = nullptr; }
        if (dev) { dev->Unacquire(); dev->Release(); dev = nullptr; }
        ffb = false; last = {};
    }

private:
    IDirectInput8W* di = nullptr;
    IDirectInputDevice8W* dev = nullptr;
    IDirectInputEffect *spring = nullptr, *damper = nullptr, *sine = nullptr;
    logic::Force last{};

    bool fail(HRESULT hr) { close(); lastError = hr; return false; }

    static BOOL CALLBACK found(LPCDIDEVICEINSTANCEW d, LPVOID out) {
        if (d->guidProduct.Data1 != 0xC24F046D) return DIENUM_CONTINUE;   // product C24F, vendor 046D
        *(GUID*)out = d->guidInstance;
        return DIENUM_STOP;
    }
    static DICONDITION cond(long offset, long k) { return { offset, k, k, 10000, 10000, 0 }; }
    static void condition(IDirectInputEffect* e, long offset, long k) {
        DICONDITION c = cond(offset, k);
        DIEFFECT p{ sizeof p }; p.cbTypeSpecificParams = sizeof c; p.lpvTypeSpecificParams = &c;
        e->SetParameters(&p, DIEP_TYPESPECIFICPARAMS);
    }
    bool make(REFGUID type, void* params, DWORD size, IDirectInputEffect** out) {
        DWORD axis = DIJOFS_X; LONG dir = 0;
        DIEFFECT e{ sizeof e };
        e.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS;
        e.dwDuration = INFINITE; e.dwGain = DI_FFNOMINALMAX; e.dwTriggerButton = DIEB_NOTRIGGER;
        e.cAxes = 1; e.rgdwAxes = &axis; e.rglDirection = &dir;
        e.cbTypeSpecificParams = size; e.lpvTypeSpecificParams = params;
        return SUCCEEDED(lastError = dev->CreateEffect(type, &e, out, nullptr));
    }
    bool makeEffects() {
        DICONDITION c = cond(0, 0); DIPERIODIC p{ 0, 0, 0, 50000 };
        if (!make(GUID_Spring, &c, sizeof c, &spring) || !make(GUID_Damper, &c, sizeof c, &damper) ||
            !make(GUID_Sine, &p, sizeof p, &sine)) return false;
        startEffects();
        return true;
    }
    void startEffects() { for (auto* e : { spring, damper, sine }) if (e) e->Start(1, 0); }
};
