#pragma once

#include <cstdio>
#include "Defines.h"
#ifndef SWGL_HEADLESS
#include <mutex>
#endif

#if !defined(SWGL_HEADLESS) && (defined(_DEBUG) || SWGL_ENABLE_LOGGING)
#define LOG(FMT, ...) SWGL::Log::getInstance().printf("[%s:%d, %s] " FMT "\n", __FILE__, __LINE__, __FUNCTION__, ## __VA_ARGS__)
#else
#define LOG(FMT, ...) (void)0
#endif

namespace SWGL {

    //
    // Implementation of a simple data logger
    //
    class Log {

    public:
        ~Log();

        static Log &getInstance();
        void printf(const char *fmt, ...);

    private:
        Log();

    private:
        FILE *m_file;
#ifndef SWGL_HEADLESS
        std::mutex m_mutex;
#endif

    private:
        static constexpr const char *LOG_FILENAME = "swGL.log";
        static constexpr size_t LOG_BUFFERSIZE = 8192U;
    };
}

