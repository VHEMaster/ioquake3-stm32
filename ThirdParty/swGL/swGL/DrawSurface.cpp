#include <memory>
#include <algorithm>
#include <cstring>
#include "Defines.h"
#include "DrawSurface.h"

namespace SWGL {

#if !SWGL_USE_HARDWARE_GAMMA
    GammaRamp DrawSurface::m_gammaRamp;
#endif

    DrawSurface::DrawSurface()

        : m_width(0),
          m_height(0) {

        // Calculate how often the drawing buffer can be subdivided with respect
        // to the number of drawing threads
        int numSubDivX = 1, numSubDivY = 1;
        for (int n = SWGL_NUM_DRAW_THREADS; n > 1; ) {

            numSubDivX++; n >>= 1;
            if (n == 1) break;
            numSubDivY++; n >>= 1;
        }
        m_numBuffersInX = 1 << (numSubDivX - 1);
        m_numBuffersInY = 1 << (numSubDivY - 1);

        // Initialize drawing buffer
        for (auto i = 0U; i < SWGL_NUM_DRAW_THREADS; i++) {

            m_buffer[i] = std::make_shared<DrawBuffer>();
        }
    }



    void DrawSurface::setSurface(NativeSurface surface) {
#ifdef SWGL_HEADLESS
        resize(surface->width, surface->height);
#else
        m_hdc = surface;
        m_hWnd = WindowFromDC(surface);
        updateDimensions();
#endif
    }

#ifndef SWGL_HEADLESS
    void DrawSurface::updateDimensions() {

        // Try to figure out the actual window size
        RECT r;
        GetClientRect(m_hWnd, &r);

        resize(static_cast<int>(r.right - r.left), static_cast<int>(r.bottom - r.top));
    }
#endif

    void DrawSurface::resize(int width, int height) {

        // Resize the drawing surface if needed
        if (width != m_width || height != m_height) {

            m_width = width;
            m_height = height;

            // Make sure that the surface can be evenly divided between the buffers
            // This works if width and height (because DrawBuffer::unswizzle relies on it)
            // and the quotient of width/height and m_numBuffersInX/m_numBuffersInY
            // are a multiple of two (because CommandDrawTriangle::execute and maybe
            // some other methods i can't remember rely on it).
            width = std::max((width + 1) & ~1, m_numBuffersInX * 2);
            while (((width / m_numBuffersInX) & 1) != 0) { width += 2; }
            height = std::max((height + 1) & ~1, m_numBuffersInY * 2);
            while (((height / m_numBuffersInY) & 1) != 0) { height += 2; }

            m_storageWidth = width;
            m_storageHeight = height;
#ifdef SWGL_STM32_TOP_DOWN
            static_assert(SWGL_NUM_DRAW_THREADS == 1, "The STM32 surface requires a single color buffer");
#else
            // Init storage in which the unswizzled color buffer gets written into
            m_unswizzledColor.resize(width * height);
#endif

#ifndef SWGL_HEADLESS
            // Setup bitmap info structure which is needed for SetDIBitsToDevice()
            memset(&m_bmi, 0, sizeof(BITMAPINFO));
            m_bmi.bmiHeader.biSize = sizeof(BITMAPINFO);
            m_bmi.bmiHeader.biWidth = width;
            m_bmi.bmiHeader.biHeight = height;
            m_bmi.bmiHeader.biPlanes = 1;
            m_bmi.bmiHeader.biBitCount = 32;
            m_bmi.bmiHeader.biCompression = BI_RGB;
#endif

            // Initialize the buffer for each drawing thread
            m_bufferWidth = width / m_numBuffersInX;
            m_bufferHeight = height / m_numBuffersInY;

            for (int y = 0, idx = 0; y < m_numBuffersInY; y++) {

                for (int x = 0; x < m_numBuffersInX; x++) {

                    auto minX = x * m_bufferWidth;
                    auto minY = y * m_bufferHeight;
                    auto maxX = x < m_numBuffersInX ? minX + m_bufferWidth : width;
                    auto maxY = y < m_numBuffersInY ? minY + m_bufferHeight : height;

                    m_buffer[idx]->resize(minX, minY, maxX, maxY);
                    m_buffer[idx]->clearColor(0, minX, minY, maxX, maxY);
                    m_buffer[idx]->clearDepth(0, minX, minY, maxX, maxY);

                    idx++;
                }
            }
        }
    }



    void DrawSurface::swap() {
#ifndef SWGL_STM32_TOP_DOWN
        // Unswizzle color buffer
        auto width = m_storageWidth;
        auto dst = m_unswizzledColor.data();

        for (auto &buffer : m_buffer) {

            buffer->unswizzleColor(dst, width);
        }

#if !SWGL_USE_HARDWARE_GAMMA
        // Software emulated gamma correction
        m_gammaRamp.correct(

            m_unswizzledColor.data(), m_unswizzledColor.size()
        );
#endif

#ifndef SWGL_HEADLESS
        auto height = m_storageHeight;
        // Blit pixels to device
        SetDIBitsToDevice(

            m_hdc,
            0, 0,
            width, height,
            0, 0,
            height - m_height, m_height,
            reinterpret_cast<void *>(dst),
            &m_bmi,
            DIB_RGB_COLORS
        );

        // Update hdc dimensions
        updateDimensions();
#endif
#endif
    }
}

