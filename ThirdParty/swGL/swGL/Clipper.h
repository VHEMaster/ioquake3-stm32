#pragma once

namespace SWGL {

    //
    // Performs the clipping of triangles
    //
    class Clipper {

    public:
        Clipper();
        ~Clipper() = default;

    public:
        bool clipTriangles(TriangleList &triangles);
        static unsigned int frustumClipcode(const Vertex &v) {

            unsigned int clipCode = Clipcode::None;
            if (v.posProj.x() < -v.posProj.w()) { clipCode |= Clipcode::Left; }
            if (v.posProj.x() >  v.posProj.w()) { clipCode |= Clipcode::Right; }
            if (v.posProj.y() < -v.posProj.w()) { clipCode |= Clipcode::Bottom; }
            if (v.posProj.y() >  v.posProj.w()) { clipCode |= Clipcode::Top; }
            if (v.posProj.z() < -v.posProj.w()) { clipCode |= Clipcode::Far; }
            if (v.posProj.z() >  v.posProj.w()) { clipCode |= Clipcode::Near; }
            return clipCode;
        }
        void clipTriangle(Triangle &t, unsigned int clipcode, TriangleList &out);

    public:
        void setUserPlaneEquation(unsigned int index, Vector planeEq);
        void setUserPlaneEnable(unsigned int index, bool isEnabled);
        Vector getUserPlaneEquation(unsigned int index);
        bool isUserPlaneEnabled(unsigned int index);
        bool isAnyUserPlaneEnabled();

    private:
        enum Clipcode : unsigned int {

            // Frustum
            None = 0U,
            Near = 1U,
            Far = 2U,
            Top = 4U,
            Bottom = 8U,
            Right = 16U,
            Left = 32U,
            All = 63U,

            // User defined
            User = 64U
        };

        static constexpr unsigned int OFFSET_USER_PLANES = 6U;

    private:
        Vector m_clipPlaneEqs[6 + SWGL_MAX_CLIP_PLANES];
        unsigned int m_userPlaneEnableMask;
#ifdef SWGL_SYNC_DRAW
        TriangleList m_clippedTriangles;
        std::vector<Vertex> m_clipVertices[2];
#endif
    };
}
