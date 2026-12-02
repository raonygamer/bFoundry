#include "MenuCursor.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <blackout/WindowCursor.hpp>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <utility>
#include <windows.h>

namespace presentation
{
    MenuCursor MenuCursor::s_Instance;

    bool MenuCursor::start(const blackout::ModAPI& api)
    {
        static constexpr blackout::WindowCursor s_Appearance{ [](std::uint32_t height)
        {
            return s_Instance.apply(height);
        } };
        const auto assets = std::filesystem::path(reinterpret_cast<const char8_t*>(api.Directory)) / "assets";
        for (const auto& directory : { mods::modsDirectory().parent_path(), assets })
            for (const auto name : { L"cursor.png", L"cursor.dds" })
            {
                const auto path = directory / name;
                std::error_code error;
                if (!std::filesystem::is_regular_file(path, error))
                    continue;
                if (s_Instance.m_Image.load(path))
                    return api.publishService(blackout::WindowCursorService, &s_Appearance);
                api.log("Could not decode cursor artwork");
            }
        return true;
    }

    bool MenuCursor::apply(std::uint32_t height)
    {
        std::lock_guard lock(m_Mutex);
        if (height != m_FrameHeight)
        {
            const auto cursor = static_cast<HCURSOR>(m_Image.createCursor(height));
            if (cursor)
                SetCursor(cursor);
            else
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
            if (const auto previous = std::exchange(m_Cursor, cursor))
                DestroyCursor(static_cast<HCURSOR>(previous));
            m_FrameHeight = height;
        }
        else if (m_Cursor)
            SetCursor(static_cast<HCURSOR>(m_Cursor));
        return m_Cursor != nullptr;
    }

    void MenuCursor::stop()
    {
        auto& self = s_Instance;
        std::lock_guard lock(self.m_Mutex);
        if (const auto cursor = static_cast<HCURSOR>(std::exchange(self.m_Cursor, nullptr)))
        {
            if (GetCursor() == cursor)
                SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
            DestroyCursor(cursor);
        }
        self.m_FrameHeight = 0;
        self.m_Image = {};
    }
}
