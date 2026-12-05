#pragma once

#ifndef SWGL_HEADLESS
#include <Windows.h>
#endif
#include "Defines.h"
#include <array>
#include "DrawBuffer.h"
#if !SWGL_USE_HARDWARE_GAMMA
#include "GammaRamp.h"
#endif

namespace SWGL {

#ifdef SWGL_HEADLESS
    struct SurfaceSize { int width, height; };
    using NativeSurface = const SurfaceSize *;
#else
    using NativeSurface = HDC;
#endif

    //
    // A drawing surface, composed of several DrawBuffer's
    //
    class DrawSurface {

    public:
        DrawSurface();
        ~DrawSurface() = default;

    public:
        void setSurface(NativeSurface surface);
#ifdef SWGL_HEADLESS
#ifdef SWGL_STM32_TOP_DOWN
        const unsigned int *getPixels() const { return m_buffer[0]->getColor(); }
#else
        const unsigned int *getPixels() const { return m_unswizzledColor.data(); }
#endif
        int getPixelStride() const { return m_storageWidth; }
#else
        HDC getHDC() { return m_hdc; }
#endif
        int getWidth() const { return m_width; }
        int getHeight() const { return m_height; }

    public:
        DrawBufferPtr getBuffer(int threadIdx) { return m_buffer[threadIdx]; }
        int getBufferWidth() { return m_bufferWidth; }
        int getBufferHeight() { return m_bufferHeight; }
        int getNumBuffersInX() { return m_numBuffersInX; }
        int getNumBuffersInY() { return m_numBuffersInY; }

    public:
        void swap();

    private:
        void resize(int width, int height);
#ifndef SWGL_HEADLESS
        void updateDimensions();
#endif

    #if !SWGL_USE_HARDWARE_GAMMA
    public:
        static GammaRamp &getGammaRamp() {
        
            return m_gammaRamp;
        }

    private:
        static GammaRamp m_gammaRamp;
    #endif

    private:
#ifndef SWGL_HEADLESS
        HWND m_hWnd;
        HDC m_hdc;
        BITMAPINFO m_bmi;
#endif
        int m_storageWidth = 0;
        int m_storageHeight = 0;
        int m_width;
        int m_height;

    private:
#ifndef SWGL_STM32_TOP_DOWN
        ColorBuffer m_unswizzledColor;
#endif

    private:
        int m_numBuffersInX;
        int m_numBuffersInY;
        int m_bufferWidth;
        int m_bufferHeight;
        std::array<DrawBufferPtr, SWGL_NUM_DRAW_THREADS> m_buffer;
    };
}

