#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <cstring>

extern "C" {
#include "board_console.h"
#include "board_platform.h"
}

#include "OpenGL.h"
#include "Portable.h"
#include "stm32h7xx.h"

namespace {
    constexpr unsigned int width = 400;
    constexpr unsigned int height = 240;
    constexpr unsigned int scale = 2;
    constexpr unsigned int frameMilliseconds = 33;
    static_assert(width * scale == 800 && height * scale == 480);

    bool heapReady;
    std::size_t heapUsed;

    uint16_t rgb565(uint32_t color) {
        return static_cast<uint16_t>(((color >> 8) & 0xf800U) |
                                     ((color >> 5) & 0x07e0U) |
                                     ((color >> 3) & 0x001fU));
    }

    void present() {
        int stride;
        const unsigned int *source = swgl_present(&stride);
        if (!source) {
            return;
        }

        uint16_t scanline[width * scale];
        auto *destination = reinterpret_cast<uint8_t *>(board_framebuffer.pixels);
        for (unsigned int y = 0; y < height; y++) {
            const unsigned int *row = source + (height - 1U - y) * stride;
            for (unsigned int x = 0; x < width; x++) {
                const uint16_t color = rgb565(row[x]);
                scanline[x * scale] = color;
                scanline[x * scale + 1U] = color;
            }
            for (unsigned int repeat = 0; repeat < scale; repeat++) {
                std::memcpy(destination, scanline, sizeof(scanline));
                destination += board_framebuffer.pitch_bytes;
            }
        }
        __DSB();
    }
}

extern "C" void *_sbrk(std::ptrdiff_t increment) {
    if (!heapReady ||
        increment < -static_cast<std::ptrdiff_t>(heapUsed) ||
        increment > static_cast<std::ptrdiff_t>(board_game_memory.size - heapUsed)) {
        errno = ENOMEM;
        return reinterpret_cast<void *>(-1);
    }

    auto *const previous = static_cast<uint8_t *>(board_game_memory.base) + heapUsed;
    heapUsed = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(heapUsed) + increment);
    return previous;
}

extern "C" void board_swgl_demo(void) {
    if (board_framebuffer.width != width * scale || board_framebuffer.height != height * scale) {
        std::puts("swGL: unexpected LCD size.");
        return;
    }
    heapReady = true;
    if (!swgl_open(width, height)) {
        std::puts("swGL: could not create context.");
        return;
    }

    glDrv_glViewport(0, 0, width, height);
    glDrv_glClearColor(0.025f, 0.035f, 0.065f, 1.0f);
    glDrv_glMatrixMode(GL_PROJECTION);
    glDrv_glLoadIdentity();
    glDrv_glOrtho(-1.0, 1.0, -0.6, 0.6, -1.0, 1.0);
    glDrv_glMatrixMode(GL_MODELVIEW);

    board_console_stop();
    const uint32_t start = board_milliseconds();
    for (;;) {
        const uint32_t frameStart = board_milliseconds();
        const uint32_t elapsed = frameStart - start;
        const float angle = static_cast<float>(elapsed % 4000U) * 0.09f;
        const uint32_t travel = elapsed % 5000U;
        const float x = -0.60f + static_cast<float>(travel < 2500U ? travel : 5000U - travel) * 0.00048f;

        glDrv_glClear(GL_COLOR_BUFFER_BIT);
        glDrv_glLoadIdentity();
        glDrv_glTranslatef(x, 0.0f, 0.0f);
        glDrv_glRotatef(angle, 0.0f, 0.0f, 1.0f);
        glDrv_glBegin(GL_TRIANGLES);
        glDrv_glColor3f(1.0f, 0.20f, 0.20f);
        glDrv_glVertex2f(-0.28f, -0.22f);
        glDrv_glColor3f(0.20f, 1.0f, 0.30f);
        glDrv_glVertex2f(0.28f, -0.22f);
        glDrv_glColor3f(0.30f, 0.50f, 1.0f);
        glDrv_glVertex2f(0.0f, 0.32f);
        glDrv_glEnd();
        present();

        while (board_milliseconds() - frameStart < frameMilliseconds) {
            __WFI();
        }
    }
}
