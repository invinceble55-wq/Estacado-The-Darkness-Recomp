#pragma once
#include "runtime_camera_policy.h"
#include <cmath>
#include <cstdint>

namespace runtime_photo {
// Only the main render call passes a stack-local copy *after* saving the
// unmodified gameplay view. This same copy goes to the scene and its portals.
inline bool MainView(uint32_t caller, uint32_t sp, uint32_t view) noexcept {
    return caller == 0x8249B6F4u && sp && !(sp & 15u) &&
           uint64_t(sp) + 320u == view && view <= UINT32_MAX - 63u;
}

// sub_8275EEF8 rebuilds the derived projection and frustum only when dirty.
constexpr uint32_t kRebuildProjection = 336;
inline bool LensView(uint32_t caller, uint32_t sp, uint32_t view) noexcept {
    return caller == 0x8249A1C8u && sp && !(sp & 15u) &&
           uint64_t(sp) + 80u == view && view <= UINT32_MAX - kClientViewBytes;
}
struct Lens {
    uint32_t client = 0, original = 0, applied = 0;
    bool Matches(uint32_t owner, uint32_t bits) const noexcept {
        return client && client == owner && bits == applied;
    }
};
inline float LensDegrees(float degrees, float zoom) noexcept {
    return zoom >= .7f && zoom <= 3.f ? RuntimeScaledViewFov(degrees, 1. / zoom) : degrees;
}

inline bool Rigid(const float (&m)[16]) noexcept {
    for (float v : m) if (!std::isfinite(v)) return false;
    if (m[3] || m[7] || m[11] || m[15] != 1.f) return false;
    for (unsigned r = 0; r < 3; ++r) {
        for (unsigned s = 0; s <= r; ++s) {
            float dot = 0;
            for (unsigned j = 0; j < 3; ++j) dot += m[4*r+j] * m[4*s+j];
            if (std::abs(dot - (r == s ? 1.f : 0.f)) > .01f) return false;
        }
    }
    return true;
}

// Inside the player's head we still need the normal first-person mask.
// A turn or a zoom alone must never reveal the inside of the mesh.
inline bool Detached(const float (&offset)[6]) noexcept {
    const float d2 = offset[0]*offset[0] + offset[1]*offset[1] + offset[2]*offset[2];
    return std::isfinite(d2) && d2 > .35f*.35f;
}

// The game's basis is right, down, forward. Photo controls use right, up,
// forward and store displacement in the original frame, in metres.
inline bool Transform(float (&m)[16], const float (&c)[6]) noexcept {
    bool moved = false;
    for (float v : c) {
        if (!std::isfinite(v) || std::abs(v) > 36000.f) return false;
        moved |= v != 0.f;
    }
    if (!moved || !Rigid(m)) return false;
    constexpr double rad = .017453292519943295;
    const double cy = std::cos(c[3]*rad), sy = std::sin(c[3]*rad);
    const double cp = std::cos(c[4]*rad), sp = std::sin(c[4]*rad);
    const double cr = std::cos(c[5]*rad), sr = std::sin(c[5]*rad);
    for (unsigned i = 0; i < 3; ++i) {
        const double right = m[i], up = -m[4+i], forward = m[8+i];
        const double horizontal = cy*right - sy*forward;
        const double depth = sy*right + cy*forward;
        const double vertical = cp*up - sp*depth;
        m[i] = float(cr*horizontal + sr*vertical);
        m[4+i] = float(sr*horizontal - cr*vertical);
        m[8+i] = float(cp*depth + sp*up);
        m[12+i] += float(39.37*(c[0]*right + c[1]*up + c[2]*forward));
    }
    return true;
}
}  // namespace runtime_photo
