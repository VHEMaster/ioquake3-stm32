#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace SWGL {

    struct alignas(16) ScalarFloat { float lane[4]; };
    struct alignas(16) ScalarInt { uint32_t lane[4]; };
    using __m128 = ScalarFloat;
    using __m128i = ScalarInt;

    template<typename Result, typename Value>
    inline Result scalarBits(const Value &value) {
        static_assert(sizeof(Result) == sizeof(Value));
        Result result;
        std::memcpy(&result, &value, sizeof(result));
        return result;
    }

    template<typename Result, typename A, typename B, typename Op>
    inline Result scalarZip(A a, B b, Op op) {
        return {{ op(a.lane[0], b.lane[0]), op(a.lane[1], b.lane[1]),
                  op(a.lane[2], b.lane[2]), op(a.lane[3], b.lane[3]) }};
    }

    template<typename Result, typename Value, typename Op>
    inline Result scalarMap(Value a, Op op) {
        return {{ op(a.lane[0]), op(a.lane[1]), op(a.lane[2]), op(a.lane[3]) }};
    }

    inline int32_t scalarSigned(uint32_t x) { return scalarBits<int32_t>(x); }
    inline uint32_t scalarMask(bool value) { return value ? UINT32_MAX : 0U; }

    inline __m128 _mm_set_ps(float w, float z, float y, float x) { return {{ x, y, z, w }}; }
    inline __m128 _mm_set1_ps(float x) { return _mm_set_ps(x, x, x, x); }
    inline __m128 _mm_setzero_ps() { return _mm_set1_ps(0.0f); }
    inline __m128i _mm_set_epi32(uint32_t w, uint32_t z, uint32_t y, uint32_t x) { return {{ x, y, z, w }}; }
    inline __m128i _mm_set1_epi32(uint32_t x) { return _mm_set_epi32(x, x, x, x); }
    inline __m128i _mm_setzero_si128() { return _mm_set1_epi32(0); }

    inline __m128 _mm_castsi128_ps(__m128i x) { return scalarBits<__m128>(x); }
    inline __m128i _mm_castps_si128(__m128 x) { return scalarBits<__m128i>(x); }
    inline float _mm_cvtss_f32(__m128 x) { return x.lane[0]; }
    inline int _mm_extract_epi32(__m128i x, int i) { return scalarSigned(x.lane[i]); }
    inline int _mm_cvtsi128_si32(__m128i x) { return _mm_extract_epi32(x, 0); }

    inline __m128 _mm_shuffle_ps(__m128 a, __m128 b, int mask) {
        return {{ a.lane[mask & 3], a.lane[(mask >> 2) & 3],
                  b.lane[(mask >> 4) & 3], b.lane[(mask >> 6) & 3] }};
    }

    inline __m128i _mm_shuffle_epi32(__m128i a, int mask) {
        return {{ a.lane[mask & 3], a.lane[(mask >> 2) & 3],
                  a.lane[(mask >> 4) & 3], a.lane[(mask >> 6) & 3] }};
    }

    inline __m128 _mm_loadu_ps(const float *src) {
        __m128 result;
        std::memcpy(&result, src, sizeof(result));
        return result;
    }

    inline void _mm_storeu_ps(float *dst, __m128 value) {
        std::memcpy(dst, &value, sizeof(value));
    }

    inline __m128i _mm_load_si128(const __m128i *src) {
        __m128i result;
        std::memcpy(&result, src, sizeof(result));
        return result;
    }

    inline void _mm_store_si128(__m128i *dst, __m128i value) {
        std::memcpy(dst, &value, sizeof(value));
    }

    inline __m128 _mm_add_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x + y; });
    }

    inline __m128 _mm_sub_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x - y; });
    }

    inline __m128 _mm_mul_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x * y; });
    }

    inline __m128 _mm_div_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x / y; });
    }

    inline __m128 _mm_min_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x < y ? x : y; });
    }

    inline __m128 _mm_max_ps(__m128 a, __m128 b) {
        return scalarZip<__m128>(a, b, [](float x, float y) { return x > y ? x : y; });
    }

    inline __m128i _mm_add_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x + y; });
    }

    inline __m128i _mm_sub_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x - y; });
    }

    inline __m128i _mm_mullo_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x * y; });
    }

    inline __m128i _mm_and_si128(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x & y; });
    }

    inline __m128i _mm_andnot_si128(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return ~x & y; });
    }

    inline __m128i _mm_or_si128(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x | y; });
    }

    inline __m128i _mm_xor_si128(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return x ^ y; });
    }

    inline __m128i _mm_min_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return scalarSigned(x) < scalarSigned(y) ? x : y; });
    }

    inline __m128i _mm_max_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return scalarSigned(x) > scalarSigned(y) ? x : y; });
    }

    inline __m128i _mm_cmpeq_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return scalarMask(x == y); });
    }

    inline __m128i _mm_cmpgt_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return scalarMask(scalarSigned(x) > scalarSigned(y)); });
    }

    inline __m128i _mm_cmplt_epi32(__m128i a, __m128i b) {
        return scalarZip<__m128i>(a, b, [](uint32_t x, uint32_t y) { return scalarMask(scalarSigned(x) < scalarSigned(y)); });
    }

    inline __m128 _mm_cmpeq_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x == y); }));
    }

    inline __m128 _mm_cmpneq_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x != y); }));
    }

    inline __m128 _mm_cmpgt_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x > y); }));
    }

    inline __m128 _mm_cmpge_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x >= y); }));
    }

    inline __m128 _mm_cmplt_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x < y); }));
    }

    inline __m128 _mm_cmple_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(scalarZip<__m128i>(a, b, [](float x, float y) { return scalarMask(x <= y); }));
    }

    inline __m128 _mm_andnot_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(_mm_andnot_si128(_mm_castps_si128(a), _mm_castps_si128(b)));
    }

    inline __m128 _mm_xor_ps(__m128 a, __m128 b) {
        return _mm_castsi128_ps(_mm_xor_si128(_mm_castps_si128(a), _mm_castps_si128(b)));
    }

    inline __m128 _mm_blendv_ps(__m128 a, __m128 b, __m128 mask) {
        __m128i bits = _mm_castps_si128(mask);
        __m128 result = a;
        for (int i = 0; i < 4; i++) {
            if (bits.lane[i] >> 31) { result.lane[i] = b.lane[i]; }
        }
        return result;
    }

    inline int _mm_testz_si128(__m128i a, __m128i b) {
        const auto result = _mm_and_si128(a, b);
        return (result.lane[0] | result.lane[1] | result.lane[2] | result.lane[3]) == 0;
    }

    inline __m128i _mm_slli_epi32(__m128i a, unsigned n) {
        return scalarMap<__m128i>(a, [n](uint32_t x) { return n < 32 ? x << n : 0U; });
    }

    inline __m128i _mm_srli_epi32(__m128i a, unsigned n) {
        return scalarMap<__m128i>(a, [n](uint32_t x) { return n < 32 ? x >> n : 0U; });
    }

    inline __m128 _mm_cvtepi32_ps(__m128i a) {
        return scalarMap<__m128>(a, [](uint32_t x) { return static_cast<float>(scalarSigned(x)); });
    }

    inline uint32_t scalarToInt(float x) {
        if (!(x >= -2147483648.0f && x < 2147483648.0f)) { return 0x80000000U; }
        return static_cast<uint32_t>(static_cast<int32_t>(x));
    }

    inline __m128i _mm_cvttps_epi32(__m128 a) {
        return scalarMap<__m128i>(a, [](float x) { return scalarToInt(x); });
    }

    inline __m128i _mm_cvtps_epi32(__m128 a) {
        return scalarMap<__m128i>(a, [](float x) { return scalarToInt(std::nearbyint(x)); });
    }

    inline __m128 _mm_round_ps(__m128 a, int mode) {
        return scalarMap<__m128>(a, [mode](float x) {
            return (mode & 3) == 1 ? std::floor(x) : std::ceil(x);
        });
    }
}

#define _MM_SHUFFLE(w, z, y, x) (((w) << 6) | ((z) << 4) | ((y) << 2) | (x))
#define _MM_FROUND_TO_NEG_INF 1
#define _MM_FROUND_TO_POS_INF 2
#define _MM_FROUND_NO_EXC 8

