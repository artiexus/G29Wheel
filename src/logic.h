// Pure maths, no Windows or game calls, so it can be unit tested.
#pragma once
#include <algorithm>
#include <cmath>

namespace logic {
inline float clampf(float v, float lo, float hi) { return (std::max)(lo, (std::min)(hi, v)); }

// Raw wheel axis (0..65535) -> -1..1, reaching full lock at lockDeg of a rangeDeg wheel.
inline float steer(long raw, float rangeDeg, float lockDeg, float gamma) {
    float x = clampf((raw - 32767.5f) / 32767.5f, -1.f, 1.f);
    x = clampf(x * rangeDeg / (std::max)(lockDeg, 1.f), -1.f, 1.f);
    return std::copysign(std::pow(std::fabs(x), gamma), x);
}

// G29 pedals read 65535 released and 0 fully pressed. Until a pedal has been touched,
// DirectInput can report a bogus value, so ignore it until it was seen released.
struct Pedal {
    bool ready = false;
    float update(long raw, float dead) {
        if (raw > 60000) ready = true;
        if (!ready) return 0.f;
        float v = 1.f - raw / 65535.f;
        return clampf((v - dead) / (1.f - 2.f * dead), 0.f, 1.f);
    }
};

// The game ignores the first part of its analogue inputs. Skip over it.
inline float antiDead(float v, float adz) {
    return v == 0.f ? 0.f : std::copysign(adz + (1.f - adz) * std::fabs(v), v);
}

struct Force { long offset = 0, spring = 0, damper = 0, rumble = 0; };
struct FfbCfg { float centering = .6f, slip = .8f, damping = .3f, rumble = .5f, maxForce = .7f; };

// vx = sideways speed (right +), vy = forward speed, m/s. jolt = 0..1.
inline Force force(float vx, float vy, float jolt, bool inAir, float rangeDeg, float lockDeg, const FfbCfg& c) {
    Force f;
    const float speed = std::sqrt(vx * vx + vy * vy);
    const float k = clampf(speed / 30.f, 0.f, 1.f);
    f.damper = long(10000 * clampf(c.damping * (1.f - .6f * k), 0.f, 1.f));
    f.rumble = long(10000 * clampf(jolt * c.rumble, 0.f, c.maxForce));
    if (inAir) return f;                               // no grip, light wheel
    f.spring = long(10000 * clampf(c.centering * (.1f + .9f * k), 0.f, c.maxForce));
    if (vy > 3.f) {                                    // slides pull the wheel into the slide
        float s = clampf(std::atan2(vx, vy) / .7f * c.slip, -1.f, 1.f);
        f.offset = long(10000 * s * clampf(lockDeg / rangeDeg, 0.f, 1.f));
    }
    return f;
}
}
