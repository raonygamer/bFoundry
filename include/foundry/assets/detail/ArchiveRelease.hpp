#pragma once

#include <foundry/Export.hpp>
#include <foundry/host/d3d/D3DLayout.hpp>

#include <cstdint>

namespace foundry::assets
{
    class ModelArchive;

    /// A nonblocking release check for private models and textures.
    /// The owner keeps the archive until the title and its queued draws let go.
    class FOUNDRY_API ArchiveRelease
    {
    public:
        /// Records the most recent detachment of the last live user on the title thread.
        void Retire() noexcept;

        /// @param archive Private pages whose users have all been detached.
        /// @return Whether the pages can be given back to the machine. An archive
        ///         that has never been exposed to the title can leave immediately.
        bool CanRelease(const ModelArchive& archive) const noexcept;

        /// @param common Reference counts and flags of a D3D resource.
        /// @param lock Device time of its last use, or zero if unused.
        /// @param reached Latest fence consumed by the NV2A layer.
        /// @return Whether only the archive can still refer to this resource.
        /// @note At 0x26B393 the XDK timestamps the displaced texture and drops
        ///       its device reference. The low 16 bits count title references.
        static constexpr bool IsIdle(std::uint32_t common, std::uint32_t lock, std::uint32_t reached) noexcept
        {
            constexpr auto References = host::d3d::layout::Surface::DeviceReferenceMask | 0xFFFFu;
            return (common & References) <= 1 && (!lock || static_cast<std::int32_t>(reached - lock) >= 0);
        }

    private:
        std::uint32_t start = 0; ///< Swap count at the latest retirement.
        bool exposed = false;    ///< Whether any title user has held these pages.
    };
}
