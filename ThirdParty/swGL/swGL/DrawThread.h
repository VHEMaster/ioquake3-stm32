#pragma once

#ifndef SWGL_HEADLESS
#include <condition_variable>
#include <thread>
#include <mutex>
#endif
#include <memory>
#include "Defines.h"
#include "DrawBuffer.h"
#include "CommandBase.h"
#ifndef SWGL_HEADLESS
#include "LockFreeQueue.h"
#endif

namespace SWGL {
    
    // Forward declarations
    class DrawThread;

    // Type aliases
    using DrawThreadPtr = std::unique_ptr<DrawThread>;

    //
    // Implements the drawing thread which executes commands from the renderer
    //
    class DrawThread {

    public:
#ifdef SWGL_HEADLESS
        explicit DrawThread(DrawBufferPtr drawBuffer) : m_drawBuffer(std::move(drawBuffer)) {}
#else
        DrawThread(DrawBufferPtr drawBuffer);
#endif
        ~DrawThread() = default;

    public:
#ifdef SWGL_HEADLESS
        void start() {}
        void join() {}
        void addCommand(CommandPtr command) { command->execute(this); }
#else
        void start();
        void join();

    private:
        void run();

    public:
        void addCommand(CommandPtr command);
#endif
        DrawBuffer &getDrawBuffer() { return *m_drawBuffer; }

    private:
#ifndef SWGL_HEADLESS
        int m_workloadEstimate;
        bool m_isWorkAvailable;
        std::condition_variable m_workAvailable;
        std::mutex m_mutex;
        LockFreeQueue<CommandPtr, SWGL_COMMAND_QUEUE_SIZE> m_commandQueue;
        std::thread m_thread;
#endif

    private:
        DrawBufferPtr m_drawBuffer;
    };
}

