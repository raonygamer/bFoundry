#pragma once

#include <foundry/black/Collision.hpp>
#include <foundry/debug/CharacterPlacement.hpp>

#include <foundry/hooks/OwnedHookGroup.hpp>

#include <optional>
#include <vector>

namespace foundry::debug
{
    /// Description and current pose of one experiment, independent of guest storage.
    struct BoxState
    {
        std::uint32_t ID;           ///< Session handle, never a solver index.
        black::Vector3 Position;    ///< Centre in world metres.
        black::Vector4 Orientation; ///< Solver quaternion, scalar last.
        black::Vector3 Half;        ///< Half extents along local axes.
        bool Fixed;                 ///< False for a freely moving box.
        bool Floor;                 ///< Managed by the flat scene.
    };

    /// Title-thread owner of experimental assemblies. Only this owner's objects can be edited.
    class FOUNDRY_API CollisionScene
    {
    public:
        /// @param mover Shared player placement adapter.
        /// @param cpu Machine running the character support queries.
        CollisionScene(CharacterPlacement& mover, bjit::guest::Machine& cpu);
        /// Solver objects have a single owner.
        CollisionScene(const CollisionScene&) = delete;
        /// Existing solver handles cannot be transferred.
        CollisionScene& operator=(const CollisionScene&) = delete;

        /// @param position Initial centre in world metres.
        /// @param half Positive half extents.
        /// @param fixed Whether the box is immovable.
        /// @return Stable handle, zero on failure.
        std::uint32_t Add(black::Vector3 position, black::Vector3 half, bool fixed);
        /// Adds a box with an initial rotation about the vertical axis.
        /// @param position Initial centre in world metres.
        /// @param half Positive half extents along local axes.
        /// @param fixed Whether the box is immovable.
        /// @param yaw Heading in radians, positive from +Z towards +X.
        /// @return Stable handle, zero on failure.
        std::uint32_t Add(black::Vector3 position, black::Vector3 half, bool fixed, float yaw);
        /// @param id Owned handle.
        /// @param position New centre, also used on reset.
        /// @return True if the experiment restarted there.
        bool Move(std::uint32_t id, black::Vector3 position);
        /// @param id Owned handle.
        /// @return True if the box was removed.
        bool Remove(std::uint32_t id);

        /// @return Whether the scene has no fixtures.
        bool IsEmpty() const noexcept
        {
            return entries.empty();
        }

        /// @param boxes Reusable destination, cleared before reading the solver.
        void ReadBoxes(std::vector<BoxState>& boxes) const;
        /// @return A copy of the current solver poses.
        std::vector<BoxState> GetBoxes() const;
        /// @return True if the player moved onto a new isolated flat platform.
        /// @param facing Optional heading about the vertical in radians.
        bool Start(std::optional<float> facing = {});
        /// Registers the solver surface of an authored flat unit at the world origin.
        /// @return Whether the solver accepted the floor.
        bool StartLevel();
        /// Removes user fixtures, preserving the floor in a standalone test level.
        void ClearExperiment();

        /// @return True when the ground belongs to a standalone unit.
        bool IsLevel() const noexcept
        {
            return level;
        }

        /// @return True if the original test poses and player placement were restored.
        bool Reset();
        /// Removes the test objects and returns the player from the platform.
        void Clear();
        /// Retires handles on world changes before any controls use them.
        void Frame();
        /// @return True while this mission owns a test platform.
        bool IsActive() const noexcept;

    private:
        struct Storage;

        /// Guest allocation and the solver that owns its live body.
        struct Entry
        {
            std::uint32_t ID;                      ///< Public handle.
            GPointer<std::byte> Allocation;        ///< Start of the CRT allocation before alignment.
            GPointer<Storage> Data;                ///< Aligned assembly and borrowed shape data.
            GPointer<black::PhysicsSolver> Solver; ///< Owning table.
            GPointer<black::PhysicsWorld> World;   ///< World at registration.
            black::Vector3 Start;                  ///< Initial world centre.
            black::Vector3 Half;                   ///< Box dimensions divided by two.
            bool Fixed;                            ///< Registration mode.
            float Cosine;                          ///< X component of the initial right axis.
            float Sine;                            ///< X component of the initial forward axis.
            /// @return Whether the active solver still owns this exact assembly.
            bool Linked() const;
            /// Registers a box from the stored initial state.
            void Attach();
            /// Destroys the native body before freeing its borrowed data.
            void Release();
        };

        /// @return Whether the player could be moved to the starting mark.
        bool PlacePlayer();
        /// Adds fixed test surfaces to the character controller's vertical ground cast.
        /// @param context Registers and query result just after the world trace.
        void TraceGround(bjit::hook::InstructionContext& context) const;
        /// Retires the ground query extension once no fixed bodies remain.
        void ReleaseGround();
        bjit::guest::Machine& machine;               ///< Owner of the game's instruction hooks.
        CharacterPlacement& placement;               ///< Shared title call buffer.
        std::vector<Entry> entries;                  ///< Live experiments.
        std::uint32_t next = 1;                      ///< Zero is never a handle.
        std::uint32_t floor = 0;                     ///< Active platform, zero for normal play.
        black::Vector3 origin = {};                  ///< Position before entering the platform.
        bool level = false;                          ///< The unit itself supplies the spawn and the static mesh.
        float originalHeading = 0.f;                 ///< Mission heading to restore when leaving the deck.
        float heading = 0.f;                         ///< Deck spawn heading.
        std::optional<hooks::OwnedHookGroup> ground; ///< Installed only while fixed surfaces exist.
    };
}
