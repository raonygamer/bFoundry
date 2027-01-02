#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/DrawMesh.hpp>
#include <foundry/black/Inventory.hpp>
#include <foundry/black/LookController.hpp>
#include <foundry/black/ScriptObject.hpp>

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
    struct CharacterCollider;
    struct WeaponRig;
    struct WeaponFrame;

    /// Models attached to a character.
    ///
    /// @note What the character carries on its model; the weapon's model setter writes its weapon's model here
    ///       (0x1C5D19).
    struct CharacterAttachments
    {
        Padding<8> Unknown0; ///< Attachment owner and locator.
        /// 0x1C3CFD submits the world half of this frame.
        GPointer<const WeaponFrame> Frame;
        GPointer<const void> Weapon;                    ///< Model currently displayed in the character's hands.
        std::array<GPointer<const void>, 2> Alternates; ///< Damaged variants, addressed by 0x1E75C0.
        Padding<1> Unknown18;                           ///< Attachment flags.
        std::uint8_t Selected;                          ///< Index into the model list beginning at Weapon (0x1C3CE0).
        std::uint8_t ModelCount;                        ///< Number of damage stages for a shield (0x1E7535).
        Padding<1> Unknown1B;                           ///< Remaining attachment state.

        /// @return Selected model, or null once the title dislodges it at 0x1E5DC5.
        GPointer<const void> GetModel() const noexcept
        {
            if (!Selected)
                return Weapon;
            return Selected <= Alternates.size() ? Alternates[Selected - 1] : nullptr;
        }
    };

    static_assert(offsetof(CharacterAttachments, Frame) == 8 && offsetof(CharacterAttachments, Weapon) == 0x0C);
    static_assert(offsetof(CharacterAttachments, Alternates) == 0x10 && offsetof(CharacterAttachments, Selected) == 0x19);
    static_assert(offsetof(CharacterAttachments, ModelCount) == 0x1A && sizeof(CharacterAttachments) == 0x1C);

    /// Explosion queued on a character until the shock wave reaches it.
    struct PendingBlast
    {
        std::array<float, 4> Origin; ///< Source copied at 0x1C82F1 or 0x1C8336.
        float Power;                 ///< Total damage accumulated by 0x1C8349.
        float Radius;                ///< Range passed back at 0x1CE7FD.
        std::uint32_t Side;          ///< Source team at 0x1CE7F7.
        std::uint32_t Kind;          ///< Explosion type at 0x1CE7F4.
        std::uint8_t Delay;          ///< Frames to impact, decremented at 0x1CE7AC.
        std::uint8_t Active;         ///< Set by 0x1C82EA and cleared by 0x1CE812.
        Padding<2> Unknown22;        ///< Unmapped bytes after the pending flag.
    };

    static_assert(sizeof(PendingBlast) == 0x24 && offsetof(PendingBlast, Active) == 0x21);

    /// Player or AI character in the world.
    ///
    /// @note A character, the player's (World::Local) or one the AI runs (AIBrain::Body), which the character's
    ///       construction at 0x1DA4B0 sets up. The AI's are 0x3C0 bytes (0x1E6A99): the fields from Checkpoint on
    ///       are the player's alone, whose character is 0x900 bytes (0x1E0E6B).
    struct Character
    {
        /// Type code for the local player.
        ///
        /// @note Type's: the player's, which the weapon code checks (0x1C2784, 0x1E893E).
        static constexpr std::uint32_t Player = 2;

        /// Player capsule diameter at 0x1E683E, in metres. AI starts at 0.6 (0x1E0486).
        static constexpr float PlayerDiameter = 1.f;

        /// Refreshes the character's own collision shape after a stance or diameter change.
        /// @note ESI is the character. 0x1E6850 follows the player diameter write and
        ///       0x1F0C14 follows crouch interpolation. Requires a live CollisionShape.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Character>>)>::Resolved RefreshCollider;

        /// Moves the spatial object without resetting locomotion (ECX object, EAX aligned position, plain ret at 0x1CE660).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, InRegister<bjit::guest::Register::EAX, GPointer<const std::array<float, 4>>>)>::Resolved SetPosition;
        /// Submits the third-person character and attachments to the scene lists.
        /// @note ECX is the character. 0x1C6150 draws the skinned model (0x1C620C), then the weapon
        ///       and other attachments (0x1C62FD, 0x1C631B). The extra flag is read at 0x1C617B. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, std::uint32_t)>::Resolved Submit;
        /// Applies a shot to a victim in ECX. The shooter is the sixth argument (0x1E7714, ret 0x1C).
        FOUNDRY_API static GFunction<std::uint32_t(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, std::uint32_t, std::uint32_t, float, std::uint32_t, std::uint32_t, GPointer<Character>, std::uint32_t)>::Resolved TakeDamage;
        /// Applies a close-range strike with the victim in ECX.
        /// @note 0x1ED6C4 supplies the aligned direction as the second argument, the attacker as the fourth. Ret 16.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, std::uint32_t, GPointer<const std::array<float, 4>>, std::uint32_t, GPointer<Character>)>::Resolved Strike;
        /// Character vtable entries for scheduling and applying a blast.
        using BlastFunction = GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, std::uint32_t, std::uint32_t, float, GPointer<const std::array<float, 4>>, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved;
        /// Schedules a hit with its origin and delay on the character in ECX.
        /// @note 0x1CD32A locates the queue at 0x1E0. A second hit takes ownership
        ///       if it exceeds the accumulated power (0x1C8327). Ret 28.
        FOUNDRY_API static BlastFunction QueueBlast;
        /// Applies blast damage to the character in ECX.
        /// @note 0x1DF95D subtracts the third argument from health. 0x1DF9D0 forwards the second through fifth to the death manager. Ret 28.
        FOUNDRY_API static BlastFunction Blast;
        /// Native character collision dispatch from 0xE1374. ECX holds the victim, ret 16.
        using ImpactFunction = GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Character>>, std::uint32_t, std::uint32_t, float, GPointer<void>)>::Resolved;
        /// Applies a moving object's impact to the character in ECX.
        /// @note 0x1DFC3A reads the moving object, 0x1DFCBE checks the impulse and 0x1DFD4E handles a fatal impact. Ret 16.
        FOUNDRY_API static ImpactFunction Impact;
        /// Tests the object's volume, direction and speed against a player.
        /// @note 0x1ED7AF checks lethal impacts. 0x1ED8F0 caps ordinary damage before application.
        FOUNDRY_API static ImpactFunction PlayerImpact;
        /// Handles crushing by a moving object.
        /// @note EDX is the victim, EDI the object. 0x1D6008 tests the impulse, ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDX, GPointer<Character>>, InRegister<bjit::guest::Register::EDI, GPointer<void>>, float)>::Resolved Crush;
        /// Starts a native death with the noise class in EAX, manager, victim, hit part, aligned direction, damage and attacker (0x205C60, ret 0x18).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, std::uint32_t>, GPointer<void>, GPointer<Character>, std::uint32_t, GPointer<const std::array<float, 4>>, float, GPointer<Character>)>::Resolved Die;
        /// Death manager used by the damage handler at 0x1E74B0.
        FOUNDRY_API static GPointer<GPointer<void>>::Resolved DeathManager;
        /// LifeState's, while the character lives.
        static constexpr std::uint32_t Alive = 0;
        /// HealthPacks' most: TakeHealthPack refuses a pack at this count (0x1EA6B6).
        static constexpr std::uint8_t HealthPackLimit = 3;
        /// UseHealthPack's mode for a pack from the pouch, as the player's use passes it (0x1ECDA7).
        static constexpr std::uint32_t CarriedPack = 0;
        /// UseHealthPack's mode for a small pack, used where it is picked up (0x1EAE16).
        static constexpr std::uint32_t SmallPack = 1;

        ScriptObject Object;                            ///< Spawn identity and outgoing links copied by 0x1AF8D4 and 0x1AF97F.
        Padding<0x70 - sizeof(ScriptObject)> Unknown18; ///< Before the character's world basis.
        /// Model-space axes in the world, followed by the translation in Position.
        /// @note USA 0x17F13F passes the transform at +0x70 for non-player attachments, also used by 0x1C5B52.
        std::array<CameraAxis, 3> Basis;
        /// Where its feet are, and a fourth word the placement keeps.
        std::array<float, 4> Position;
        Padding<4> UnknownB0;                 ///< Between the placement and its physics registration.
        GPointer<CharacterCollider> Collider; ///< Set by 0xDF12E and cleared on removal at 0xDBC48.
        GPointer<void> CollisionShape;        ///< Shape resized at 0x1BE019, owned by this character.
        Padding<0xC4 - 0xBC> UnknownBC;       ///< Unmapped bytes before Type.
        std::uint32_t Type;                   ///< Character category compared with Player.
        Padding<0xD0 - 0xC8> UnknownC8;       ///< Unmapped bytes before View.
        /// World transform shared by the first-person eye, aim and weapon attachments.
        ///
        /// @note BLACK writes the four rows at 0x1DFF65 through 0x1DFFEC, with alternate views at
        ///       0x1E6033. The model uses it at 0x1D2651, attachments at 0x17F0D8 and scoped fire at 0x1DBFED.
        CameraMatrix View;
        Padding<0x190 - 0x110> Unknown110;          ///< Unmapped bytes before PreviousPosition.
        std::array<float, 4> PreviousPosition;      ///< Start of the player's trigger sweep (World + 0x1C0 at 0x1F09C7).
        Padding<0x1E0 - 0x1A0> Unknown1A0;          ///< Unmapped bytes before Explosion.
        PendingBlast Explosion;                     ///< Delayed character blast passed to the damage handler at 0x1CE80F.
        Padding<0x258 - 0x204> Unknown204;          ///< Unmapped bytes before Attachments.
        GPointer<CharacterAttachments> Attachments; ///< Models added to the base character.
        /// The submission loop at 0x1C611C visits eight consecutive slots starting with Attachments.
        std::array<GPointer<CharacterAttachments>, 7> Accessories;

        Inventory Carried;                 ///< Its weapons, the one in hand among them, and their ammunition.
        Padding<8> Unknown2C0;             ///< Before Lighting.
        DrawLighting Lighting;             ///< Local player's lighting at World + 0x2F8 (USA 0x1736E6).
        Padding<3> Unknown2D5;             ///< Before MeasuredSpeed.
        float MeasuredSpeed;               ///< Speed checked during gait selection at 0x17E353 and 0x17FFC1.
        Padding<4> Unknown2DC;             ///< Before Height.
        float Height;                      ///< Stance height interpolated at 0x1F0B98. The area sweep uses half at 0x1C92E6.
        float VerticalSpeed;               ///< Signed fall rate integrated at 0x1E006C and applied at 0x1F0AC8.
        Padding<0x2F0 - 0x2E8> Unknown2E8; ///< Unmapped bytes before Health.
        /// What it has left before it dies: 100 for a new character the AI runs, which the AI's spawn sets once it
        /// made the character (0x1AF98E); the player's is the health fraction times 1200 on Easy and Normal, 750 on
        /// Hard and Black Ops (0x13F10).
        float Health;
        /// Speed of the capsule height change in metres per second.
        /// @note USA 0x1E052F initializes soldiers to 1, 0x1E67C9 sets the player to 4.
        ///       Both directions integrate this value with the step at 0x1F0BA2 and 0x1F0BD9.
        float StanceRate;
        Padding<0x310 - 0x2F8> Unknown2F8; ///< Unmapped bytes before Diameter.
        float Diameter;                    ///< Horizontal diameter. 0x1BE0BD halves it to obtain the capsule radius.
        float ShieldDamage;                ///< Impact total for the armored shield, advanced at 0x1E7566.
        Padding<0x324 - 0x318> Unknown318; ///< Unmapped bytes before Brain.
        /// The AI's, for a character it runs.
        GPointer<AIBrain> Brain;
        GPointer<WeaponRig> Rig; ///< Animated attachments read at 0x176C50 and 0x16B2F6.
        /// Current AnimationRequest kind, submitted by the weapon controller at 0x1F08BE.
        std::uint32_t FireRequest;
        Padding<0x378 - 0x330> Unknown330; ///< Unmapped bytes before TargetID.
        /// Index used by the AI to target this character.
        ///
        /// @note Its index in the AI's table of what can be targeted, which a target record names; -1 for none
        ///       (0x1DA93A).
        std::int32_t TargetID;
        Padding<0x384 - 0x37C> Unknown37C; ///< Unmapped bytes before LifeState.
        std::uint32_t LifeState;           ///< Whether the character still has the Alive state.
        Padding<0x398 - 0x388> Unknown388; ///< Unmapped bytes before ImpactSide.
        std::uint32_t ImpactSide;          ///< Last team to move this body, read when it crushes another character at 0x1D6049.
        /// Team used to reject friendly targets in AIBrain::Remember.
        std::uint32_t Group;
        Padding<1> Unknown3A0;             ///< Appearance flag.
        std::uint8_t Crouch;               ///< Current crouching stance.
        Padding<5> Unknown3A2;             ///< Appearance flags.
        std::uint8_t Kinematic;            ///< Character controller drives placement (0x1CCBB0).
        Padding<3> Unknown3A8;             ///< Unmapped bytes before Hit.
        std::uint8_t Hit;                  ///< Set by the damage handler at 0x1E74CF.
        Padding<0x3C0 - 0x3AC> Unknown3AC; ///< Unmapped bytes before Checkpoint.
        Loadout Checkpoint;                ///< What the player's next respawn starts with.
        Padding<0x420 - 0x418> Unknown418; ///< Before the first-person weapon transform.
        /// The player's weapon animation offset in view space, including aiming and sway.
        /// @note USA 0x1E632C initializes this matrix, 0x17F0DE composes it with View before transforming the sockets.
        CameraMatrix WeaponView;
        Padding<0x4F0 - 0x460> Unknown460;                           ///< Unmapped bytes before Controls.
        LookController Controls;                                     ///< Player controller at World + 0x520.
        Padding<0x630 - 0x4F0 - sizeof(LookController)> Unknown604;  ///< Unmapped bytes before Fall.
        DeathController Fall;                                        ///< Death controller selected at 0x1D54DE.
        Padding<0x8E1 - 0x630 - sizeof(DeathController)> Unknown634; ///< Unmapped bytes before HealthPacks.
        /// The health packs the player carries, up to HealthPackLimit.
        std::uint8_t HealthPacks;
        Padding<0x8F2 - 0x8E2> Unknown8E2; ///< Unmapped bytes before Invulnerable.
        /// While set, the player takes no damage.
        std::uint8_t Invulnerable;
        Padding<0x900 - 0x8F3> Unknown8F3; ///< Unmapped bytes to the end of Character.

        /// @return Riot shield mount checked by BLACK at 0x1C5560 and 0x1E74C3, or null if absent.
        GPointer<CharacterAttachments> GetShield() const noexcept
        {
            return Accessories[3];
        }

        /// Makes the player's character, once, as the game starts, its inventory with two empty slots.
        ///
        /// @note (character in EAX, which of the world's players it is): called for World::Local from the world's
        ///       construction (0x1E7D2D), which the main thread runs before its loop (0xE1A7B). Every level reuses
        ///       the character; its respawn (0x1DEC70) empties the slots and gives it weapons. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved SetUpPlayer;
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
        /// Puts a health pack the player picked up in its pouch.
        ///
        /// @note (character in ECX): at HealthPackLimit refuses it (0x1EA6B6) with the front end's message 0x35;
        ///       otherwise counts it in HealthPacks, shows the count on the HUD's HealthPacks and returns true.
        ///       The pickup's handler calls it for a carried pack (0x1EAE20). Plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<Character>>)>::Resolved TakeHealthPack;
        /// Heals the player with a health pack.
        ///
        /// @note (character in EAX, mode): raises the health fraction f, the player's Health over its full health,
        ///       to √(f + 0.5) for a CarriedPack and to √(f + 0.25) for a SmallPack, at most 1, through the
        ///       fraction's setter (0x13F10). A CarriedPack does nothing at full health or with no HealthPacks;
        ///       otherwise it plays the pack's sound, shows ReloadHealth and takes one from HealthPacks. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Character>>, std::uint32_t)>::Resolved UseHealthPack;
    };

    static_assert(offsetof(Character, Controls) == 0x4F0 && offsetof(Character, Fall) == 0x630);
    static_assert(offsetof(Character, Basis) == 0x70 && offsetof(Character, WeaponView) == 0x420);
    static_assert(offsetof(Character, Accessories) == 0x25C);
    static_assert(offsetof(Character, Accessories) + 3 * sizeof(GPointer<CharacterAttachments>) == 0x268);
    static_assert(offsetof(Character, Position) == 0xA0 && offsetof(Character, Collider) == 0xB4 && offsetof(Character, Type) == 0xC4 && offsetof(Character, View) == 0xD0 && offsetof(Character, PreviousPosition) == 0x190 && offsetof(Character, Attachments) == 0x258);
    static_assert(offsetof(Character, Explosion) == 0x1E0);
    static_assert(offsetof(Character, Carried) == 0x278 && offsetof(Character, Health) == 0x2F0 && offsetof(Character, Checkpoint) == 0x3C0);
    static_assert(offsetof(Character, Brain) == 0x324 && offsetof(Character, Rig) == 0x328 && offsetof(Character, FireRequest) == 0x32C && offsetof(Character, TargetID) == 0x378);
    static_assert(offsetof(Character, Lighting) == 0x2C8);
    static_assert(offsetof(Character, MeasuredSpeed) == 0x2D8 && offsetof(Character, Rig) == 0x328 && offsetof(Character, Hit) == 0x3AB);
    static_assert(offsetof(Character, CollisionShape) == 0xB8 && offsetof(Character, Diameter) == 0x310 && offsetof(Character, ShieldDamage) == 0x314);
    static_assert(offsetof(Character, Height) == 0x2E0 && offsetof(Character, VerticalSpeed) == 0x2E4 && offsetof(Character, StanceRate) == 0x2F4);
    static_assert(offsetof(Character, LifeState) == 0x384 && offsetof(Character, ImpactSide) == 0x398 && offsetof(Character, Group) == 0x39C && offsetof(Character, Crouch) == 0x3A1 && offsetof(Character, HealthPacks) == 0x8E1 && offsetof(Character, Invulnerable) == 0x8F2 && sizeof(Character) == 0x900);
}
