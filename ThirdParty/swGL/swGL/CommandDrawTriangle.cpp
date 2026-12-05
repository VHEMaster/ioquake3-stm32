#include <algorithm>
#include <cstdint>
#include "DrawThread.h"
#include "ContextTypes.h"
#include "Triangle.h"
#include "TextureManager.h"
#include "RasterMath.h"
#include "CommandDrawTriangle.h"

namespace SWGL {

    static INLINED uint32_t packColor(const ARGBColor &color) {

        const uint32_t alpha = packColorChannel(color.a);
        const uint32_t red = packColorChannel(color.r);
        const uint32_t green = packColorChannel(color.g);
        const uint32_t blue = packColorChannel(color.b);
        return (alpha << 24) | (red << 16) | (green << 8) | blue;
    }

    static ARGBColor blendFactor(GLenum factor, const ARGBColor &src, const ARGBColor &dst) {

        switch (factor) {
        case GL_ZERO: return {};
        case GL_ONE: return {1, 1, 1, 1};
        case GL_SRC_COLOR: return src;
        case GL_DST_COLOR: return dst;
        case GL_ONE_MINUS_SRC_COLOR: return {1 - src.a, 1 - src.r, 1 - src.g, 1 - src.b};
        case GL_ONE_MINUS_DST_COLOR: return {1 - dst.a, 1 - dst.r, 1 - dst.g, 1 - dst.b};
        case GL_SRC_ALPHA: return {src.a, src.a, src.a, src.a};
        case GL_DST_ALPHA: return {dst.a, dst.a, dst.a, dst.a};
        case GL_ONE_MINUS_SRC_ALPHA: return {1 - src.a, 1 - src.a, 1 - src.a, 1 - src.a};
        case GL_ONE_MINUS_DST_ALPHA: return {1 - dst.a, 1 - dst.a, 1 - dst.a, 1 - dst.a};
        case GL_SRC_ALPHA_SATURATE: {
            const float amount = minFloat(src.a, 1 - dst.a);
            return {1, amount, amount, amount};
        }
        default: return {};
        }
    }

    static ARGBColor blendColor(const ARGBColor &src, uint32_t pixel, GLenum sourceFactor, GLenum destinationFactor) {

        constexpr float normalize = 1.0f / 255.0f;
        const ARGBColor dst = {
            normalize * (pixel >> 24),
            normalize * ((pixel >> 16) & 0xff),
            normalize * ((pixel >> 8) & 0xff),
            normalize * (pixel & 0xff)
        };
        const auto sf = blendFactor(sourceFactor, src, dst);
        const auto df = blendFactor(destinationFactor, src, dst);
        return {
            multiplyAdd(src.a, sf.a, dst.a * df.a),
            multiplyAdd(src.r, sf.r, dst.r * df.r),
            multiplyAdd(src.g, sf.g, dst.g * df.g),
            multiplyAdd(src.b, sf.b, dst.b * df.b)
        };
    }

    static const ARGBColor &combineSource(GLenum source, const ARGBColor &texture,
        const ARGBColor &constant, const ARGBColor &primary, const ARGBColor &previous) {

        switch (source) {
        case GL_TEXTURE: return texture;
        case GL_CONSTANT: return constant;
        case GL_PRIMARY_COLOR: return primary;
        default: return previous;
        }
    }

    static INLINED float combineChannel(GLenum mode, float first, float second, float third) {

        switch (mode) {
        case GL_REPLACE: return first;
        case GL_MODULATE: return first * second;
        case GL_ADD: return first + second;
        case GL_ADD_SIGNED: return (first + second) - 0.5f;
        case GL_SUBTRACT: return first - second;
        case GL_INTERPOLATE: return interpolate(third, second, first);
        default: return 0.0f;
        }
    }

    static void combineTexture(ARGBColor &color, const ARGBColor &texel,
        const ARGBColor &primary, const TextureEnvironment &env) {

        const ARGBColor constant = {env.colorConstA, env.colorConstR, env.colorConstG, env.colorConstB};
        ARGBColor args[3] = {};
        float alpha = 0.0f;
        if (env.combineModeRGB != GL_DOT3_RGBA) {

            float factors[3] = {};
            for (int i = 0; i < env.numArgsAlpha; ++i) {

                const float value = combineSource(env.sourceAlpha[i], texel, constant, primary, color).a;
                factors[i] = env.operandAlpha[i] == GL_ONE_MINUS_SRC_ALPHA ? 1.0f - value : value;
            }
            alpha = combineChannel(env.combineModeAlpha, factors[0], factors[1], factors[2]);
        }

        for (int i = 0; i < env.numArgsRGB; ++i) {

            const auto &source = combineSource(env.sourceRGB[i], texel, constant, primary, color);
            switch (env.operandRGB[i]) {
            case GL_ONE_MINUS_SRC_COLOR:
                args[i] = {source.a, 1.0f - source.r, 1.0f - source.g, 1.0f - source.b};
                break;
            case GL_SRC_ALPHA:
                args[i] = {source.a, source.a, source.a, source.a};
                break;
            case GL_ONE_MINUS_SRC_ALPHA: {
                const float value = 1.0f - source.a;
                args[i] = {source.a, value, value, value};
                break;
            }
            default:
                args[i] = source;
                break;
            }
        }

        const auto mode = env.combineModeRGB;
        if (mode == GL_DOT3_RGB || mode == GL_DOT3_RGBA) {

            const float r = (args[0].r - 0.5f) * (args[1].r - 0.5f);
            const float g = (args[0].g - 0.5f) * (args[1].g - 0.5f);
            const float b = (args[0].b - 0.5f) * (args[1].b - 0.5f);
            const float dot = 4.0f * ((r + g) + b);
            if (mode == GL_DOT3_RGBA) {

                alpha = dot;
            }
            color = {alpha * env.colorScaleA, dot * env.colorScaleRGB, dot * env.colorScaleRGB, dot * env.colorScaleRGB};
        }
        else {

            color = {
                alpha * env.colorScaleA,
                combineChannel(mode, args[0].r, args[1].r, args[2].r) * env.colorScaleRGB,
                combineChannel(mode, args[0].g, args[1].g, args[2].g) * env.colorScaleRGB,
                combineChannel(mode, args[0].b, args[1].b, args[2].b) * env.colorScaleRGB
            };
        }
    }

    static void applyTexture(ARGBColor &color, const ARGBColor &texel, const ARGBColor &primary,
        const TextureEnvironment &env, TextureBaseFormat format) {

        const bool hasColor = format != TextureBaseFormat::Alpha;
        const bool hasAlpha = format != TextureBaseFormat::RGB && format != TextureBaseFormat::Luminance;
        switch (env.mode) {
        case GL_REPLACE:
            if (hasColor) { color.r = texel.r; color.g = texel.g; color.b = texel.b; }
            if (hasAlpha) { color.a = texel.a; }
            break;
        case GL_MODULATE:
            if (hasColor) { color.r *= texel.r; color.g *= texel.g; color.b *= texel.b; }
            if (hasAlpha) { color.a *= texel.a; }
            break;
        case GL_DECAL:
            if (format == TextureBaseFormat::RGB) {

                color.r = texel.r; color.g = texel.g; color.b = texel.b;
            }
            else if (format == TextureBaseFormat::RGBA) {

                color.r = interpolate(texel.a, color.r, texel.r);
                color.g = interpolate(texel.a, color.g, texel.g);
                color.b = interpolate(texel.a, color.b, texel.b);
            }
            break;
        case GL_ADD:
            if (hasColor) {

                color.r = minFloat(color.r + texel.r, 1.0f);
                color.g = minFloat(color.g + texel.g, 1.0f);
                color.b = minFloat(color.b + texel.b, 1.0f);
            }
            if (format == TextureBaseFormat::Intensity) {

                color.a = minFloat(color.a + texel.a, 1.0f);
            }
            else if (hasAlpha) {

                color.a *= texel.a;
            }
            break;
        case GL_BLEND:
            if (hasColor) {

                color.r = interpolate(texel.r, color.r, env.colorConstR);
                color.g = interpolate(texel.g, color.g, env.colorConstG);
                color.b = interpolate(texel.b, color.b, env.colorConstB);
            }
            if (format == TextureBaseFormat::Intensity) {

                color.a = interpolate(texel.a, color.a, env.colorConstA);
            }
            else if (hasAlpha) {

                color.a *= texel.a;
            }
            break;
        case GL_COMBINE:
            combineTexture(color, texel, primary, env);
            break;
        }
    }

    template<typename T>
    static INLINED bool passesTest(GLenum function, T value, T reference) {

        switch (function) {
        case GL_NEVER: return false;
        case GL_LESS: return value < reference;
        case GL_EQUAL: return value == reference;
        case GL_LEQUAL: return value <= reference;
        case GL_GREATER: return value > reference;
        case GL_NOTEQUAL: return value != reference;
        case GL_GEQUAL: return value >= reference;
        default: return true;
        }
    }

    struct Gradient {

        float origin[4];
        float dx, dy;

        INLINED float quadDelta(float x, float y) const {
            return x * dx + y * dy;
        }

        INLINED float colorDelta(float x, float y) const {
            return multiplyAdd(x, dx, y * dy);
        }

        INLINED float at(float delta, unsigned pixel) const {
            return origin[pixel] + delta;
        }

    };

    struct GradientSetup {

        float x, y;
        float dx21, dy21, dx31, dy31;
        float reciprocalArea;

        INLINED Gradient make(float first, float second, float third) const {

            const float d21 = second - first, d31 = third - first;
            const float dx = reciprocalArea * (d21 * dy31 - d31 * dy21);
            const float dy = reciprocalArea * (dx21 * d31 - dx31 * d21);
            const float origin = first - (x * dx) - (y * dy);
            return {{origin, origin + dx, origin + dy, (origin + dy) + dx}, dx, dy};
        }
    };

    struct Edge {

        uint32_t start, dx, dy;

        // The top-left fill rule is applied when the starting edge equation is built.
        INLINED unsigned coverage(uint32_t origin) const {

            return (static_cast<int32_t>(origin) > 0 ? 1u : 0u) |
                   (static_cast<int32_t>(origin + dx) > 0 ? 2u : 0u) |
                   (static_cast<int32_t>(origin + dy) > 0 ? 4u : 0u) |
                   (static_cast<int32_t>(origin + dx + dy) > 0 ? 8u : 0u);
        }
    };

    static INLINED Edge makeEdge(int x1, int y1, int x2, int y2, int minX, int minY) {

        const int dx = x1 - x2, dy = y1 - y2;
        const uint32_t stepX = (0u - static_cast<uint32_t>(dy)) * 16u;
        const uint32_t stepY = static_cast<uint32_t>(dx) * 16u;
        uint32_t origin = static_cast<uint32_t>(dy) * x1 - static_cast<uint32_t>(dx) * y1 +
                          stepX * minX + stepY * minY;
        if (dy < 0 || (dy == 0 && dx > 0)) {

            ++origin;
        }
        return {origin, stepX, stepY};
    }

    struct TextureGradients {

        const TriangleDrawCallState::TextureState *state;
        Gradient s, t, r, q;
        bool usesPositionReciprocal;
    };

    bool CommandDrawTriangle::execute(DrawThread *thread) {

        auto &drawBuffer = thread->getDrawBuffer();
        auto &scissor = m_state->scissor;
        auto &polygonOffset = m_state->polygonOffset;
        const bool depthTest = m_state->depthTesting.isTestEnabled();
        const auto depthFunction = m_state->depthTesting.getTestFunction();
        const bool alphaTest = m_state->alphaTesting.isEnabled();
        const auto alphaFunction = m_state->alphaTesting.getTestFunction();
        const float alphaReference = m_state->alphaTesting.getReferenceValue();
        const bool writeLateDepth = m_state->deferedDepthWrite;
        const bool writeEarlyDepth = m_state->depthTesting.isWriteEnabled() && !writeLateDepth;
        const bool blend = m_state->blending.isEnabled();
        const auto sourceFactor = m_state->blending.getSourceFactor();
        const auto destinationFactor = m_state->blending.getDestinationFactor();
        const uint32_t colorMask = m_state->colorMask.getMask();
        const bool loadColor = blend || colorMask != UINT32_MAX;

#ifdef SWGL_SYNC_DRAW
        const size_t triangleCount = m_vertexIndices ? m_vertexIndices->size() / 3 : m_triangles.size();
        for (size_t i = 0; i < triangleCount; ++i) {

            const auto &v1 = m_vertexIndices ? (*m_vertices)[(*m_vertexIndices)[3 * i]] : m_triangles[i].v[0];
            const auto &v2 = m_vertexIndices ? (*m_vertices)[(*m_vertexIndices)[3 * i + 1]] : m_triangles[i].v[1];
            const auto &v3 = m_vertexIndices ? (*m_vertices)[(*m_vertexIndices)[3 * i + 2]] : m_triangles[i].v[2];
#else
        for (const auto index : m_indices) {

            const auto &t = m_state->triangles[index];
            const auto &v1 = t.v[0];
            const auto &v2 = t.v[1];
            const auto &v3 = t.v[2];
#endif
            const float dx21 = v2.posObj.x() - v1.posObj.x(), dy21 = v2.posObj.y() - v1.posObj.y();
            const float dx31 = v3.posObj.x() - v1.posObj.x(), dy31 = v3.posObj.y() - v1.posObj.y();
            const float area = dx21 * dy31 - dy21 * dx31;
            if (area == 0.0f) {

                continue;
            }

            const auto &edgeV2 = area < 0.0f ? v2 : v3;
            const auto &edgeV3 = area < 0.0f ? v3 : v2;
            const int x1 = static_cast<int>(v1.posObj.x() * 16.0f), y1 = static_cast<int>(v1.posObj.y() * 16.0f);
            const int x2 = static_cast<int>(edgeV2.posObj.x() * 16.0f), y2 = static_cast<int>(edgeV2.posObj.y() * 16.0f);
            const int x3 = static_cast<int>(edgeV3.posObj.x() * 16.0f), y3 = static_cast<int>(edgeV3.posObj.y() * 16.0f);
            int minX = std::max((std::min({x1, x2, x3}) + 15) >> 4, drawBuffer.getMinX());
            int maxX = std::min((std::max({x1, x2, x3}) + 15) >> 4, drawBuffer.getMaxX());
            int minY = std::max((std::min({y1, y2, y3}) + 15) >> 4, drawBuffer.getMinY());
            int maxY = std::min((std::max({y1, y2, y3}) + 15) >> 4, drawBuffer.getMaxY());
            if (scissor.isEnabled()) {

                scissor.cut(minX, minY, maxX, maxY);
            }
            if (minX >= maxX || minY >= maxY) {

                continue;
            }

            // Align the start to the 2x2 layout of the depth buffer and the mip footprint.
            minX &= ~1;
            minY &= ~1;
            const auto e0 = makeEdge(x1, y1, x2, y2, minX, minY);
            const auto e1 = makeEdge(x2, y2, x3, y3, minX, minY);
            const auto e2 = makeEdge(x3, y3, x1, y1, minX, minY);

            const GradientSetup gradients = {v1.posObj.x(), v1.posObj.y(), dx21, dy21, dx31, dy31, 1.0f / area};
            Gradient z;
            if (depthTest) {

                z = gradients.make(v1.posObj.z(), v2.posObj.z(), v3.posObj.z());
                if (polygonOffset.isFillEnabled()) {

                    const float slope = maxFloat(std::abs(z.dx), std::abs(z.dy));
                    const float offset = slope * polygonOffset.getFactor() + polygonOffset.getRTimesUnits();
                    for (auto &origin : z.origin) {

                        origin += offset;
                    }
                }
            }
            const auto reciprocalW = gradients.make(v1.posObj.w(), v2.posObj.w(), v3.posObj.w());
            const auto red = gradients.make(v1.colorPrimary.r(), v2.colorPrimary.r(), v3.colorPrimary.r());
            const auto green = gradients.make(v1.colorPrimary.g(), v2.colorPrimary.g(), v3.colorPrimary.g());
            const auto blue = gradients.make(v1.colorPrimary.b(), v2.colorPrimary.b(), v3.colorPrimary.b());
            const auto alpha = gradients.make(v1.colorPrimary.a(), v2.colorPrimary.a(), v3.colorPrimary.a());

            TextureGradients textures[SWGL_MAX_TEXTURE_UNITS];
            unsigned textureCount = 0;
            bool needsNeighborW = false;
            for (unsigned unit = 0; unit < SWGL_MAX_TEXTURE_UNITS; ++unit) {

                const auto &texture = m_state->textures[unit];
                if (!texture.texData) {

                    continue;
                }
                auto &tg = textures[textureCount++];
                tg.state = &texture;
                const auto &c1 = v1.texCoord[unit], &c2 = v2.texCoord[unit], &c3 = v3.texCoord[unit];
                tg.s = gradients.make(c1.x(), c2.x(), c3.x());
                tg.t = gradients.make(c1.y(), c2.y(), c3.y());
                if (!texture.is2D) {

                    tg.r = gradients.make(c1.z(), c2.z(), c3.z());
                }
                tg.usesPositionReciprocal = c1.w() == v1.posObj.w() &&
                    c2.w() == v2.posObj.w() && c3.w() == v3.posObj.w();
                if (!tg.usesPositionReciprocal) {

                    tg.q = gradients.make(c1.w(), c2.w(), c3.w());
                }
                else if (texture.is2D && texture.texParams.isUsingMipMapping) {

                    needsNeighborW = true;
                }
            }

#ifdef SWGL_STM32_TOP_DOWN
            const bool replace2D = !loadColor && !alphaTest && textureCount == 1 &&
                textures[0].state->is2D && textures[0].state->texEnv.mode == GL_REPLACE;
            const auto replaceFormat = replace2D ? textures[0].state->texData->format : TextureBaseFormat::Alpha;
            const bool canReplacePacked = replaceFormat != TextureBaseFormat::Alpha;
            const bool preservePrimaryAlpha = replaceFormat == TextureBaseFormat::RGB ||
                replaceFormat == TextureBaseFormat::Luminance;
#endif

            const int width = drawBuffer.getWidth();
            const int column = minX - drawBuffer.getMinX();
            uint32_t rowE0 = e0.start, rowE1 = e1.start, rowE2 = e2.start;
            for (int y = minY; y < maxY; y += 2, rowE0 += 2 * e0.dy, rowE1 += 2 * e1.dy, rowE2 += 2 * e2.dy) {

                uint32_t edge0 = rowE0, edge1 = rowE1, edge2 = rowE2;
                const auto offset = (y - drawBuffer.getMinY()) * width + 2 * column;
                auto *depth = drawBuffer.getDepth() + offset;
#ifdef SWGL_STM32_TOP_DOWN
                auto *bottomColor = drawBuffer.getColorRow(y) + column;
                auto *topColor = bottomColor - width;
#else
                auto *colorBuffer = drawBuffer.getColor() + offset;
#endif
                const float sampleY = static_cast<float>(y);
                for (int x = minX; x < maxX; x += 2, depth += 4) {

                    unsigned visible = e0.coverage(edge0) & e1.coverage(edge1) & e2.coverage(edge2);
                    edge0 += 2 * e0.dx;
                    edge1 += 2 * e1.dx;
                    edge2 += 2 * e2.dx;
                    if (!visible) {

                        continue;
                    }

                    const float sampleX = static_cast<float>(x);
                    uint32_t depths[4];
                    if (depthTest) {

                        const float zDelta = z.quadDelta(sampleX, sampleY);
                        for (unsigned pixel = 0; pixel < 4; ++pixel) {

                            const unsigned bit = 1u << pixel;
                            if (!(visible & bit)) {

                                continue;
                            }
                            const unsigned int candidate = roundToInt(clampUnit(z.at(zDelta, pixel)) * 16777215.0f);
                            if (!passesTest(depthFunction, candidate, depth[pixel])) {

                                visible &= ~bit;
                            }
                            else if (writeEarlyDepth) {

                                depth[pixel] = candidate;
                            }
                            else if (writeLateDepth) {

                                depths[pixel] = candidate;
                            }
                        }
                        if (!visible) {

                            continue;
                        }
                    }

                    // Three positions of the quad determine the texture footprint. Sample colors only for surviving pixels.
                    constexpr unsigned footprint = 0b1110;
                    const unsigned positions = visible | (needsNeighborW ? footprint : 0u);
                    const float wDelta = reciprocalW.quadDelta(sampleX, sampleY);
                    float w[4];
                    for (unsigned pixel = 0; pixel < 4; ++pixel) {

                        if (positions & (1u << pixel)) {

                            w[pixel] = 1.0f / reciprocalW.at(wDelta, pixel);
                        }
                    }

                    TextureCoordinates coordinates[SWGL_MAX_TEXTURE_UNITS][4];
                    TextureSampling samples[SWGL_MAX_TEXTURE_UNITS];
                    for (unsigned unit = 0; unit < textureCount; ++unit) {

                        const auto &tg = textures[unit];
                        const auto &texture = *tg.state;
                        const bool needsFootprint = texture.is2D && texture.texParams.isUsingMipMapping;
                        const unsigned samplePositions = visible | (needsFootprint ? footprint : 0u);
                        const float ds = tg.s.quadDelta(sampleX, sampleY);
                        const float dt = tg.t.quadDelta(sampleX, sampleY);
                        const float dr = texture.is2D ? 0.0f : tg.r.quadDelta(sampleX, sampleY);
                        const float dq = tg.usesPositionReciprocal ? 0.0f : tg.q.quadDelta(sampleX, sampleY);
                        auto &quad = coordinates[unit];
                        for (unsigned pixel = 0; pixel < 4; ++pixel) {

                            if (samplePositions & (1u << pixel)) {

                                const float reciprocal = tg.usesPositionReciprocal ? w[pixel] :
                                    1.0f / tg.q.at(dq, pixel);
                                quad[pixel] = {
                                    tg.s.at(ds, pixel) * reciprocal,
                                    tg.t.at(dt, pixel) * reciprocal,
                                    texture.is2D ? 0.0f : tg.r.at(dr, pixel) * reciprocal
                                };
                            }
                        }
                        samples[unit] = texture.texData->selectMipMaps(texture.texParams, quad);
                    }

#ifdef SWGL_STM32_TOP_DOWN
                    if (canReplacePacked && !samples[0].second) {

                        if (const auto samplePacked = packedSamplerFor(samples[0].sampler)) {

                            const auto &params = textures[0].state->texParams;
                            const float dAlpha = preservePrimaryAlpha ? alpha.quadDelta(sampleX, sampleY) : 0.0f;
                            for (unsigned pixel = 0; pixel < 4; ++pixel) {

                                if (visible & (1u << pixel)) {

                                    auto *row = pixel & 2 ? topColor : bottomColor;
                                    auto texel = samplePacked(*samples[0].first, params, coordinates[0][pixel]);
                                    if (preservePrimaryAlpha) {
                                        const uint32_t a = packColorChannel(alpha.at(dAlpha, pixel) * w[pixel]);
                                        texel = (texel & 0x00ffffff) | (a << 24);
                                    }
                                    row[x - minX + (pixel & 1)] = texel;
                                }
                            }
                            continue;
                        }
                    }
#endif

                    const float dAlpha = alpha.quadDelta(sampleX, sampleY);
                    const float dRed = red.colorDelta(sampleX, sampleY);
                    const float dGreen = green.colorDelta(sampleX, sampleY);
                    const float dBlue = blue.colorDelta(sampleX, sampleY);
                    for (unsigned pixel = 0; pixel < 4; ++pixel) {

                        if (!(visible & (1u << pixel))) {

                            continue;
                        }
                        const ARGBColor primary = {
                            alpha.at(dAlpha, pixel) * w[pixel],
                            red.at(dRed, pixel) * w[pixel],
                            green.at(dGreen, pixel) * w[pixel],
                            blue.at(dBlue, pixel) * w[pixel]
                        };
                        auto color = primary;
                        for (unsigned unit = 0; unit < textureCount; ++unit) {

                            const auto &texture = *textures[unit].state;
                            const auto &sample = samples[unit];
                            const auto &uv = coordinates[unit][pixel];
                            ARGBColor texel;
                            if (sample.sampler) {

                                texel = sample.sampler(*sample.first, texture.texParams, uv);
                                if (sample.second) {

                                    const auto next = sample.sampler(*sample.second, texture.texParams, uv);
                                    texel.a = interpolate(sample.blend, texel.a, next.a);
                                    texel.r = interpolate(sample.blend, texel.r, next.r);
                                    texel.g = interpolate(sample.blend, texel.g, next.g);
                                    texel.b = interpolate(sample.blend, texel.b, next.b);
                                }
                            }
                            else {

                                texel = texture.texData->sampleFace(uv);
                            }
                            applyTexture(color, texel, primary, texture.texEnv, texture.texData->format);
                        }
                        if (alphaTest && !passesTest(alphaFunction, color.a, alphaReference)) {

                            continue;
                        }
                        if (writeLateDepth) {

                            depth[pixel] = depths[pixel];
                        }

#ifdef SWGL_STM32_TOP_DOWN
                        auto *row = pixel & 2 ? topColor : bottomColor;
                        auto &target = row[x - minX + (pixel & 1)];
#else
                        auto &target = colorBuffer[2 * (x - minX) + pixel];
#endif
                        const uint32_t previous = loadColor ? target : 0u;
                        if (blend) {

                            color = blendColor(color, previous, sourceFactor, destinationFactor);
                        }
                        target = (packColor(color) & colorMask) | (previous & ~colorMask);
                    }
                }
            }
        }
        return true;
    }
}
