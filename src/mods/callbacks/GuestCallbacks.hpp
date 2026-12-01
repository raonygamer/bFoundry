#pragma once
#include <atomic>
#include <blackout/Runtime.hpp>
#include <memory>

namespace mods
{
    class GuestCallbacks
    {
    public:
        static std::uint32_t add(decltype(blackout::RuntimeHost::ExposeGuestEntry) expose, blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, const std::shared_ptr<void>& owner, const std::atomic<bool>& active);
        static void remove(std::uint32_t address);
        static blackout::GuestFunction resolve(std::uint32_t address);
    };
}
