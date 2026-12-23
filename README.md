# G29Wheel

Logitech G29 steering wheel support, with force feedback, for **GTA V Enhanced** story mode.

- Steering, gas and brake in cars, bikes and quads
- Force feedback: heavier with speed, pulls into slides, light in the air, shakes on impacts
- Steering sensitivity set per type of vehicle, from motorcycles to trucks
- Skips the game's thumbstick deadzone, so small wheel movements count
- Buttons, sensitivity and force strength set in `G29Wheel.ini`, which reloads while you play

No clutch or manual shifting. Other wheels are not supported.

> **Story mode only.** Script mods need BattlEye turned off. Remove the mod files before playing GTA Online, or you risk a ban.

## Download

Get `G29Wheel.zip` from the [latest release](https://github.com/artiexus/G29Wheel/releases/latest), then follow [Install](#install). You also need ScriptHookV.

## Requirements

- GTA V Enhanced. Used on build 1.0.1158.16 with ScriptHookV v3889.0/1158.13
- [ScriptHookV](http://www.dev-c.com/gtav/scripthookv/) (not included)
- Logitech G29 with G HUB, operating range set to 900 degrees

## Build

Only needed if you want to compile it yourself. You need Visual Studio Build Tools 2022 with C++ and the ScriptHookV SDK (from the page above).

```
build.bat C:\path\to\ScriptHookV_SDK
```

This makes `build\G29Wheel.asi`, and `build\test.exe`, which checks the maths and reads the wheel without the game. `test.exe --ffb` also applies a gentle force, so keep your hands clear of the spokes.

## Install

1. Copy `ScriptHookV.dll`, `xinput1_4.dll` and `args.txt` from ScriptHookV into the game folder. `args.txt` turns BattlEye off.
2. Copy `G29Wheel.asi` and `G29Wheel.ini` there too.
3. Start story mode, get in a car and press each pedal fully once.

If the wheel does nothing, look at `G29Wheel.log` in the game folder.

## Tuning

Edit `G29Wheel.ini` in the game folder while playing and save. Changes apply about a second after you return to the game.

| Problem | Setting |
|---|---|
| Too much or too little turning | `[FullLockByType]`: lower = more sensitive |
| Small movements do nothing | Raise `SkipGameDeadzone` under `[Steering]` |
| Car darts left and right on straights | Lower `SkipGameDeadzone` under `[Steering]` |
| Wheel too heavy or too loose | `Centering` and `MaxForce` |

## Default buttons

| Button | Action |
|---|---|
| Triangle | Get in / out |
| Cross, right paddle | Handbrake |
| Square, left paddle | Horn |
| Circle | Look behind |
| Share | Headlights |
| Options | Change camera |
| R3 | Cinematic camera |
| D-pad up / down | Phone / switch character |

---
MIT license. Written with Claude Code. Not affiliated with Rockstar Games or Logitech.
