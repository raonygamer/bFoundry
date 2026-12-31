#pragma once

#include <foundry/black/Streaming.hpp>
#include <foundry/fixes/detail/ActorTables.hpp>

#include <vector>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Page matching one pass of the native behaviour constructor.
    struct ActorPage
    {
        static constexpr std::uint32_t Size = std::tuple_size_v<decltype(black::AIManager::Brains)>; ///< USA 0x197C02 builds sixteen objects.
        alignas(16) std::array<black::AIBrain, Size> Brains;                                         ///< Aligned controllers visited by the native scheduler.
        alignas(16) std::array<black::Soldier, Size> Bodies;                                         ///< Player-only fields must never be accessed here.
        alignas(16) std::array<black::SoldierRig, Size> Rigs;                                        ///< One animation rig for each body.
        std::array<std::array<GPointer<black::WeaponInstance>, 2>, Size> Weapons;                    ///< Same two carry slots as 0x1E6A18.
        /// Twelve-byte stride must match the manager's table even if its base is on a different residue.
        alignas(black::AITarget) std::array<std::byte, sizeof(black::AITarget) * (Size + 1)> TargetSpace;
        black::LevelArena Arena; ///< Private space for the constructors' permanent allocations.
    };

    /// Owns a stable page and the animation workspaces and auxiliary records it references.
    class FOUNDRY_API ActorFactory
    {
    public:
        /// @return True only when every native construction site is present.
        static bool Available();

        /// @param hooks Lifetime of the thread-local constructor redirects.
        static void Install(HookGroup& hooks);

        /// @param machine Guest mapping owner.
        /// @param pool Character list headers.
        /// @param manager AI manager receiving the new controllers.
        /// @param animations Original animation manager.
        /// @param tables Current and pending indices.
        /// @return A fully allocated page. Failure leaves all title references untouched.
        bool Reserve(bjit::guest::Machine& machine, const black::CharacterPool& pool, const black::AIManager& manager, const black::AnimationStorage& animations, ActorTables& tables);

        /// Creates an additional bank through BLACK's own constructors on the title thread.
        ///
        /// @param pool Character lists.
        /// @param manager AI manager initialized during startup.
        /// @param animations Animation allocator.
        /// @param tables Pending indices from Reserve.
        void Construct(black::CharacterPool& pool, black::AIManager& manager, black::AnimationStorage& animations, ActorTables& tables);

        /// @return Stable records until game shutdown.
        GPointer<ActorPage> GetPage() const noexcept
        {
            return GPointer<ActorPage>(storage.GetAddress());
        }

        std::vector<std::uint16_t> Awareness; ///< One word of heard target IDs per observer, outside the title layout.

    private:
        GAllocation storage;  ///< One address-stable page and native construction arena.
        GAllocation previous; ///< A replaced directory may still be referenced by an enclosing scan.
    };
}
