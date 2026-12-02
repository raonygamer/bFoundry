#pragma once
#include <atomic>
#include <blackout/Runtime.hpp>
#include <memory>

namespace mods
{
    class GuestCallbacks
    {
    public:
        // Between the guest stack arena and the write-combined physical-memory alias.
        static constexpr std::uint32_t Begin = 0xE0000000u;
        static constexpr std::uint32_t End = 0xF0000000u;

        static constexpr bool inRange(std::uint32_t address)
        {
            return address >= Begin && address < End;
        }

        static std::uint32_t add(blackout::GuestCallbackLayout layout, blackout::GuestCallbackBody body, const std::shared_ptr<void>& owner, const std::atomic<bool>& active);
        static void remove(std::uint32_t address);
        static bool issued(std::uint32_t address);
        static bool dispatch(std::uint32_t address, X86Context& cpu, std::uint8_t* base);
        static bool invoke(const blackout::RuntimeGuest& guest, std::uint32_t address, const std::uint32_t* words, std::size_t count, blackout::GuestCallResult* result, const blackout::GuestRegisterArgument* registers, std::size_t registerCount);
    };
}
