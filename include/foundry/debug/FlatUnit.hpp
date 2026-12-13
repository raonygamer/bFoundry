#pragma once

#include <cstddef>
#include <cstdint>
#include <foundry/Export.hpp>
#include <span>

namespace foundry::debug
{
    /// Edits serialized data before the title relocates it. No pointer into either buffer is retained.
    class FOUNDRY_API FlatUnit
    {
    public:
        static constexpr int Radius = 12; ///< Half width of the checkerboard in metres.

        static constexpr int Reserve = 3;                       ///< Additional live placements for each model.
        static constexpr std::uint32_t ReserveKey = 0x4246554E; ///< Instance namespace for editor-owned placements.

        /// @param reserve Include the editor's extra placements for the runtime.
        /// @param bytes First world unit, including its original dictionaries.
        /// @return Whether the unit was rebuilt. An unsupported layout is left intact.
        static bool Geometry(std::span<std::byte> bytes, bool reserve = false) noexcept;

        /// @param bytes First stage unit, including its original models.
        /// @return Whether the script was rebuilt. An unsupported layout is left intact.
        static bool Script(std::span<std::byte> bytes) noexcept;
    };
}
