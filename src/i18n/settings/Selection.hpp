#pragma once
#include <atomic>
#include <blackout/I18N.hpp>
#include <mutex>

namespace localization
{
    class Selection
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static bool select(const char* id);
        static void notify();

    private:
        static std::string system();
        static std::string s_Preference;
        static const blackout::ModAPI* s_API;
        static std::mutex s_Mutex;
        static std::atomic<std::uint64_t> s_Notified;
    };
}
