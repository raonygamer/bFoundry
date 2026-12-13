#pragma once

#include <foundry/Runner.hpp>

#include <bjit/guest/Memory.hpp>

#include <concepts>

namespace foundry
{
    /// An address in the game's USA release, by which the runtime names the game's code and
    /// data as bRunner does; the release being run, the runner's, maps it to its own.
    struct GAddress
    {
        bjit::guest::Address Value; ///< The address in the USA release.

        /// Where the release being run has what the USA release has at the address.
        ///
        /// @return The address in the release being run.
        /// @note Valid once the runtime has started, as it asks GetRunner.
        operator bjit::guest::Address() const noexcept
        {
            return GetRunner().Address(Value);
        }

        /// The USA release's address @p offset bytes further on.
        ///
        /// @tparam T The offset's integer type.
        /// @param offset The bytes to step by, which may be negative.
        /// @return The address, still in the USA release.
        template <std::integral T>
        constexpr GAddress operator+(T offset) const noexcept
        {
            return { static_cast<bjit::guest::Address>(Value + offset) };
        }
    };
}
