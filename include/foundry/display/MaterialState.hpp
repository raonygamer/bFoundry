#pragma once

#include <foundry/black/RenderWareState.hpp>

namespace foundry
{
    class HookGroup;
}

namespace foundry::display
{
    /// The title's material cache. Native draws consume the material directly at submission.
    /// @note USA 0x2A030 initializes 166 settings and four interleaved stages of 32 settings each.
    struct FOUNDRY_API MaterialState
    {
        static constexpr std::size_t Settings = 166;       ///< Render settings in the title cache.
        static constexpr std::size_t Stages = 4;           ///< Texture slots.
        static constexpr std::size_t SamplerSettings = 32; ///< Settings per slot.

        std::span<std::uint32_t, Settings> Render;                             ///< Current render values.
        std::span<std::uint32_t, Settings> Changed;                            ///< Indexed by render setting.
        std::span<const std::uint32_t, Settings> Changes;                      ///< Pending render indices.
        std::uint32_t& Count;                                                  ///< Pending render count.
        std::span<std::uint32_t, Stages * SamplerSettings> Samplers;           ///< Setting-major stage values.
        std::span<std::uint32_t, Stages * SamplerSettings> StageChanged;       ///< Dirty bits in the same order.
        std::span<const std::uint32_t, Stages * SamplerSettings> StageChanges; ///< Interleaved pending indices.
        std::span<std::uint32_t, Stages> StageCounts;                          ///< Pending counts by stage.
        std::span<bjit::guest::Address, Stages> Textures;                      ///< Requested title textures.
        std::span<bjit::guest::Address, Stages> Applied;                       ///< Last committed title textures.

        /// @param parameters Display settings supplied at device creation.
        void Open(const host::d3d::layout::PresentParameters& parameters) const noexcept;
        /// Commit pending material edits without submitting graphics commands.
        void Apply() const noexcept;

        /// @param hooks Native session's registration group.
        /// @return Whether the title cache and both routines were available.
        static bool Install(HookGroup& hooks);
    };
}
