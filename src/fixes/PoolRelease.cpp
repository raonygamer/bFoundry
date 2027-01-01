#include <foundry/fixes/PoolRelease.hpp>

#include <foundry/Runner.hpp>
#include <foundry/fixes/detail/PoolProgress.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <foundry/host/d3d/D3DLayout.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/d3d/VerticalBlank.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace foundry::fixes
{
    std::uint32_t PoolProgress::GetSwaps() noexcept
    {
        if (const auto* surface = GetHost().Direct3D->GetFrameSurface())
            return surface->GetSubmittedFrames();
        auto& device = *bjit::guest::ToPointer<foundry::host::d3d::layout::Device>(foundry::host::d3d::layout::Device::Instance);
        return std::atomic_ref(device.SwapCount).load(std::memory_order_acquire);
    }

    /// Boundaries of the pool's wait and the frames that replace it.
    namespace
    {
        /// Monotonic source of the wait's limit.
        using Clock = std::chrono::steady_clock;

        /// Start of the wait for four vertical blanks.
        ///
        /// @note mov esi, 4, then the loop that resets the device's vertical blank event and waits for it.
        constexpr game::CodeSite BlankWait = {
            0x001F40AD,
            "BE 04 00 00 00 A1 ? ? ? ? 6A 00 6A 00 6A 01 C7 80 C0 1D 00 00 00 00 00 00 6A 06 05 BC 1D 00 00 50 FF D7 4E 75 DE",
        };
        /// Reset of the pool's top after the wait, which restores the ESI and EDI the wait used.
        constexpr game::CodeSite PoolReset = { 0x001F40D4, "8B 4C 24 10 8D 44 ED 00 8B 54 81 0C 8D 44 81 04 5F 5E 89 50 10" };

        /// Longest wait, the four vertical blanks of the original.
        constexpr auto Longest = 4 * foundry::host::d3d::VerticalBlank::ConsolePeriod;
        constexpr auto Nap = std::chrono::microseconds(250); ///< Pause between checks of the swap count.

        /// Waits for the frames in place of the vertical blanks.
        ///
        /// @param context BlankWait state on the disc thread.
        void WaitForFrames(bjit::hook::InstructionContext& context)
        {
            const std::uint32_t start = PoolProgress::GetSwaps();
            const auto end = Clock::now() + Longest;
            while (!PoolProgress::HasPassed(start, PoolProgress::GetSwaps()) && Clock::now() < end)
            {
                std::this_thread::sleep_for(Nap);
            }
            context.ContinueAt(PoolReset.Address);
        }
    }

    void EmptyPoolsAfterFrames(HookGroup& hooks)
    {
        constexpr std::array Sites = { BlankWait, PoolReset };
        if (GetHost().Direct3D && game::Present(game::CodeSearch(*GetRunner().Machine), "the memory pools' wait", Sites))
        {
            hooks.HookInstruction(BlankWait.Address, &WaitForFrames);
        }
    }
}
