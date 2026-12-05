#include <cmath>
#include <cstddef>
#include "Context.h"
#include "VertexPipeline.h"

namespace SWGL {

    VertexPipeline::VertexPipeline()
    
        : m_isInsideGLBegin(false),
          m_vertexDataArray(m_matrixStack, m_texCoordGen) {

        setNormal(Vector(0.0f, 0.0f, 1.0f, 0.0f));
        setPrimaryColor(Vector(1.0f, 1.0f, 1.0f, 1.0f));
        for (auto i = 0U; i < SWGL_MAX_TEXTURE_UNITS; i++) {

            setTexCoord(i, Vector(0.0f, 0.0f, 0.0f, 1.0f));
        }
    }



    void VertexPipeline::begin(GLenum primitiveType) {

        m_primitiveType = primitiveType;
        m_isInsideGLBegin = true;
    }

    void VertexPipeline::end() {

        bool flipFlop = true;

        switch (m_primitiveType) {

        case GL_POINTS:
            LOG("Unimplemented primitive type: GL_POINTS");
            break;

        case GL_LINE_LOOP:
            if (m_vertices.size() < 2U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 1; i <= n; i++) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = i == n ? m_vertices[0] : m_vertices[i + 1];
                
                addLine(v1, v2);
            }
            break;

        case GL_LINE_STRIP:
            if (m_vertices.size() < 2U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 1; i < n; i++) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];

                addLine(v1, v2);
            }
            break;

        case GL_LINES:
            if (m_vertices.size() < 2U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 1; i < n; i += 2) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];

                addLine(v1, v2);
            }
            break;

        case GL_TRIANGLES:
            if (m_vertices.size() < 3U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 2; i < n; i += 3) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];
                Vertex &v3 = m_vertices[i + 2];

                addTriangle(v1, v2, v3);
            }
            break;

        case GL_TRIANGLE_STRIP:
            if (m_vertices.size() < 3U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 2; i < n; i++) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];
                Vertex &v3 = m_vertices[i + 2];

                if (flipFlop)
                    addTriangle(v1, v2, v3);
                else
                    addTriangle(v1, v3, v2);

                flipFlop ^= true;
            }
            break;

        case GL_TRIANGLE_FAN:
        case GL_POLYGON:
            if (m_vertices.size() < 3U) { break; }
            for (std::size_t i = 1, n = m_vertices.size() - 1; i < n; i++) {

                Vertex &v1 = m_vertices[0];
                Vertex &v2 = m_vertices[i];
                Vertex &v3 = m_vertices[i + 1];

                addTriangle(v1, v2, v3);
            }
            break;

        case GL_QUADS:
            if (m_vertices.size() < 4U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 3; i < n; i += 4) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];
                Vertex &v3 = m_vertices[i + 2];
                Vertex &v4 = m_vertices[i + 3];

                addTriangle(v1, v2, v3);
                addTriangle(v3, v4, v1);
            }
            break;

        case GL_QUAD_STRIP:
            if (m_vertices.size() < 4U) { break; }
            for (std::size_t i = 0, n = m_vertices.size() - 3; i < n; i += 2) {

                Vertex &v1 = m_vertices[i];
                Vertex &v2 = m_vertices[i + 1];
                Vertex &v3 = m_vertices[i + 2];
                Vertex &v4 = m_vertices[i + 3];

                addTriangle(v1, v2, v4);
                addTriangle(v4, v2, v3);
            }
            break;
        }

        if (!m_triangles.empty()) {
        
            drawTriangles();
            m_triangles.clear();
        }
        m_vertices.clear();

        m_isInsideGLBegin = false;
    }

    void VertexPipeline::addTriangle(Vertex &v1, Vertex &v2, Vertex &v3) {

        if (m_culling.isTriangleVisible(v1, v2, v3)) {
        
            m_triangles.emplace_back(v1, v2, v3);
        }
    }

    void VertexPipeline::addLine(Vertex &v1, Vertex &v2) {

        // Get the reciprocal viewport scaling factor
        float rcpViewportScaleX = 2.0f / static_cast<float>(m_viewport.getWidth());
        float rcpViewportScaleY = 2.0f / static_cast<float>(m_viewport.getHeight());

        // Calculate the lines normal n = normalize(-dx, dy)
        float nx = -((v2.posProj.y() / v2.posProj.w()) - (v1.posProj.y() / v1.posProj.w()));
        float ny =  ((v2.posProj.x() / v2.posProj.w()) - (v1.posProj.x() / v1.posProj.w()));
        float rcpLength = 1.0f / std::sqrt(nx * nx + ny * ny);
        nx *= rcpLength;
        ny *= rcpLength;

        // Scale normal according to the width of the line
        float halfLineWidth = 1.0f * 0.5f;
        nx *= halfLineWidth;
        ny *= halfLineWidth;

        // Now create the vertices that define two triangles which are used to draw the line
        Vertex v[] { v1, v1, v2, v2 };

        v[0].posProj.x() += ( nx * v1.posProj.w()) * rcpViewportScaleX;
        v[0].posProj.y() += ( ny * v1.posProj.w()) * rcpViewportScaleY;
        v[1].posProj.x() += (-nx * v1.posProj.w()) * rcpViewportScaleX;
        v[1].posProj.y() += (-ny * v1.posProj.w()) * rcpViewportScaleY;

        v[2].posProj.x() += ( nx * v2.posProj.w()) * rcpViewportScaleX;
        v[2].posProj.y() += ( ny * v2.posProj.w()) * rcpViewportScaleY;
        v[3].posProj.x() += (-nx * v2.posProj.w()) * rcpViewportScaleX;
        v[3].posProj.y() += (-ny * v2.posProj.w()) * rcpViewportScaleY;

        addTriangle(v[0], v[1], v[2]);
        addTriangle(v[2], v[1], v[3]);
    }



    void VertexPipeline::setPrimaryColor(const Vector &color) {

        m_vertexState.colorPrimary = color;
    }

    void VertexPipeline::setTexCoord(unsigned int index, const Vector &texCoord) {

        m_vertexState.texCoord[index] = texCoord;
    }

    void VertexPipeline::setNormal(const Vector &normal) {

        m_vertexState.normal = normal * m_matrixStack.getModelViewMatrix();
    }

    void VertexPipeline::setPosition(const Vector &position) {

        m_vertexState.posObj = position;
        m_vertexState.posEye = m_vertexState.posObj * m_matrixStack.getModelViewMatrix();
        m_vertexState.posProj = m_vertexState.posEye * m_matrixStack.getProjectionMatrix();
    }

    void VertexPipeline::addVertex() {

        // TODO: Only execute this if needed
        for (auto i = 0U; i < SWGL_MAX_TEXTURE_UNITS; i++) {

            if (m_texCoordGen.isEnabled(i)) {

                m_texCoordGen.generate(m_vertexState, i);
            }

            m_vertexState.texCoord[i] = m_vertexState.texCoord[i] * m_matrixStack.getTextureMatrix(i);
        }

        m_vertices.emplace_back(m_vertexState);
    }



    void VertexPipeline::setArrayElement(unsigned int idx) {

        // Color
        if (m_vertexDataArray.isVertexColorEnabled()) {

            setPrimaryColor(m_vertexDataArray.getVertexColor(idx));
        }

        // Normal
        if (m_vertexDataArray.isVertexNormalEnabled()) {

            setNormal(m_vertexDataArray.getVertexNormal(idx));
        }

        // Texture coordinates
        for (auto texUnit = 0U; texUnit < SWGL_MAX_TEXTURE_UNITS; texUnit++) {

            if (m_vertexDataArray.isVertexTexCoordEnabled(texUnit)) {

                setTexCoord(texUnit, m_vertexDataArray.getVertexTexCoord(idx, texUnit));
            }
        }

        // Position
        if (m_vertexDataArray.isVertexPositionEnabled()) {

            setPosition(m_vertexDataArray.getVertexPosition(idx));
            addVertex();
        }
    }



    void VertexPipeline::drawIndexedArrayElements(GLenum mode, unsigned int count, GLenum type, const GLvoid *indices) {

        if (m_vertexDataArray.isVertexPositionEnabled()) {

            begin(mode); {

                // TODO: Figure something else out as this isn't a good solution
                IndexSupplier supplier;
                switch (type) {

                case GL_UNSIGNED_BYTE:
                    supplier = [&idx = indices] (unsigned int i) {

                        return static_cast<unsigned int>(reinterpret_cast<const unsigned char *>(idx)[i]);
                    };
                    break;

                case GL_UNSIGNED_SHORT:
                    supplier = [&idx = indices](unsigned int i) {

                        return static_cast<unsigned int>(reinterpret_cast<const unsigned short *>(idx)[i]);
                    };
                    break;

                case GL_UNSIGNED_INT:
                    if (mode == GL_TRIANGLES) {

                        const auto *triangleIndices = static_cast<const GLuint *>(indices);
                        auto state = m_vertexState;
                        m_vertexDataArray.resetTransformCache();
#ifdef SWGL_SYNC_DRAW
                        const bool useIndexBuffer = !m_lighting.isEnabled() && !m_clipper.isAnyUserPlaneEnabled();
                        for (auto &projected : m_projectedVertices) {

                            projected.index = Vertex::NoSourceIndex;
                        }
#endif
                        const auto fetch = [&](GLuint index) -> Vertex & {
                            auto &vertex = m_vertexDataArray.fetchVertex(state, index);
#ifdef SWGL_SYNC_DRAW
                            vertex.sourceIndex = index;
#endif
                            return vertex;
                        };
                        const auto submitTriangle = [&](Vertex &first, Vertex &second, Vertex &third) {
#ifdef SWGL_SYNC_DRAW
                            if (useIndexBuffer) {
                                appendRasterTriangle(first, second, third);
                                return;
                            }
#endif
                            addTriangle(first, second, third);
                        };
                        for (unsigned int i = 0; i < count / 3; ++i, triangleIndices += 3) {

                            const GLuint a = triangleIndices[0], b = triangleIndices[1], c = triangleIndices[2];
                            if ((a & 31) == (b & 31) || (a & 31) == (c & 31) || (b & 31) == (c & 31)) {

                                // A later fetch can replace a cache entry used by this triangle.
                                auto first = fetch(a);
                                auto second = fetch(b);
                                auto &third = fetch(c);
                                submitTriangle(first, second, third);
                            }
                            else {

                                auto &first = fetch(a);
                                auto &second = fetch(b);
                                auto &third = fetch(c);
                                submitTriangle(first, second, third);
                            }
                        }
#ifdef SWGL_SYNC_DRAW
                        if (useIndexBuffer) {

                            if (!m_rasterIndices.empty()) {
                                Context::getCurrentContext()->getRenderer().drawTriangles(m_triangles, &m_vertices, &m_rasterIndices);
                                m_rasterIndices.clear();
                            }
                            m_vertices.clear();
                        }
#endif
                    }
                    else {
                        m_vertexDataArray.fetchVertices(m_vertexState, m_vertices, 0U, count,
                            [indices](unsigned int i) { return static_cast<const GLuint *>(indices)[i]; });
                    }
                    end();
                    return;
                }

                m_vertexDataArray.fetchVertices(

                    m_vertexState,
                    m_vertices,
                    0U,
                    count,
                    supplier
                );
            }
            end();
        }
    }

    void VertexPipeline::drawArrayElements(GLenum mode, unsigned int first, unsigned int count) {

        if (m_vertexDataArray.isVertexPositionEnabled()) {

            begin(mode); {

                m_vertexDataArray.fetchVertices(

                    m_vertexState,
                    m_vertices,
                    first,
                    count,
                    [] (unsigned int i) { return i; }
                );
            }
            end();
        }
    }



#ifdef SWGL_SYNC_DRAW
    Vector VertexPipeline::projectVertex(const Vertex &vertex) {

        const auto index = vertex.sourceIndex;
        auto &cached = m_projectedVertices[index & 31u];
        if (index != Vertex::NoSourceIndex && cached.index == index) {

            return cached.position;
        }

        const auto &proj = vertex.posProj;
        const float rhw = 1.0f / proj.w();
        Vector position(proj.x() * rhw, proj.y() * rhw, proj.z() * rhw, rhw);
        m_viewport.transform(position);
        if (index != Vertex::NoSourceIndex) {

            cached.index = index;
            cached.position = position;
            cached.rasterIndex = Vertex::NoSourceIndex;
        }
        return position;
    }

    void VertexPipeline::appendRasterTriangle(Vertex &first, Vertex &second, Vertex &third) {

        if (!m_culling.isTriangleVisible(first, second, third)) {
            return;
        }

        const auto a = Clipper::frustumClipcode(first);
        const auto b = Clipper::frustumClipcode(second);
        const auto c = Clipper::frustumClipcode(third);
        const auto planes = a | b | c;
        if (!planes) {
            appendRasterVertex(first);
            appendRasterVertex(second);
            appendRasterVertex(third);
        }
        else if (!(a & b & c)) {
            Triangle triangle(first, second, third);
            m_clipper.clipTriangle(triangle, planes, m_triangles);
            for (const auto &clipped : m_triangles) {
                for (const auto &vertex : clipped.v) {
                    appendRasterVertex(vertex);
                }
            }
            m_triangles.clear();
        }
    }

    void VertexPipeline::appendRasterVertex(const Vertex &vertex) {

        const auto index = vertex.sourceIndex;
        auto &cached = m_projectedVertices[index & 31u];
        if (index != Vertex::NoSourceIndex && cached.index == index &&
            cached.rasterIndex != Vertex::NoSourceIndex) {

            m_rasterIndices.push_back(cached.rasterIndex);
            return;
        }

        const auto rasterIndex = static_cast<unsigned int>(m_vertices.size());
        m_rasterIndices.push_back(rasterIndex);
        auto &raster = m_vertices.emplace_back(vertex);
        raster.posObj = projectVertex(vertex);
        const auto rhw = raster.posObj.w();
        raster.colorPrimary *= rhw;
        raster.colorSecondary *= rhw;
        for (auto &texCoord : raster.texCoord) {
            texCoord *= rhw;
        }
        if (index != Vertex::NoSourceIndex) {
            cached.rasterIndex = rasterIndex;
        }
    }

#endif

    void VertexPipeline::drawTriangles() {

        if (m_lighting.isEnabled()) {

            m_lighting.calculateLighting(m_triangles);
        }

        if (m_clipper.clipTriangles(m_triangles)) {

            for (auto &t : m_triangles) {

                for (auto &v : t.v) {

#ifdef SWGL_SYNC_DRAW
                    v.posObj = projectVertex(v);
                    const float rhw = v.posObj.w();
#else
                    auto &proj = v.posProj;
                    auto &raster = v.posObj;

                    // Perspective division
                    auto rhw = 1.0f / proj.w();

                    raster.w() = rhw;
                    raster.z() = proj.z() * rhw;
                    raster.y() = proj.y() * rhw;
                    raster.x() = proj.x() * rhw;
                    m_viewport.transform(raster);
#endif

                    v.colorPrimary *= rhw;
                    v.colorSecondary *= rhw;
                    for (auto &texCoord : v.texCoord) {

                        texCoord *= rhw;
                    }

                }
            }

            Context::getCurrentContext()->getRenderer().drawTriangles(m_triangles);
        }
    }
}
