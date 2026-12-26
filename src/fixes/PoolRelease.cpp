#include <foundry/fixes/PoolRelease.hpp>

#include <foundry/Runner.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>

#include <foundry/host/d3d/D3DLayout.hpp>
#include <foundry/host/d3d/VerticalBlank.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace foundry::fixes
{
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

        /// Swaps after which the frames that may use the pool are drawn.
        ///
        /// @note The frame being built as the wait starts and the one after it, two frames as on the console, then
        ///       one more: a swap returns with at most one frame still queued for the NV2A layer
        ///       (nv2a::GPUThread::Present), which reads title memory as it draws.
        constexpr std::uint32_t Swaps = 3;
        /// Longest wait, the four vertical blanks of the original.
        constexpr auto Longest = 4 * foundry::host::d3d::VerticalBlank::ConsolePeriod;
        constexpr auto Nap = std::chrono::microseconds(250); ///< Pause between checks of the swap count.

        /// Reads the device's count of finished frames.
        ///
        /// @return Swaps so far, which each swap raises once the frame is queued.
        std::uint32_t GetSwaps()
        {
            auto& device = *bjit::guest::ToPointer<foundry::host::d3d::layout::Device>(foundry::host::d3d::layout::Device::Instance);
            return std::atomic_ref(device.SwapCount).load(std::memory_order_acquire);
        }

        /// Waits for the frames in place of the vertical blanks.
        ///
        /// @param context BlankWait state on the disc thread.
        void WaitForFrames(bjit::hook::InstructionContext& context)
        {
            const std::uint32_t start = GetSwaps();
            const auto end = Clock::now() + Longest;
            while (GetSwaps() - start < Swaps && Clock::now() < end)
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
