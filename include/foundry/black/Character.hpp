#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's characters: the player and everyone the AI runs (USA default.xbe).
namespace black
{
    using foundry::Padding;

    struct AIBrain;
    struct WeaponInstance;

    // What the character carries on its model; the weapon's model setter writes its weapon's
    // model here (0x1C5D19).
    struct CharacterAttachments
    {
        Padding<0x0C> Unknown0;
        GPointer<const void> Weapon;
    };

    static_assert(offsetof(CharacterAttachments, Weapon) == 0x0C);

    // A character, the player's (World::Local) or one the AI runs (AIBrain::Body), which the
    // character's construction at 0x1DA4B0 sets up.
    struct Character
    {
        // Type's: the player's, which the weapon code checks (0x1C2784, 0x1E893E).
        static constexpr std::uint32_t Player = 2;
        // LifeState's, while the character lives.
        static constexpr std::uint32_t Alive = 0;

        Padding<0xA0> Unknown0;
        // Where its feet are, and a fourth word the placement keeps.
        std::array<float, 4> Position;
        Padding<0xC4 - 0xB0> UnknownB0;
        std::uint32_t Type;
        Padding<0x258 - 0xC8> UnknownC8;
        GPointer<CharacterAttachments> Attachments;
        Padding<0x29C - 0x25C> Unknown25C;
        // The weapon in hand, from the weapons' pool (0x1DA5E5), which the game's own swap
        // (0x1E88B9) reinitializes in place.
        GPointer<WeaponInstance> Weapon;
        Padding<0x2A4 - 0x2A0> Unknown2A0;
        // The view's magnification, which the zoom's update at 0x1BB2BA steps toward the
        // weapon's.
        float Zoom;
        Padding<0x2F0 - 0x2A8> Unknown2A8;
        // 100 for a new character the AI runs.
        float Health;
        Padding<0x324 - 0x2F4> Unknown2F4;
        // The AI's, for a character it runs.
        GPointer<AIBrain> Brain;
        Padding<0x32C - 0x328> Unknown328;
        // Set while the player asks to fire.
        std::uint32_t FireRequest;
        Padding<0x378 - 0x330> Unknown330;
        // Its index in the AI's table of what can be targeted, which a target record names;
        // -1 for none (0x1DA93A).
        std::int32_t TargetID;
        Padding<0x384 - 0x37C> Unknown37C;
        std::uint32_t LifeState;
        Padding<0x39C - 0x388> Unknown388;
        // Its side: the AI remembers no target of its own (AIBrain::remember).
        std::uint32_t Group;
        Padding<0x8F2 - 0x3A0> Unknown3A0;
        // While set, the player takes no damage.
        std::uint8_t Invulnerable;

        // Moves the character in ESI to the feet and heading in EBX, {x, y, z, heading} on
        // 16 bytes, as the game's scripts place characters: it reads the AI's brain, for a
        // character the AI runs (0x1CCCA0). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Character>>, InRegister<bjit::guest::Register::EBX, GPointer<const std::array<float, 4>>>)>::Resolved place;
        // (character in EBX, weapon's name hash): puts the model of the weapon named on the
        // character, where the level has it loaded; where it does not, leaves the model it
        // had. Ret 8.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EBX, GPointer<Character>>, std::uint64_t)>::Resolved setWeaponModel;
    };

    static_assert(offsetof(Character, Position) == 0xA0 && offsetof(Character, Type) == 0xC4 && offsetof(Character, Attachments) == 0x258);
    static_assert(offsetof(Character, Weapon) == 0x29C && offsetof(Character, Zoom) == 0x2A4 && offsetof(Character, Health) == 0x2F0);
    static_assert(offsetof(Character, Brain) == 0x324 && offsetof(Character, FireRequest) == 0x32C && offsetof(Character, TargetID) == 0x378);
    static_assert(offsetof(Character, LifeState) == 0x384 && offsetof(Character, Group) == 0x39C && offsetof(Character, Invulnerable) == 0x8F2);
}
