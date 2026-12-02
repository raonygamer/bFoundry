#include "FocusPause.hpp"
#include "interface/settings/InterfaceSettings.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include <atomic>
#include <blackout/PlaybackState.hpp>
#include <blackout/PresentationServices.hpp>
#include <mutex>
#include <windows.h>

namespace presentation
{
    namespace
    {
        // The audio device and vertical blank worker keep polling if the compositor
        // stops the guest presentation thread. Share one window query per interval.
        constexpr unsigned s_PollMilliseconds = 10;
        std::mutex s_WindowMutex;
        std::atomic<std::uint64_t> s_NextPoll{}, s_Revision{};
        bool s_Running{};
    }

    blackout::GuestFunction FocusPause::s_Swap{};

    bool FocusPause::requested(void* window)
    {
        const auto hwnd = static_cast<HWND>(window);
        return InterfaceSettings::pauseOnFocusLoss() && hwnd && IsWindowVisible(hwnd) &&
               (IsIconic(hwnd) || GetForegroundWindow() != hwnd);
    }

    const blackout::PlaybackState& FocusPause::state()
    {
        static constexpr blackout::PlaybackState s_State{ sample };
        return s_State;
    }

    std::uint64_t FocusPause::sample()
    {
        const auto now = GetTickCount64();
        if (now >= s_NextPoll.load(std::memory_order_relaxed))
        {
            std::unique_lock lock(s_WindowMutex, std::try_to_lock);
            if (lock && s_Running && now >= s_NextPoll.load(std::memory_order_relaxed))
            {
                const bool pause = requested(mods::host().window());
                if (pause != bool(s_Revision.load(std::memory_order_relaxed) & 1))
                    s_Revision.fetch_add(1, std::memory_order_release);
                s_NextPoll.store(now + s_PollMilliseconds, std::memory_order_relaxed);
            }
        }
        return s_Revision.load(std::memory_order_acquire);
    }

    void FocusPause::swap(X86Context* cpu, std::uint8_t* base)
    {
        while (state().suspended())
            Sleep(s_PollMilliseconds);
        s_Swap(cpu, base);
    }

    bool FocusPause::start(const blackout::ModAPI& api)
    {
        static constexpr mods::FocusAudio s_Focus{ requested };
        const auto symbol = api.findSymbol("D3DDevice_Swap");
        if (!symbol || !symbol->IsFunction || !api.registerHook(symbol->GuestAddress, swap, &s_Swap))
            return false;
        {
            std::lock_guard lock(s_WindowMutex);
            s_NextPoll.store(0, std::memory_order_relaxed);
            s_Running = true;
        }
        return api.publishService(blackout::PlaybackStateService, &state()) && api.publishService("window.background-pause.1", &s_Focus);
    }

    void FocusPause::stop()
    {
        std::lock_guard lock(s_WindowMutex);
        s_Running = false;
        s_NextPoll.store(UINT64_MAX, std::memory_order_relaxed);
        if (s_Revision.load(std::memory_order_relaxed) & 1)
            s_Revision.fetch_add(1, std::memory_order_release);
    }
}
