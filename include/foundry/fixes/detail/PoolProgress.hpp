#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

namespace foundry::fixes
{
    /// Presentation progress for a title pool whose last users have been detached.
    struct FOUNDRY_API PoolProgress
    {
        /// @return Finished swaps. A partial swap does not submit a presentation.
        static std::uint32_t GetSwaps() noexcept;

        /// @param start Finished swaps at the last possible title submission.
        /// @param now Current number of finished swaps.
        /// @return Whether three complete title swaps have elapsed since detaching the pool.
        static constexpr bool HasPassed(std::uint32_t start, std::uint32_t now) noexcept
        {
            return now - start >= 3;
        }
    };
}
