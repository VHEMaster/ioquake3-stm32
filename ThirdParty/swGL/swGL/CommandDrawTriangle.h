#pragma once

#include "CommandBase.h"

namespace SWGL {

    //
    // The state that is needed in order to rasterize and shade triangles
    //
    struct TriangleDrawCallState {

#ifndef SWGL_SYNC_DRAW
        TriangleList triangles;
#endif

        Scissor scissor;
        PolygonOffset polygonOffset;
        DepthTesting depthTesting;
        AlphaTesting alphaTesting;
        Blending blending;
        ColorMask colorMask;
        bool deferedDepthWrite;

        struct TextureState {

            TextureDataPtr texData;
            TextureParameter texParams;
            TextureEnvironment texEnv;
#ifdef SWGL_SYNC_DRAW
            bool is2D;
#endif

        } textures[SWGL_MAX_TEXTURE_UNITS];
    };

#ifndef SWGL_SYNC_DRAW
    using TriangleDrawCallStatePtr = std::shared_ptr<TriangleDrawCallState>;
#endif

    //
    // Draw triangle(s) command
    //
    class CommandDrawTriangle : public CommandBase {

    public:
#ifdef SWGL_SYNC_DRAW
        CommandDrawTriangle(TriangleDrawCallState &state, TriangleList &triangles)

            : m_state(&state),
              m_triangles(triangles) {

        }
#else
        CommandDrawTriangle(TriangleDrawCallStatePtr state, std::vector<int> &indices)

            : m_state(state),
              m_indices(std::move(indices)) {

        }

        int getWorkLoadEstimate() {

            // TODO: This really isn't a good estimation, but better than nothing :)
            return m_indices.size();
        }

#endif
        ~CommandDrawTriangle() = default;
        bool execute(DrawThread *thread) override;

    private:
#ifdef SWGL_SYNC_DRAW
        TriangleDrawCallState *m_state;
        TriangleList &m_triangles;
#else
        TriangleDrawCallStatePtr m_state;
        std::vector<int> m_indices;
#endif
    };
}
