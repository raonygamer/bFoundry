#pragma once
#include "CursorBitmap.hpp"
#include <blackout/ModAPI.hpp>
#include <mutex>

namespace presentation
{
    class MenuCursor
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();

    private:
        static MenuCursor s_Instance;
        std::mutex m_Mutex;
        CursorBitmap m_Image;
        void* m_Cursor{};
        std::uint32_t m_FrameHeight{};
        bool apply(std::uint32_t height);
    };
}
