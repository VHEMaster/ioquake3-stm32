#include <cstring>

#include "Context.h"
#include "Portable.h"

static_assert(sizeof(unsigned int) == 4, "swGL pixels must be 32-bit");

namespace {
    SWGL::ContextID contextId;
}

int swgl_open(int width, int height) {
    if (contextId || width < 2 || height < 2 || width > 8192 || height > 8192) {
        return 0;
    }
    const SWGL::SurfaceSize surface{width, height};
    contextId = SWGL::Context::createContext(&surface);
    SWGL::Context::setCurrentContext(SWGL::Context::getContext(contextId), &surface);
    return 1;
}

void swgl_close(void) {
    if (contextId) {
        SWGL::Context::deleteContext(contextId);
        contextId = 0;
    }
}

const unsigned int *swgl_present(int *stride) {
    const auto &context = SWGL::Context::getCurrentContext();
    if (!context || !stride) {
        return nullptr;
    }
    auto &renderer = context->getRenderer();
    renderer.swapBuffers();
    auto &surface = renderer.getDrawSurface();
    *stride = surface.getPixelStride();
    return surface.getPixels();
}

const void *swgl_get_proc(const char *name) {
    if (!name) {
        return nullptr;
    }

    static const struct {
        const char *name;
        const void *address;
    } procedures[] = {
#define SWGL_ENTRY(name, function) {#name, ADDRESS_OF(function)},
#include "PortableEntries.inc"
#undef SWGL_ENTRY
    };
    for (const auto &procedure : procedures) {
        if (std::strcmp(name, procedure.name) == 0) {
            return procedure.address;
        }
    }
    const auto &context = SWGL::Context::getCurrentContext();
    return context ? context->getLibProcedure(name) : nullptr;
}
