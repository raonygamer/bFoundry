#pragma once

#include <foundry/black/Game.hpp>
#include <foundry/debug/CollisionScene.hpp>
#include <foundry/debug/Equipment.hpp>

#include <atomic>
#include <map>
#include <string>

namespace foundry::debug
{
    /// Procedural level geometry, in metres relative to the deck centre.
    struct LevelBox
    {
        black::Vector3 Centre; ///< Height is measured from the top of the floor.
        black::Vector3 Half;   ///< Positive local half extents.
        bool Fixed;            ///< Static obstacle or free rigid body.
    };

    /// A model instantiated by the game's pickup manager.
    struct LevelPickup
    {
        std::uint32_t Kind;      ///< Title pickup category.
        std::uint32_t Variant;   ///< Zero-based entry in this category.
        black::Vector3 Position; ///< World position, or deck-relative when part of a level.
    };

    /// Initial motion passed to the native pickup solver.
    struct PickupMotion
    {
        black::Vector3 Linear;  ///< World velocity in metres per second.
        black::Vector3 Angular; ///< Spin about the world axes in radians per second.
        float Heading = 0.f;    ///< Facing about the world up axis, in radians.
        float Roll = 0.f;       ///< Rotation about the resulting forward axis, in radians.
    };

    /// A distinct playable layout using the resources of a disc mission.
    /// @note IDs 0 through 8 are reserved for the title. The guest always receives the resource level.
    struct Level
    {
        std::uint8_t ID;                  ///< Stable extension ID, 9 through 254.
        std::string Name;                 ///< Caption in the mission browser.
        std::uint8_t Resources;           ///< Disc mission providing models, sky and gameplay services.
        std::vector<LevelBox> Boxes;      ///< Collision bodies in creation order.
        std::vector<LevelPickup> Pickups; ///< Optional models, skipped if absent from Resources.
    };

    /// Title-thread level registry and loader. Entries are copied, with no retained mod callbacks.
    class FOUNDRY_API LevelRegistry
    {
    public:
        /// Registers the built-in checkerboard.
        LevelRegistry();

        /// @param level Complete layout. Registration never replaces another ID.
        /// @return True if the definition is valid and the ID was free.
        bool Register(Level level);

        /// @param id ID owned by the caller.
        /// @return True if removed. Running and pending levels cannot be removed.
        bool Unregister(std::uint8_t id);

        /// @param id Extension ID.
        /// @return Definition until removal, or null for disc and unknown IDs.
        const Level* Find(std::uint8_t id) const noexcept;

        /// @return Monotonic version for open mission browsers.
        std::uint64_t GetRevision() const noexcept
        {
            return revision;
        }

        /// @return Registered levels in stable ID order.
        const auto& Entries() const noexcept
        {
            return entries;
        }

        /// @return Identity of the running extension or the disc mission.
        std::uint8_t Current() const noexcept;

        /// @return The world only after both the mission and its current stage are available.
        static black::World* Ready() noexcept;

        /// @param id Requested level.
        /// @return Physical disc level to pass to the game's launcher.
        std::uint8_t Prepare(std::uint8_t id) noexcept;

        /// @param scene Fixture owner, updated before this call on each title frame.
        void Frame(CollisionScene& scene);

        /// @return The weapons of other levels, for this one's characters and pickups.
        Equipment& GetEquipment() noexcept
        {
            return equipment;
        }

        /// @param pickup Model and placement to submit to the title.
        /// @return True if a resident model was instantiated.
        bool Spawn(const LevelPickup& pickup);

        /// @param pickup Model and release point.
        /// @param motion Initial velocities in world space.
        /// @return Whether the native drop path accepted a pickup.
        bool Drop(const LevelPickup& pickup, const PickupMotion& motion);

        /// @param model Zero for the car, one for the metal fixture.
        /// @param position Contact point on the checkerboard.
        /// @return Whether a spare native instance was placed.
        bool PlaceProp(unsigned model, const black::Vector3& position);

        /// @param model Index of the native model.
        /// @return Remaining live placements of this model.
        unsigned AvailableProps(unsigned model) const noexcept;

        /// Removes only editor-owned instances, preserving the authored props.
        void ClearProps();

        /// @param hooks Mission-owned hook collection.
        void Install(HookGroup& hooks);

        /// @param level Registered level to check.
        /// @return Whether its loader is supported on the current executable.
        bool CanLoad(const Level& level) const noexcept
        {
            return level.Resources != 0 || installed;
        }

    private:
        /// @param pickup Model and placement.
        /// @param motion Null for a fixed placement.
        /// @return True if the manager allocated an instance.
        bool PlacePickup(const LevelPickup& pickup, const PickupMotion* motion);

        /// @param level Title-thread selection, or null to restore unmodified disc loading.
        void Select(const Level* level) noexcept;

        std::uint64_t revision = 0;            ///< Changed on successful addition or removal.
        Equipment equipment;                   ///< Shared model pool for requested pickups.
        std::map<std::uint8_t, Level> entries; ///< Registered layouts, independent of the fixed campaign table.
        const Level* selected = nullptr;       ///< Pending or running level, stable across insertions.
        bool installed = false;                ///< Both relocation sites matched.
        std::atomic<std::uint8_t> flatID = 0;  ///< Only the requested ID crosses to the loader. Zero requests the disc layout.
        std::atomic<bool> geometry = false;    ///< Unit was converted for this load.
        std::atomic<bool> script = false;      ///< Stage was converted for this load.
        bool loaded = false;                   ///< True after placement, reset when the world unloads.
        bool fromMenu = false;                 ///< Front-end launch pending a movie or loading transition.
    };
}
