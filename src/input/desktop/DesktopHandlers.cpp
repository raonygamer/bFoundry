#include "DesktopHandlers.hpp"
#include <blackout/InputCapture.hpp>
#include <blackout/KeyboardShortcut.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/WindowCursor.hpp>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace input
{
    const blackout::ServiceDirectory* DesktopHandlers::s_Directory{};
    const blackout::ModAPI* DesktopHandlers::s_API{};

    bool DesktopHandlers::start(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::ServiceDirectory> directory(api, blackout::ServiceDirectoryService);
        if (!directory)
            return false;
        s_Directory = &*directory;
        s_API = &api;
        return true;
    }

    namespace
    {
        template <class T>
        class ProviderNames
        {
        public:
            std::shared_ptr<const std::vector<std::string>> get(const blackout::ServiceDirectory& directory)
            {
                const auto revision = directory.revision();
                if (m_Revision != revision)
                {
                    auto names = std::make_shared<std::vector<std::string>>();
                    constexpr auto prefix = std::is_same_v<T, blackout::KeyboardShortcut> ? blackout::KeyboardShortcutPrefix : blackout::InputCapturePrefix;
                    directory.visit(prefix, names.get(), [](void* names, const char* name)
                    {
                        static_cast<std::vector<std::string>*>(names)->emplace_back(name);
                    });
                    m_Names = std::move(names);
                    m_Revision = revision;
                }
                return m_Names;
            }

        private:
            std::uint64_t m_Revision{ UINT64_MAX };
            std::shared_ptr<const std::vector<std::string>> m_Names;
        };

        template <class T>
        thread_local ProviderNames<T> s_Providers;
    }

    template <class T, class F>
    bool DesktopHandlers::visit(F&& callback)
    {
        const auto names = s_Providers<T>.get(*s_Directory);
        for (const auto& name : *names)
            if (blackout::ServiceRef<T> provider(*s_API, name.c_str()); provider && callback(*provider))
                return true;
        return false;
    }

    bool DesktopHandlers::key(int vk, bool repeat)
    {
        return visit<blackout::InputCapture>([&](const auto& p)
        {
            return p.Key && p.Key(vk, repeat);
        });
    }

    bool DesktopHandlers::motion(int x, int y)
    {
        return visit<blackout::InputCapture>([&](const auto& p)
        {
            return p.Motion && p.Motion(x, y);
        });
    }

    bool DesktopHandlers::blocksGame()
    {
        return visit<blackout::InputCapture>([](const auto& p)
        {
            return p.BlocksGame && p.BlocksGame();
        });
    }

    bool DesktopHandlers::showsCursor()
    {
        return visit<blackout::InputCapture>([](const auto& p)
        {
            return p.ShowsCursor && p.ShowsCursor();
        });
    }

    bool DesktopHandlers::shortcut(int vk)
    {
        return visit<blackout::KeyboardShortcut>([&](const auto& p)
        {
            return p.press(vk);
        });
    }

    bool DesktopHandlers::applyCursor(unsigned height)
    {
        blackout::ServiceRef<blackout::WindowCursor> cursor(*s_API, blackout::WindowCursorService);
        return cursor && cursor->apply(height);
    }
}
