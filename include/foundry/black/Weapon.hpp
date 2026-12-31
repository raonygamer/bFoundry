#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/Physics.hpp>

#include <foundry/Padding.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

/// @file
/// BLACK's weapons and their animations (USA default.xbe).

namespace black
{
    struct FireMode;
    struct WeaponSound;
    struct BulletPool;

    /// A travelling pellet stepped by 0x1E26E0 in the weapon manager.
    struct Bullet
    {
        Padding<0x74> Unknown0;         ///< Trace and impact data.
        float Reach;                    ///< Path length to the first impact, clamped to the shot's range.
        Padding<0x88 - 0x78> Unknown78; ///< Pellet state before Live.
        std::uint8_t Live;              ///< Nonzero until impact or range exhaustion.
        Padding<7> Unknown89;           ///< Trailing flags.
        /// Steps a bullet in EAX by the supplied time (ret 4).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<Bullet>>, float)>::Resolved Step;
    };

    /// The bullet section of the weapon manager as scanned at 0x1DB7B0.
    struct BulletPool
    {
        Padding<0x6E0> Unknown0;      ///< Weapon resources.
        std::array<Bullet, 16> Shots; ///< Fixed slot array.
        /// Advances the native bullet pools by the current world step (ret 4).
        FOUNDRY_API static GFunction<void(GPointer<BulletPool>)>::Resolved Update;
        /// Creates one travelling pellet. ECX is an aligned origin, EDX the manager, AL indicates success (ret 0x14).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::ECX, GPointer<const Vector4>>, InRegister<bjit::guest::Register::EDX, GPointer<BulletPool>>, GPointer<FireMode>, GPointer<const Vector4>, float, float, std::uint32_t)>::Resolved Spawn;
    };

    static_assert(offsetof(Bullet, Reach) == 0x74 && offsetof(Bullet, Live) == 0x88);
    static_assert(sizeof(Bullet) == 0x90 && offsetof(BulletPool, Shots) == 0x6E0);

    /// What a fire mode's shots do: how many pellets, how far they spread and reach, and how much they hurt.
    ///
    /// @note A shot that spreads leaves along its aim turned by an offset whose two components are each r² − 0.5,
    ///       for r drawn in [0, 1), times Spread plus HeatSpread × min(1, FiringTime / HeatTime), times the weapon's
    ///       SpreadScale, an offset of one turning it by a unit sideways per unit ahead (0x1CF0A9 to 0x1CF29E). The
    ///       AI's shots always spread so; the player's first shot of a one-pellet weapon flies straight (0x1CF061).
    struct FireModeData
    {
        /// Pellets a shot fires, each traced on its own (0x1DC8DF).
        std::int32_t Pellets;
        /// Ricochets a pellet may make (0x1DC608).
        std::int32_t Ricochets;
        float Spread;                  ///< The spread's base, from the first shot.
        Padding<0x14 - 0x0C> UnknownC; ///< Unmapped bytes before Range.
        /// How far a pellet reaches, in metres (0x1DBF60).
        float Range;
        /// The damage of a hit at the muzzle. Launcher modes use this field for initial speed (USA 0x1E2CBC and 0x1E8736).
        ///
        /// @note A hit with the share s of Range still ahead does Damage × (Falloff + (1 − Falloff) × s) (0x1D8A73).
        float Damage;
        float Falloff; ///< The share of Damage a hit at the end of Range does.
        /// Seconds between shots. The primary fire paths copy this to WeaponInstance::Wait at 0x1EFC94 and 0x1EFCA6.
        float ShotInterval;
        Padding<0x28 - 0x24> Unknown24; ///< Unmapped bytes before HeatSpread.
        float HeatSpread;               ///< The spread added once the weapon fired for HeatTime.
        /// Seconds of firing without a pause after which HeatSpread is added whole; zero adds none.
        float HeatTime;
    };

    static_assert(sizeof(FireModeData) == 0x30 && offsetof(FireModeData, ShotInterval) == 0x20);
    static_assert(offsetof(FireModeData, Spread) == 0x08 && offsetof(FireModeData, Range) == 0x14 && offsetof(FireModeData, Damage) == 0x18);
    static_assert(offsetof(FireModeData, Falloff) == 0x1C && offsetof(FireModeData, HeatSpread) == 0x28 && offsetof(FireModeData, HeatTime) == 0x2C);

    /// Weapon settings shared by the fire modes and the camera update.
    ///
    /// @note The 17 primary records in GlobData.bin start at 0x1BF330 and repeat every 0x1E0 bytes on USA
    ///       and EU discs. Fire mode setup at 0x1C27B2 selects the first record for the player and the
    ///       second at offset 0x30 for everyone else.
    struct WeaponOptics
    {
        FireModeData Player; ///< Primary shot settings for the player.
        FireModeData AI;     ///< Primary shot settings for other characters.
        /// Rounds in a full magazine. The reload check compares this with FireMode::Rounds at 0x1EF4E2.
        std::uint32_t MagazineSize;
        /// Index in Inventory::Ammo, used by the reload check at 0x1EF4CE and the refill at 0x1EFC19.
        std::uint32_t AmmoKind;
        Padding<0x80 - 0x68> Unknown68; ///< Magazine parameters.
        Vector4 Barrel;                 ///< Muzzle in the held weapon's frame, transformed at 0x176D0E on USA.
        std::uint32_t FireType;         ///< Mode identifier copied at 0x1C2760.
        Padding<4> Unknown94;           ///< Additional mode settings.
        std::uint32_t Burst;            ///< Burst length used by fire mode initialization.
        Padding<0xA0 - 0x9C> Unknown9C; ///< Unmapped bytes before Secondary.
        /// Optional secondary mode. USA 0x1C9B06 follows this pointer on the second pass and
        /// 0x1C9B61 assigns the resulting fire mode to WeaponInstance::Secondary.
        GPointer<const WeaponOptics> Secondary;
        Padding<0xB4 - 0xA4> UnknownA4; ///< Unmapped bytes before Zoom.
        /// The magnification the sight aims at, a scope's second step's, and the share it closes on its zoom in a
        /// step.
        float Zoom;
        float HighZoom; ///< Magnification at the second scope step.
        float Rate;     ///< Fraction of the remaining zoom change applied per step.
        /// Whether the sight is a scope, which zooms in steps.
        std::uint8_t Scoped;
        Padding<0x1E0 - 0xC1> UnknownC1; ///< Remaining mode flags, effects and animation settings.
    };

    static_assert(sizeof(WeaponOptics) == 0x1E0 && offsetof(WeaponOptics, Player) == 0 && offsetof(WeaponOptics, AI) == 0x30);
    static_assert(offsetof(WeaponOptics, MagazineSize) == 0x60 && offsetof(WeaponOptics, AmmoKind) == 0x64);
    static_assert(offsetof(WeaponOptics, Barrel) == 0x80 && offsetof(WeaponOptics, FireType) == 0x90);
    static_assert(offsetof(WeaponOptics, Secondary) == 0xA0 && offsetof(WeaponOptics, Burst) == 0x98);
    static_assert(offsetof(WeaponOptics, Zoom) == 0xB4 && offsetof(WeaponOptics, HighZoom) == 0xB8);
    static_assert(offsetof(WeaponOptics, Rate) == 0xBC && offsetof(WeaponOptics, Scoped) == 0xC0);

    /// First-person billboard stages read by the draw at 0x16B1E0.
    struct MuzzleProfile
    {
        Padding<8> Unknown0;                    ///< Unmapped bytes before ThirdPerson.
        std::uint64_t ThirdPerson;              ///< Particle effect key passed to 0x169960 at 0x1DB8FD.
        Padding<0x20 - 0x10> Unknown10;         ///< Unmapped bytes before Textures.
        std::array<GPointer<void>, 3> Textures; ///< Native flash images, absent for particle-only effects.
        std::uint32_t Tint;                     ///< Packed colour before the stage alpha is applied.
        std::array<std::uint32_t, 3> Alpha;     ///< Opacity of each stage, from 0 to 255.
        std::array<float, 3> Size;              ///< Half extent before the game's transform scales it by 0.2.
        float SuppressorOffset;                 ///< Additional translation along the barrel with a suppressor.
        float Rotation;                         ///< Range of the random roll in degrees.
    };

    static_assert(offsetof(MuzzleProfile, ThirdPerson) == 8);
    static_assert(offsetof(MuzzleProfile, Textures) == 0x20 && offsetof(MuzzleProfile, Tint) == 0x2C);
    static_assert(offsetof(MuzzleProfile, Alpha) == 0x30 && offsetof(MuzzleProfile, Size) == 0x3C);
    static_assert(offsetof(MuzzleProfile, SuppressorOffset) == 0x48 && offsetof(MuzzleProfile, Rotation) == 0x4C);

    /// A weapon the game knows, by the order it numbers them in (WeaponInstance::ID).
    struct WeaponDefinition
    {
        /// The ResourceKey of its name, as BG1_SNR, by which the levels and the spawns name it.
        std::uint64_t Name;
        GPointer<const WeaponOptics> Optics; ///< Sight settings supplied to instances of this definition.
        Padding<4> UnknownC;                 ///< Unmapped bytes before Flash.
        GPointer<const MuzzleProfile> Flash; ///< Settings selected when the weapon fires (0x159CD0).
        Padding<0x20 - 0x14> Unknown14;      ///< Unmapped bytes to the end of WeaponDefinition.
    };

    static_assert(sizeof(WeaponDefinition) == 0x20 && offsetof(WeaponDefinition, Optics) == 0x08);

    static_assert(offsetof(WeaponDefinition, Flash) == 0x10);

    /// First-person flash passed as six immediate vertices to the draw at 0xD4B09.
    struct MuzzleFlash
    {
        Padding<6 * 32> Unknown0;                    ///< Two triangles in the local muzzle plane.
        float Angle;                                 ///< Roll applied by the game to the billboard.
        GPointer<const WeaponDefinition> Definition; ///< Weapon that initiated this flash.
        std::uint8_t Variant;                        ///< Chosen texture.
        std::uint8_t Stage;                          ///< Reset on fire at 0x159D82 and advanced at 0x15E6C0. Three is idle.
    };

    static_assert(offsetof(MuzzleFlash, Angle) == 0xC0 && offsetof(MuzzleFlash, Definition) == 0xC4);
    static_assert(offsetof(MuzzleFlash, Variant) == 0xC8 && offsetof(MuzzleFlash, Stage) == 0xC9);

    /// Contiguous definitions indexed by the game's weapon number.
    struct WeaponTable
    {
        Padding<0x01> Unknown0;                       ///< Unmapped bytes before Count.
        std::uint8_t Count;                           ///< Number of definitions available for lookup.
        Padding<0x04 - 0x02> Unknown2;                ///< Unmapped bytes before Definitions.
        GPointer<const WeaponDefinition> Definitions; ///< First definition, indexed by WeaponInstance::ID.
    };

    static_assert(offsetof(WeaponTable, Count) == 0x01 && offsetof(WeaponTable, Definitions) == 0x04);

    /// The weapons the game knows, and the pools their instances and fire modes come from.
    struct WeaponDatabase
    {
        /// USA 0x1C258E allocates 0x31F0 bytes and 0x1C25A6 requests 47 occupancy bytes.
        static constexpr std::size_t InstanceCount = 47;
        /// USA 0x1C25BF allocates 0x708 bytes and 0x1C25D1 requests 50 occupancy bytes.
        static constexpr std::size_t ModeCount = 50;

        GPointer<const WeaponTable> Table;  ///< Definition table owned by the game.
        GPointer<WeaponInstance> Instances; ///< Pool of 0x110-byte records indexed by 0x1E2A68.
        GPointer<std::uint8_t> Occupied;    ///< One byte per pooled weapon cleared by 0x1E2A8F.

        GPointer<FireMode> Modes;            ///< Pool indexed at 0x1C9B2B.
        GPointer<std::uint8_t> ModeOccupied; ///< One byte per fire mode set at 0x1C9B53.

        /// Guest cell holding the database.
        ///
        /// @note Read by the weapons' construction (0x1C9FBD) and their lookup's callers (0x1DA5AB, 0x1E88D0).
        FOUNDRY_API static GPointer<GPointer<WeaponDatabase>>::Resolved Current;
        /// Maps noise classes 1 through 18 to a weapon index, or -1 when absent.
        /// @note 0x205D6B selects the attacker's weapon for the death sequence.
        FOUNDRY_API static GPointer<const std::int8_t>::Resolved NoiseWeapons;
        /// Reverse table, indexed by the live weapon definition number (0x17D57A).
        FOUNDRY_API static GPointer<GPointer<const std::uint32_t>>::Resolved NoiseClasses;
        /// The number of the weapon whose name hashes to the one given, or -1; thiscall, the database in ECX, ret
        /// 8.
        FOUNDRY_API static GFunction<std::int8_t(InRegister<bjit::guest::Register::ECX, GPointer<WeaponDatabase>>, std::uint64_t)>::Resolved Find;
        /// Makes a weapon for a character from the pool of instances.
        ///
        /// @note (database in EDI, owner, weapon's number, 0): takes the first free instance, whose search has no
        ///       end where none is, and initializes it (WeaponInstance::Initialize). The player's weapon also counts
        ///       as found in the mission's statistics (0x1CEE62). The caller puts it in a slot. Ret 0xC.
        FOUNDRY_API static GFunction<GPointer<WeaponInstance>(InRegister<bjit::guest::Register::EDI, GPointer<WeaponDatabase>>, GPointer<Character>, std::uint32_t, std::uint32_t)>::Resolved Create;

        /// Reads the resolved database cell.
        ///
        /// @return The borrowed database, or null before creation.
        static WeaponDatabase* Get() noexcept
        {
            return Current->Get();
        }

        /// @param id Zero-based weapon definition.
        /// @return Whether the two native allocation loops can find space for this weapon and all its modes.
        /// @note Call on the title thread immediately before Create. Neither 0x1CEE10 nor 0x1C9B14 bounds its search.
        bool CanCreate(std::uint32_t id) const noexcept
        {
            const auto* entry = Definition(id);
            if (!entry || !entry->Optics || !Instances || !Occupied || !Modes || !ModeOccupied)
                return false;
            const auto* used = Occupied.Get();
            const auto* modes = ModeOccupied.Get();
            const auto needed = entry->Optics->Secondary ? 2 : 1;
            return std::find(used, used + InstanceCount, 0) != used + InstanceCount && std::count(modes, modes + ModeCount, 0) >= needed;
        }

        /// Looks up a definition by number.
        ///
        /// @param id Zero-based definition index.
        /// @return The game's definition, or null if the table or its storage is absent or @p id is out of range.
        const WeaponDefinition* Definition(std::uint32_t id) const noexcept
        {
            return Table && Table->Definitions && id < Table->Count ? &Table->Definitions[id] : nullptr;
        }
    };

    /// Live game object reused when its owner changes equipment.
    struct WeaponInstance
    {
        /// State while a magazine is changed (0x134A90).
        static constexpr std::uint32_t Reloading = 4;
        /// State while rounds go into a tube one after another, after the opening movement in the state before it
        /// (0x1BB37B).
        static constexpr std::uint32_t LoadingSingly = 6;

        /// The weapon's number, as the trigger profiles list them.
        std::uint8_t ID;
        Padding<0x10 - 0x1> Unknown1;   ///< Unmapped bytes before Aim.
        Vector4 Aim;                    ///< Target the AI writes for the barrel.
        Padding<0xD8 - 0x20> Unknown20; ///< Weapon transforms and other state.
        /// 0 when idle, 1 during fire and 9 while raising a newly equipped launcher.
        std::uint32_t State;
        /// Remaining game time before another fire update can succeed.
        ///
        /// @note The seconds before the weapon may fire again, which the fire update at 0x1EEFD0 counts down by
        ///       the clock's step.
        float Wait;
        /// Seconds it has fired without a pause, which widens its shots' spread (FireModeData::HeatTime).
        ///
        /// @note The fire update adds the clock's step while State is 1 and clears it otherwise (0x1F0210).
        float FiringTime;
        /// What its shots' spread is multiplied by: 1 from its making (0x1C2857).
        float SpreadScale;
        GPointer<const WeaponDefinition> Definition; ///< Database entry for the current instance.
        /// The weapon's sight, if it has one to aim down.
        GPointer<WeaponOptics> Optics;
        GPointer<Character> Owner;          ///< Character holding the instance.
        GPointer<FireMode> Primary;         ///< Primary fire mode borrowed from the game's pool.
        GPointer<FireMode> Secondary;       ///< Secondary fire mode borrowed from the game's pool.
        GPointer<Inventory> InventoryOwner; ///< Inventory attached at 0x1C9FB1.
        Padding<2> Unknown100;              ///< Unmapped bytes before Stage.
        /// A scope's zoom step, 1 or 2.
        std::uint8_t Stage;
        Padding<0x105 - 0x103> Unknown103; ///< Unmapped bytes before Aiming.
        std::uint8_t Aiming;               ///< Whether the instance is in its aiming state.
        Padding<1> Unknown106;             ///< Unmapped bytes before ScopeReady.
        /// Whether the scope is up, ready to zoom.
        std::uint8_t ScopeReady;
        std::uint8_t Suppressed;           ///< Whether the suppressor is fitted.
        Padding<0x10B - 0x109> Unknown109; ///< Unmapped bytes before Empty.
        /// Whether neither the weapon nor its owner has rounds for it left; SetRounds keeps it.
        std::uint8_t Empty;
        Padding<0x110 - 0x10C> Unknown10C; ///< Unmapped bytes to the end of WeaponInstance.

        /// Resolves the weapon's melee contact at the strike animation marker.
        ///
        /// @note USA 0x1E899F loads the equipped instance into ESI. 0x1E2D80 reads its owner, queries
        ///       targets and dispatches the strike. Plain ret at 0x1E2F36.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<WeaponInstance>>)>::Resolved Melee;

        /// Advances the game object's firing state.
        ///
        /// @note At 0x1EEFD0 the game reads the instance from the stack and returns with ret 0x20.
        FOUNDRY_API static GFunction<void(GPointer<WeaponInstance>, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t)>::Resolved UpdateFire;
        /// Returns the fire modes to the game and detaches the instance.
        ///
        /// @note Gives the instance in EBX's fire modes back to their pool and clears its owner, as the game's
        ///       swap does before it makes the instance another weapon (0x1E88F3). Plain ret.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EBX, GPointer<WeaponInstance>>)>::Resolved Release;
        /// Assigns a pooled instance and its modes to a character.
        ///
        /// @note (weapon number in AL, owner in ECX, instance in EDX, 0): makes the instance that weapon, the
        ///       owner's, its fire modes from the pool, loaded as the weapon is given, as the weapons' pool does
        ///       (0x1CEE49) and the game's swap (0x1E8907). Ret 4.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, std::uint32_t>, InRegister<bjit::guest::Register::ECX, GPointer<Character>>, InRegister<bjit::guest::Register::EDX, GPointer<WeaponInstance>>, std::uint32_t)>::Resolved Initialize;
        /// Sets the rounds in the weapon.
        ///
        /// @note (instance in EAX, rounds in CX): sets Primary's Rounds, and Empty by whether they are zero and the
        ///       owner's inventory has no ammunition of the weapon's kind. Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<WeaponInstance>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>)>::Resolved SetRounds;
    };

    static_assert(offsetof(WeaponInstance, Aim) == 0x10 && offsetof(WeaponInstance, State) == 0xD8 && offsetof(WeaponInstance, Wait) == 0xDC && offsetof(WeaponInstance, FiringTime) == 0xE0);
    static_assert(offsetof(WeaponInstance, SpreadScale) == 0xE4 && offsetof(WeaponInstance, Definition) == 0xE8);
    static_assert(offsetof(WeaponInstance, Optics) == 0xEC && offsetof(WeaponInstance, Owner) == 0xF0 && offsetof(WeaponInstance, Primary) == 0xF4);
    static_assert(offsetof(WeaponInstance, Secondary) == 0xF8 && offsetof(WeaponInstance, Stage) == 0x102);
    static_assert(offsetof(WeaponInstance, Aiming) == 0x105 && offsetof(WeaponInstance, ScopeReady) == 0x107);
    static_assert(offsetof(WeaponDatabase, Modes) == 0xC && offsetof(WeaponDatabase, ModeOccupied) == 0x10);
    static_assert(offsetof(WeaponDatabase, Instances) == 4 && offsetof(WeaponDatabase, Occupied) == 8);
    static_assert(offsetof(WeaponInstance, Suppressed) == 0x108 && offsetof(WeaponInstance, Empty) == 0x10B && sizeof(WeaponInstance) == 0x110);

    /// First-person animation response to view movement.
    ///
    /// @note The weapon's motion in the view; the sway's update at 0x1E6392 has it in EAX.
    struct WeaponMotion
    {
        Padding<0x104> Unknown0; ///< Unmapped bytes before Sway.
        /// How far the sway closes on the view's motion in a step.
        std::array<float, 2> Sway;
    };

    static_assert(offsetof(WeaponMotion, Sway) == 0x104);

    /// One transition stored in a clip's fade table.
    struct AnimationFade
    {
        Padding<0x18> Unknown0; ///< Unmapped bytes before Mode.
        /// 2 fades the animation out.
        std::uint32_t Mode;
        Padding<0x24 - 0x1C> Unknown1C; ///< Unmapped bytes before Active.
        std::uint16_t Active;           ///< Nonzero while this slot participates in a transition.
        Padding<2> Unknown26;           ///< Unmapped bytes to the end of AnimationFade.
    };

    static_assert(sizeof(AnimationFade) == 0x28 && offsetof(AnimationFade, Mode) == 0x18 && offsetof(AnimationFade, Active) == 0x24);

    /// Playback and transition data for one first-person animation.
    struct AnimationClip
    {
        /// The hash of the weapon's firing loop.
        static constexpr std::uint32_t FireLoop = 0x6D9D2AC0;

        Padding<0x10> Unknown0; ///< Unmapped bytes before Type.
        std::uint32_t Type;     ///< Playback category used to recognize loops.
        Padding<4> Unknown14;   ///< Unmapped bytes before Hash.
        std::uint32_t Hash;     ///< Name hash compared against FireLoop.
        /// Length of the animation in frames.
        ///
        /// @note The clip's length in frames, which a reload's blur holds for (0x17B30F).
        float Frames;
        Padding<0x88 - 0x20> Unknown20;     ///< Unmapped bytes before Fades.
        std::array<AnimationFade, 8> Fades; ///< Transition slots indexed by FadeSlot.
        /// The fade the clip started last.
        std::int16_t FadeSlot;
    };

    static_assert(offsetof(AnimationClip, Type) == 0x10 && offsetof(AnimationClip, Hash) == 0x18 && offsetof(AnimationClip, Frames) == 0x1C);
    static_assert(offsetof(AnimationClip, Fades) == 0x88 && offsetof(AnimationClip, FadeSlot) == 0x1C8);

    /// Player animation state passed to Update.
    ///
    /// @note A player's animation, which the update at 0x17B130 takes as its one argument.
    struct AnimationController
    {
        GPointer<Character> Owner;        ///< Character whose animation is playing.
        Padding<0x54 - 0x4> Unknown4;     ///< Unmapped bytes before Clip.
        GPointer<AnimationClip> Clip;     ///< Animation currently being advanced.
        Padding<0x5C - 0x58> Unknown58;   ///< Unmapped bytes before Name.
        char Name[13];                    ///< Fixed-size clip name checked for animation suffixes.
        Padding<0x90 - 0x69> Unknown69;   ///< Unmapped bytes before Previous.
        GPointer<AnimationClip> Previous; ///< Clip being replaced by the current one.

        /// @return Whether the active clip is a firing cycle, including alternate shots.
        bool IsFiring() const noexcept
        {
            constexpr std::array<std::string_view, 6> Shots = { "S_100", "S_110", "S_114", "S_130", "S_170", "S_176" };
            const std::string_view clip(Name, std::find(Name, Name + sizeof(Name), '\0'));
            return std::ranges::any_of(Shots, [clip](std::string_view suffix)
            {
                return clip.ends_with(suffix);
            });
        }

        /// Advances the player's animation and its transitions.
        FOUNDRY_API static GFunction<void(GPointer<AnimationController>)>::Resolved Update;
    };

    static_assert(offsetof(AnimationController, Clip) == 0x54 && offsetof(AnimationController, Name) == 0x5C);
    static_assert(offsetof(AnimationController, Previous) == 0x90);

    /// One of a weapon's ways of firing, its Primary or its Secondary, borrowed from the weapons' pool.
    ///
    /// @note The weapon's fire update fires one through Fire (0x1EF8E7 for the primary, 0x1EFE96 for the
    ///       secondary). The fire routine hands it to the bullets it launches (0x1DB7B0) and the impacts it delays
    ///       (0x1BAA40); a bullet keeps it until it lands, and the hit (0x1DB910) receives it again.
    struct FireMode
    {
        std::uint32_t Type; ///< The fire routine compares this with 4 (0x1DBDAB).
        /// The weapon it belongs to: the fire routine reads its number, optics and owner (0x1DBD61), and the hit its
        /// definition (0x1DB9A5).
        GPointer<const WeaponInstance> Weapon;
        GPointer<const WeaponOptics> Settings; ///< Full fire configuration selected at 0x1C2760.
        /// What its shots do (0x1DBF4F).
        GPointer<const FireModeData> Data;
        GPointer<WeaponSound> Sound; ///< Voice claimed for AI weapons at 0x1C2814, ticked by the weapon at 0x1F02A8.
        /// Remaining reserve sampled across the game's fire update; firing the secondary takes one from it.
        std::uint32_t Reserve;
        /// Remaining count sampled across the game's fire update; firing the primary takes one from it.
        std::uint16_t Rounds;
        Padding<0x24 - 0x1A> Unknown1A; ///< USA 0x1C9B31 multiplies the mode index by nine DWORDs.

        /// Fires the weapon once: a bullet or a shotgun's pellets.
        ///
        /// @note (fire mode): ret 4. For the player's character (its controller's type 2, 0x1DBD6A), launches
        ///       bullets that travel (0x1DC0D1). For others, traces each pellet's path at once (0x1DC0DB), ricochets
        ///       included, keeping ShotTrace in its frame, and hits or misses at the end of each segment.
        FOUNDRY_API static GFunction<void(GPointer<FireMode>)>::Resolved Fire;
    };

    static_assert(offsetof(FireMode, Sound) == 0x10);
    static_assert(offsetof(FireMode, Weapon) == 0x04 && offsetof(FireMode, Data) == 0x0C && offsetof(FireMode, Reserve) == 0x14 && offsetof(FireMode, Rounds) == 0x18);

    /// A bullet's hit on a character: the arguments of the character's bullet handler, its vtable's +0x20, as the
    /// hit (0x1D89E0) pushes them, the first at [EBP + 8] in the handler once it set its frame.
    ///
    /// @note The AI's shots reach the player's handler (0x1ED990) from the fire routine at once (0x1DC796), or
    ///       from the delayed impacts' update (0x1E1778, through 0x1DBCEB) for a shot beyond 20 m. It hurts the
    ///       player only while the shooter's brain allows (its +0x4D, which the firing behaviour's start clears for
    ///       a blank burst, 0x1A2534), by Damage, whatever the part.
    struct BulletHit
    {
        Padding<0x04> Unknown0; ///< The hit's record, ESI at the hit.
        /// Which way the bullet flew, of unit length.
        GPointer<const Vector4> Direction;
        /// What the hit does, by the fire mode's Damage and Falloff.
        float Damage;
        /// The part of the character it hit, the record's byte at +0x2C.
        std::uint32_t Part;
        /// The number of the weapon that fired, WeaponInstance::ID widened with its sign.
        std::int32_t Weapon;
        /// The character that fired.
        GPointer<Character> Shooter;
    };

    static_assert(offsetof(BulletHit, Direction) == 0x04 && offsetof(BulletHit, Damage) == 0x08 && offsetof(BulletHit, Weapon) == 0x10 && offsetof(BulletHit, Shooter) == 0x14);

    /// The fire routine's locals while it traces a pellet's path, from its stack pointer, which stays at the
    /// frame's base from the trace loop's head (0x1DC210) through its raycasts' join (0x1DC33A).
    ///
    /// @note Each pass of the loop traces one straight segment: from the muzzle, then from each ricochet's point.
    ///       The raycasts join with the result in Hit, then a hit applies, or a miss draws its tracer (0x1DC81E). A
    ///       shooter within the player's reach hits at once at Origin (0x1DC16B), skipping the raycasts.
    struct ShotTrace
    {
        Padding<0x12> Unknown0;         ///< Unmapped locals before Hit.
        std::uint8_t Hit;               ///< At the join, whether the raycast hit something (0x1DC259, 0x1DC331).
        Padding<0x24 - 0x13> Unknown13; ///< Unmapped locals before Ricochets.
        /// The pellet's ricochets so far: zero for its first segment (0x1DBF71), one more after each (0x1DC718).
        std::int8_t Ricochets;
        Padding<0x30 - 0x25> Unknown25; ///< Unmapped locals before Origin.
        /// Where the segment starts: the muzzle (0x1DC003), then the ricochet's point (0x1DC703). A surface the
        /// bullet passes through moves it past that surface before the join (0x1DC327).
        Vector4 Origin;
        /// Which way it flies, of unit length, reflected at each ricochet (0x1DC6FA).
        Vector4 Direction;
        Padding<0x70 - 0x50> Unknown50; ///< Unmapped locals before Impact.
        /// At the join, where the raycast hit when Hit is set: the hit record's position (0x1DC249, 0x1DC276).
        Vector4 Impact;
        Padding<0xB0 - 0x80> Unknown80; ///< Unmapped locals before End: the rest of the hit record.
        /// Where the segment ends if nothing is hit: Origin plus Direction times the range left (0x1DC044, 0x1DC710).
        Vector4 End;
    };

    static_assert(offsetof(ShotTrace, Hit) == 0x12 && offsetof(ShotTrace, Ricochets) == 0x24 && offsetof(ShotTrace, Origin) == 0x30);
    static_assert(offsetof(ShotTrace, Direction) == 0x40 && offsetof(ShotTrace, Impact) == 0x70 && offsetof(ShotTrace, End) == 0xB0);
    static_assert(offsetof(WeaponInstance, InventoryOwner) == 0xFC && offsetof(WeaponOptics, FireType) == 0x90 && sizeof(FireMode) == 0x24);
    static_assert(sizeof(FireMode) * WeaponDatabase::ModeCount == 0x708 && sizeof(WeaponInstance) * WeaponDatabase::InstanceCount == 0x31F0);
}
