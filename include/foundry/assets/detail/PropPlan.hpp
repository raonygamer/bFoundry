#pragma once

#include <foundry/black/UnitProp.hpp>

#include <span>
#include <vector>

namespace foundry::assets
{
    /// Placement index and construction bounds for a spatial unit's prop dictionary.
    struct FOUNDRY_API PropPlan
    {
        black::UnitFile Header = {};       ///< Offsets before relocation.
        std::vector<std::uint64_t> Models; ///< Model key for each placement in file order.

        /// @param bytes Original spatial unit.
        /// @return Whether the file header, dictionaries and full placement range
        ///         can be read. Failed reads leave the previous result unchanged.
        bool Read(std::span<const std::byte> bytes);

        /// @param bytes One model's file-relative bytes selected by ArchivePlan.
        /// @return Whether this is a complete prop that can stand independently of
        ///         script bindings and per-unit chain tables.
        static bool Supports(std::span<const std::byte> bytes);

        /// @param model Relocated, standalone prop model.
        /// @return Total bytes needed by the placement, object and constructor,
        ///         including the title's alignment, or zero for invalid sizes.
        static std::uint32_t Storage(GPointer<const black::PropModel> model) noexcept;
    };
}
