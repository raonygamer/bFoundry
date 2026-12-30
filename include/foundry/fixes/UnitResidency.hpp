#pragma once

#include <foundry/Export.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace black
{
    struct MissionObjects;
    struct UnitEffects;
    struct UnitSlot;
    struct World;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Streaming banks and earlier scenery at one title-side frame boundary.
    ///
    /// @note This view borrows guest objects. Read them while capturing the frame, then
    ///       pass only owned data to asynchronous consumers such as the renderer.
    class FOUNDRY_API UnitView
    {
    public:
        /// @return The two regular banks, including any empty bank, plus earlier units.
        std::size_t GetSize() const noexcept;

        /// @param index Index below GetSize(). The regular banks are first.
        /// @return A borrowed slot. Check State and Geometry before using its resources.
        const black::UnitSlot& operator[](std::size_t index) const noexcept;

        /// @param index Index of a slot in this view.
        /// @return Stable identity of one load, or zero for an unavailable slot or hook.
        ///         A retained unit keeps its identity when its index changes. Reusing the
        ///         same arena for a new load always gives the new geometry another identity.
        std::uint64_t GetGeneration(std::size_t index) const noexcept;

    private:
        friend class UnitResidency;

        std::span<const black::UnitSlot> banks;       ///< Original slots in their usual order.
        std::span<const black::UnitSlot> earlier;     ///< Earlier scenery in handover order.
        std::array<std::uint64_t, 2> generation = {}; ///< Identities of the two regular slots.
        std::span<const std::uint64_t> retained;      ///< Stable identities beside the guest descriptors.
    };

    /// Keeps the parts of a mission already played in the world as the next ones load.
    ///
    /// @note BLACK alternates two slots at 0x1F115B. Earlier units keep their scenery and
    ///       collision until the world unloads. Check Stage on each retained slot before
    ///       using its script. Query on the title thread only, between handovers.
    class FOUNDRY_API UnitResidency
    {
    public:
        /// Installs the handover, query and cleanup hooks together if the title supports them.
        ///
        /// @param hooks Group owning the hooks and storage until the title stops.
        static void Install(HookGroup& hooks);

        /// @param world Mission being played.
        /// @return Both banks and any earlier units. Borrowed only until the next
        ///         streaming step. Call on the title thread while capturing a frame.
        static UnitView Capture(const black::World& world) noexcept;

        /// @param world Mission being played.
        /// @return Whether the mission can retain units through its next handover.
        static bool IsEnabled(const black::World& world) noexcept;

        /// @param world Mission being played.
        /// @param unit One-based unit number.
        /// @return Whether the unit is active in the world, including earlier units still present.
        static bool IsResident(const black::World& world, int unit) noexcept;

        /// @param world Mission being played.
        /// @param unit One-based unit number.
        /// @return Starting feet position and heading in degrees for a retained unit,
        ///         or null. The pose remains valid until the world unloads.
        static const std::array<float, 4>* GetStart(const black::World& world, int unit) noexcept;

        /// @param world Mission being played.
        /// @return Earlier units in order of handover, borrowed until the next streaming step.
        /// @note Stage is null when the script could not be transferred. Arena indices
        ///       belong exclusively to the regular pair and are unused on earlier slots.
        static std::span<const black::UnitSlot> GetRetained(const black::World& world) noexcept;

        /// @param world Mission being played.
        /// @return Additional live script tables in GetRetained order. Empty on titles without
        ///         script retention, with a zero table for each scenery-only handover otherwise.
        /// @note Borrow until the next streaming step. The area lists exclude travel commands.
        static std::span<const black::MissionObjects> GetRetainedObjects(const black::World& world) noexcept;

        /// @param world Mission being played.
        /// @return Earlier units' placed effects in handover order. An entry with no
        ///         instances has no placements. The whole span is empty when the
        ///         title's placement update could not be extended.
        /// @note Borrow on the title thread at a frame boundary. Copy any values
        ///       needed by a renderer before the next streaming step.
        static std::span<const black::UnitEffects> GetRetainedEffects(const black::World& world) noexcept;

    private:
        /// @param hooks Group owning the instruction hooks until the game stops.
        /// @return Whether all terrain traversal loops were recognized and extended.
        static bool InstallQueries(HookGroup& hooks);

        /// @param hooks Group owning both placement traversals.
        /// @return Whether earlier placements can be updated and extinguished normally.
        static bool InstallEffects(HookGroup& hooks);
    };
}
