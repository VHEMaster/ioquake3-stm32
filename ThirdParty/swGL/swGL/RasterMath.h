#pragma once

#include <cmath>
#include "Defines.h"

namespace SWGL {

    // Rasterizer inputs are finite and their integer results fit in int.
    INLINED int roundToInt(float value) {
#if defined(SWGL_SYNC_DRAW) && defined(__ARM_FP) && (__ARM_FP & 4)
        int result;
        __asm__("vcvtr.s32.f32 %0, %1" : "=t"(result) : "t"(value));
        return result;
#else
        return static_cast<int>(std::nearbyint(value));
#endif
    }

    INLINED int floorToInt(float value) {
#if defined(SWGL_SYNC_DRAW) && defined(__ARM_FP) && (__ARM_FP & 4)
        int result;
        __asm__("vcvtm.s32.f32 %0, %1" : "=t"(result) : "t"(value));
        return result;
#else
        return static_cast<int>(std::floor(value));
#endif
    }

    INLINED float clampUnit(float value) {
        const float upper = value < 1.0f ? value : 1.0f;
        return upper > 0.0f ? upper : 0.0f;
    }

    INLINED float interpolate(float weight, float first, float second) {
        return weight * (second - first) + first;
    }
}
