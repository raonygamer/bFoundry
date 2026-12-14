#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's characters: the player and everyone the AI runs (USA default.xbe).

namespace black
{
    using foundry::Padding;

    struct AIBrain;
    struct PhysicsRegistration;
    struct WeaponInstance;
    struct Ragdoll;
    struct CameraMatrix;

    /// Skin referenced by the USA animation and character drawing paths.
    struct CharacterSkin
    {
        Padding<0x50> Unknown0;         ///< Skin state preceding the bone transforms.
        GPointer<CameraMatrix> Palette; ///< Joint transforms at 0x1F0952 and 0x1C61BA, with the root one matrix before them.
    };

    /// Character's animated model at 0x1F0942.
    struct CharacterModel
    {
        Padding<0x54> Unknown0;       ///< Mesh and skeleton references.
        GPointer<CharacterSkin> Skin; ///< Evaluated pose at 0x1F094E.
    };

    static_assert(offsetof(CharacterSkin, Palette) == 0x50 && offsetof(CharacterModel, Skin) == 0x54);

    /// Player controller's input to the world-space movement projection.
    ///
    /// @note 0x1CC752 reads the forward component and 0x1CC780 reads the lateral component.
    struct PlayerMovement
    {
        Padding<0xF0> Unknown0;         ///< Controller state before the limited local input.
        std::array<float, 3> Direction; ///< Movement in the character's local axes.
    };

    static_assert(offsetof(PlayerMovement, Direction) == 0xF0);

    /// Models attached to a character.
    ///
    /// @note What the character carries on its model; the weapon's model setter writes its weapon's model here
    ///       (0x1C5D19).
    struct CharacterAttachments
    {
        Padding<0x0C> Unknown0;      ///< Unmapped bytes before Weapon.
        GPointer<const void> Weapon; ///< Model currently displayed in the character's hands.
    };

    static_assert(offsetof(CharacterAttachments, Weapon) == 0x0C);

    /// Player or AI character in the world.
    ///
    /// @note A character, the player's (World::Local) or one the AI runs (AIBrain::Body), which the character's
    ///       construction at 0x1DA4B0 sets up.
    struct Character
    {
        /// Type code for the local player.
        ///
        /// @note Type's: the player's, which the weapon code checks (0x1C2784, 0x1E893E).
        static constexpr std::uint32_t Player = 2;
        /// LifeState's, while the character lives.
        static constexpr std::uint32_t Alive = 0;

        Padding<0x70> Unknown0;         ///< Unmapped bytes before the world transform.
        std::array<float, 4> Right;     ///< First row of the world transform submitted at 0x1C5B52.
        Padding<0xA0 - 0x80> Unknown80; ///< Remaining orientation rows.
        /// Where its feet are, and a fourth word the placement keeps.
        std::array<float, 4> Position;
        Padding<4> UnknownB0;                       ///< Link to the next entity.
        GPointer<PhysicsRegistration> Physics;      ///< Collision proxy read by 0x1F0AE0.
        Padding<0xC4 - 0xB8> UnknownB8;             ///< Unmapped bytes before Type.
        std::uint32_t Type;                         ///< Character category compared with Player.
        Padding<0x1B0 - 0xC8> UnknownC8;            ///< Transforms and preceding position.
        std::array<float, 4> Velocity;              ///< Motion per second written at 0x1DFE07 and inherited at 0xE03E3.
        Padding<0x258 - 0x1C0> Unknown1C0;          ///< Unmapped bytes before Attachments.
        GPointer<CharacterAttachments> Attachments; ///< Models added to the base character.
        Padding<0x29C - 0x25C> Unknown25C;          ///< Unmapped bytes before Weapon.
        /// Equipped instance, reused on a swap.
        ///
        /// @note The weapon in hand, from the weapons' pool (0x1DA5E5), which the game's own swap (0x1E88B9)
        ///       reinitializes in place.
        GPointer<WeaponInstance> Weapon;
        Padding<0x2A4 - 0x2A0> Unknown2A0; ///< Unmapped bytes before Zoom.
        /// Current view magnification.
        ///
        /// @note The view's magnification, which the zoom's update at 0x1BB2BA steps toward the weapon's.
        float Zoom;
        Padding<0x2F0 - 0x2A8> Unknown2A8; ///< Unmapped bytes before Health.
        /// 100 for a new character the AI runs.
        float Health;
        Padding<0x324 - 0x2F4> Unknown2F4; ///< Unmapped bytes before Brain.
        /// The AI's, for a character it runs.
        GPointer<AIBrain> Brain;
        GPointer<CharacterModel> Model; ///< Supplies the character skin at 0x1C61B1.
        /// Set while the player asks to fire.
        std::uint32_t FireRequest;
        Padding<0x348 - 0x330> Unknown330; ///< Unmapped bytes before Dynamics.
        GPointer<Ragdoll> Dynamics;        ///< Assigned slot tested at 0x1F0938.
        Padding<0x378 - 0x34C> Unknown34C; ///< Unmapped bytes before TargetID.
        /// Index used by the AI to target this character.
        ///
        /// @note Its index in the AI's table of what can be targeted, which a target record names; -1 for none
        ///       (0x1DA93A).
        std::int32_t TargetID;
        Padding<0x384 - 0x37C> Unknown37C; ///< Unmapped bytes before LifeState.
        std::uint32_t LifeState;           ///< Whether the character still has the Alive state.
        Padding<0x39C - 0x388> Unknown388; ///< Unmapped bytes before Group.
        /// Team used to reject friendly targets in AIBrain::Remember.
        std::uint32_t Group;
        Padding<7> Unknown3A0;             ///< Character movement flags.
        std::uint8_t DirectMotion;         ///< Bypasses proxy motion at 0x1F0AEF during the handoff at 0x200C1E.
        Padding<0x8F2 - 0x3A8> Unknown3A8; ///< Unmapped bytes before Invulnerable.
        /// While set, the player takes no damage.
        std::uint8_t Invulnerable;

        /// Moves a character to a scripted position and heading.
        ///
        /// @note Moves the character in ESI to the feet and heading in EBX, {x, y, z, heading} on 16 bytes, as
        ///       the game's scripts place characters: it reads the AI's brain, for a character the AI runs
        ///       (0x1CCCA0). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Character>>, InRegister<bjit::guest::Register::EBX, GPointer<const std::array<float, 4>>>)>::Resolved Place;
        /// Changes the character's weapon model when the level has loaded it.
        ///
        /// @note (character in EBX, weapon's name hash): puts the model of the weapon named on the character,
        ///       where the level has it loaded; where it does not, leaves the model it had. Ret 8.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Character>>, std::uint64_t)>::Resolved SetWeaponModel;
    };

    static_assert(offsetof(Character, Right) == 0x70 && offsetof(Character, Model) == 0x328 && offsetof(Character, Dynamics) == 0x348);
    static_assert(offsetof(Character, Physics) == 0xB4 && offsetof(Character, Velocity) == 0x1B0 && offsetof(Character, DirectMotion) == 0x3A7);
    static_assert(offsetof(Character, Position) == 0xA0 && offsetof(Character, Type) == 0xC4 && offsetof(Character, Attachments) == 0x258);
    static_assert(offsetof(Character, Weapon) == 0x29C && offsetof(Character, Zoom) == 0x2A4 && offsetof(Character, Health) == 0x2F0);
    static_assert(offsetof(Character, Brain) == 0x324 && offsetof(Character, FireRequest) == 0x32C && offsetof(Character, TargetID) == 0x378);
    static_assert(offsetof(Character, LifeState) == 0x384 && offsetof(Character, Group) == 0x39C && offsetof(Character, Invulnerable) == 0x8F2);
}
