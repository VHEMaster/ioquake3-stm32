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

    INLINED int ceilToInt(float value) {
#if defined(SWGL_SYNC_DRAW) && defined(__ARM_FP) && (__ARM_FP & 4)
        int result;
        __asm__("vcvtp.s32.f32 %0, %1" : "=t"(result) : "t"(value));
        return result;
#else
        return static_cast<int>(std::ceil(value));
#endif
    }

    // Use the FPv5 numeric min/max on STM32 without adding host libm calls.
    INLINED float minFloat(float x, float y) {
#if defined(SWGL_SYNC_DRAW) && defined(__ARM_FP) && (__ARM_FP & 4)
        return std::fmin(x, y);
#else
        return y < x ? y : x;
#endif
    }

    INLINED float maxFloat(float x, float y) {
#if defined(SWGL_SYNC_DRAW) && defined(__ARM_FP) && (__ARM_FP & 4)
        return std::fmax(x, y);
#else
        return x < y ? y : x;
#endif
    }

    INLINED float clampUnit(float value) {
        return maxFloat(0.0f, minFloat(1.0f, value));
    }

    INLINED unsigned int packColorChannel(float value) {
#if defined(SWGL_STM32_TOP_DOWN) && defined(__ARM_FP) && (__ARM_FP & 4)
        const int scaled = roundToInt(value * 255.0f);
        unsigned int result;
        __asm__("usat %0, #8, %1" : "=r"(result) : "r"(scaled));
        return result;
#else
        return roundToInt(clampUnit(value) * 255.0f);
#endif
    }

    INLINED float multiplyAdd(float x, float y, float addend) {
#ifdef SWGL_SYNC_DRAW
        return std::fma(x, y, addend);
#else
        return x * y + addend;
#endif
    }

    INLINED float interpolate(float weight, float first, float second) {
        return multiplyAdd(weight, second - first, first);
    }
}
