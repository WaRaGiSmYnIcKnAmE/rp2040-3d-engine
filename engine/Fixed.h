#pragma once
#include <cstdint>
#include <limits>
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "pico/float.h"
#endif

// Q16.16. Integer constructors take RAW fixed-point values, as in the original API.
inline constexpr int FIXED_POINT_SHIFT = 16;
inline constexpr int32_t FIXED_ONE = 1 << FIXED_POINT_SHIFT;
inline int32_t fixedFromFloat(float x) {
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
    return float2fix(x, FIXED_POINT_SHIFT);
#else
    return static_cast<int32_t>(x * FIXED_ONE);
#endif
}
inline float fixedToFloat(int32_t x) {
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
    return fix2float(x, FIXED_POINT_SHIFT);
#else
    return static_cast<float>(x) / FIXED_ONE;
#endif
}
// All fixed-point products widen BEFORE multiplication.
inline int32_t fixedClamp(int64_t x) {
    return x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : static_cast<int32_t>(x);
}
inline int32_t fixedMul(int32_t x, int32_t y) {
    return fixedClamp((int64_t(x) * y) >> FIXED_POINT_SHIFT);
}
// Dot products accumulate Q16 terms (no overflowing sum of Q32 products).
inline int64_t fixedProduct(int32_t x, int32_t y) {
    return (int64_t(x) * y) >> FIXED_POINT_SHIFT;
}
int32_t fixedSin(int32_t degrees);
inline int32_t fixedCos(int32_t degrees) {
    return fixedSin(int32_t((int64_t(degrees) + 90 * FIXED_ONE) % (360 * FIXED_ONE)));
}
