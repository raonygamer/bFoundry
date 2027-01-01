#pragma once

#include <foundry/Export.hpp>

#include <cstdint>

namespace black
{
    struct PhysicsSystem;
}

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes
{
    /// Extends BLACK's active colliders while preserving addresses from registration to removal.
    ///
    /// @note The title keeps intrusive lists and body pointers into one contiguous solver. Its
    ///       allocation can change only before a mission starts, when every list is empty.
    ///       Persistent pickup and character storage have independent lifetimes and limits.
    ///       Use these calls on the title thread.
    class FOUNDRY_API PhysicsCapacity
    {
    public:
        /// Installs registration, removal, update and owner lookup hooks together.
        ///
        /// @param hooks Group owning the hooks and their storage for this game.
        static void Install(HookGroup& hooks);

        /// @param system Physics manager in use by the mission.
        /// @return Character registrations provided by the active solver and its collider pool.
        static std::uint32_t GetCharacterCapacity(const black::PhysicsSystem& system) noexcept;

        /// @param system Physics manager in use by the mission.
        /// @return Single-body prop registrations available to the mission, including pickups.
        static std::uint32_t GetPropCapacity(const black::PhysicsSystem& system) noexcept;

        /// @param system Physics manager in use by the mission.
        /// @return Whether the title can attach one more character without displacing a body.
        static bool CanRegisterCharacter(const black::PhysicsSystem& system) noexcept;

        /// @param system Physics manager in use by the mission.
        /// @return Whether the title can attach one more single-body prop without displacing a body.
        static bool CanRegisterProp(const black::PhysicsSystem& system) noexcept;

        /// @param system Physics manager in use by the mission.
        /// @return Additional units whose static meshes and grouped props can remain registered.
        static std::uint32_t GetUnitCapacity(const black::PhysicsSystem& system) noexcept;
    };
}
