#include <algorithm>
#include <cstdint>
#include <cstring>
#include "RasterMath.h"
#include "TextureManager.h"

namespace SWGL {

    static INLINED int wrapTexel(int coord, int last, GLenum mode) {

        if (mode == GL_REPEAT) {

            return coord & last;
        }
        return std::clamp(coord, 0, last);
    }

    static INLINED ARGBColor unpackColor(uint32_t pixel) {

        constexpr float normalize = 1.0f / 255.0f;
        return {
            normalize * (pixel >> 24),
            normalize * ((pixel >> 16) & 0xff),
            normalize * ((pixel >> 8) & 0xff),
            normalize * (pixel & 0xff)
        };
    }

    static uint32_t sampleNearestPacked(const TextureMipMap &mip, const TextureParameter &params, const TextureCoordinates &coords) {

        const int x = wrapTexel(floorToInt(coords.s * mip.width), mip.width - 1, params.wrappingModeS);
        const int y = wrapTexel(floorToInt(coords.t * mip.height), mip.height - 1, params.wrappingModeT);
        return mip.pixel[y * mip.width + x];
    }

    static INLINED uint32_t filterLinear(const TextureMipMap &mip, const TextureCoordinates &coords, GLenum wrapS, GLenum wrapT) {

        const float u = multiplyAdd(coords.s, mip.width, -0.5f);
        const float v = multiplyAdd(coords.t, mip.height, -0.5f);
        const int x = floorToInt(u);
        const int y = floorToInt(v);
        const float fracX = u - static_cast<float>(x);
        const float fracY = v - static_cast<float>(y);
        const float invX = 1.0f - fracX;
        const float invY = 1.0f - fracY;

        const auto x0 = wrapTexel(x, mip.width - 1, wrapS);
        const auto x1 = wrapTexel(x + 1, mip.width - 1, wrapS);
        const auto row0 = mip.pixel.data() + wrapTexel(y, mip.height - 1, wrapT) * mip.width;
        const auto row1 = mip.pixel.data() + wrapTexel(y + 1, mip.height - 1, wrapT) * mip.width;
        const uint32_t p00 = row0[x0], p10 = row0[x1], p01 = row1[x0], p11 = row1[x1];

        const uint32_t w00 = roundToInt((invX * invY) * 256.0f);
        const uint32_t w10 = roundToInt((fracX * invY) * 256.0f);
        const uint32_t w01 = roundToInt((invX * fracY) * 256.0f);
        const uint32_t w11 = roundToInt((fracX * fracY) * 256.0f);

        // Accumulate two eight-bit channels at a time with an eight-bit fractional part.
        constexpr uint32_t mask = 0x00ff00ff;
        const uint32_t ag = (((p00 >> 8) & mask) * w00) + (((p10 >> 8) & mask) * w10) +
                            (((p01 >> 8) & mask) * w01) + (((p11 >> 8) & mask) * w11);
        const uint32_t rb = ((p00 & mask) * w00) + ((p10 & mask) * w10) +
                            ((p01 & mask) * w01) + ((p11 & mask) * w11);
        return (ag & 0xff000000) | ((rb >> 8) & 0x00ff0000) |
               (ag & 0x0000ff00) | ((rb >> 8) & 0x000000ff);
    }

    static uint32_t sampleLinearPacked(const TextureMipMap &mip, const TextureParameter &params, const TextureCoordinates &coords) {

        return filterLinear(mip, coords, params.wrappingModeS, params.wrappingModeT);
    }

    ARGBColor sampleTexelsNearest(const TextureMipMap &mip, const TextureParameter &params, const TextureCoordinates &coords) {

        return unpackColor(sampleNearestPacked(mip, params, coords));
    }

    ARGBColor sampleTexelsLinear(const TextureMipMap &mip, const TextureParameter &params, const TextureCoordinates &coords) {

        return unpackColor(sampleLinearPacked(mip, params, coords));
    }

    PackedSamplerMethod packedSamplerFor(SamplerMethod sampler) {

        if (sampler == &sampleTexelsNearest) {
            return &sampleNearestPacked;
        }
        if (sampler == &sampleTexelsLinear) {
            return &sampleLinearPacked;
        }
        return nullptr;
    }

    TextureSampling TextureData2D::selectMipMaps(const TextureParameter &params, const TextureCoordinates *quad) const {

        if (params.isUsingMipMapping) {

            const auto &mip = mips[0][0];
            const float dudx = (quad[2].s - quad[3].s) * mip.width;
            const float dvdx = (quad[2].t - quad[3].t) * mip.height;
            const float dudy = (quad[1].s - quad[3].s) * mip.width;
            const float dvdy = (quad[1].t - quad[3].t) * mip.height;

            const float footprint = maxFloat(multiplyAdd(dudx, dudx, dvdx * dvdx), multiplyAdd(dudy, dudy, dvdy * dvdy));
            // Approximate half the base-two logarithm of the squared footprint.
            int32_t bits;
            std::memcpy(&bits, &footprint, sizeof(bits));
            const float lod = static_cast<float>(bits) * 0.000000059604644775390625f - 63.47134752f;

            if (lod >= 0.5f) {

                if (params.isUsingTrilinearFilter) {

                    const int level = static_cast<int>(lod);
                    if (level < maxLOD) {

                        return {&mips[level][0], &mips[level + 1][0], params.minifySampler, lod - static_cast<float>(level)};
                    }
                    return {&mips[maxLOD][0], nullptr, params.minifySampler, 0.0f};
                }

                const int level = std::min(ceilToInt(lod + 0.5f) - 1, maxLOD);
                return {&mips[level][0], nullptr, params.minifySampler, 0.0f};
            }
        }

        return {&mips[0][0], nullptr, params.magnifySampler, 0.0f};
    }

    ARGBColor TextureData::sampleFace(const TextureCoordinates &) const {

        // The 1D and 3D targets are still unimplemented.
        return {1.0f, 1.0f, 0.0f, 1.0f};
    }

    ARGBColor TextureDataCubeMap::sampleFace(const TextureCoordinates &coords) const {

        const float rx = coords.s == 0.0f ? 0.00001f : coords.s;
        const float ry = coords.t == 0.0f ? 0.00001f : coords.t;
        const float rz = coords.r == 0.0f ? 0.00001f : coords.r;
        const float ax = std::abs(rx), ay = std::abs(ry), az = std::abs(rz);
        int face;
        float s, t, scale;

        if (ax >= ay && ax >= az) {

            face = rx >= 0.0f ? 0 : 1;
            s = rx >= 0.0f ? -rz : rz;
            t = -ry;
            scale = 0.5f / ax;
        }
        else if (ay >= ax && ay >= az) {

            face = ry >= 0.0f ? 2 : 3;
            s = rx;
            t = ry >= 0.0f ? rz : -rz;
            scale = 0.5f / ay;
        }
        else {

            face = rz >= 0.0f ? 4 : 5;
            s = rz >= 0.0f ? rx : -rx;
            t = -ry;
            scale = 0.5f / az;
        }

        return unpackColor(filterLinear(mips[0][face], {multiplyAdd(s, scale, 0.5f), multiplyAdd(t, scale, 0.5f), 0.0f}, GL_CLAMP, GL_CLAMP));
    }
}
