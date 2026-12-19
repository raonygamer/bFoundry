#pragma once

#include <foundry/GFunction.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/Padding.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Physics.hpp>

#include <runner/dsound/DSoundLayout.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's sounds where they start in the world, and the voices that play them (USA default.xbe): the AI's weapons,
/// impacts, explosions, bullets passing by, the sound system's voices, channels and waves, and the sound memory
/// they play from.

namespace black
{
    using foundry::GFunction;
    using foundry::GPointer;
    using foundry::InRegister;
    using foundry::Padding;

    /// What an AI weapon's sound plays, which the sound system finds by the weapon's definition (0x13FD40).
    struct WeaponSoundDefinition
    {
        Padding<0xAC> Unknown0; ///< Unmapped bytes before Looping.
        /// Whether its shots start and keep a loop, which a pause in the firing ends, rather than each sounding once.
        ///
        /// @note Read by a shot's signal (0x13FC3A): with it set, the shot starts the loop and marks the weapon
        ///       firing; without it, the shot asks for one sound.
        std::uint8_t Looping;
    };

    /// The sound of one AI character's weapon, from the AI weapons' pool, which each firing of it signals.
    ///
    /// @note The pool holds these in 0x80-byte steps (0x14570A). A firing setup claims one for an AI owner
    ///       (0x1C280C), sets it up for the weapon (0x1C2839), and keeps it, which the fire routine's signal
    ///       (0x1DB881) and the weapon's frame update (0x1F029B) read.
    struct WeaponSound
    {
        /// Phase that a shot of a looping weapon moves a ready sound to (0x13FC52).
        static constexpr std::uint32_t Started = 3;
        /// Phase the frame update holds the loop through, as it does Started (0x13FC9F).
        static constexpr std::uint32_t Looping = 4;

        Padding<0x10> Unknown0; ///< Unmapped bytes before Position.
        /// Where it sounds, which each shot's signal copies from the shooter (0x13FC30).
        Vector4 Position;
        Padding<0x58 - 0x20> Unknown20; ///< Unmapped voices, which the setup fills (0x14582D).
        /// What it plays; null until its setup, and a shot's signal does nothing without it (0x13FC23).
        GPointer<const WeaponSoundDefinition> Definition;
        /// Its phase: Started and Looping while its loop sounds, 7 once released (0x13FB62).
        std::uint32_t State;
        Padding<0x78 - 0x60> Unknown60; ///< Unmapped timers, which shots and the frame update count down.
        /// Set while a weapon owns it: the pool claims the first one clear (0x13FB83).
        std::uint8_t Claimed;
        Padding<0x80 - 0x79> Unknown79; ///< Unmapped flags to the end of WeaponSound.

        /// Signals one shot of its weapon: where it was fired from, and how long until the next shot keeps the
        /// loop going.
        ///
        /// @note (sound in EAX, position, interval): the fire routine's signal (0x1DB89C), with the interval from
        ///       the firing's settings; the AI's sniping (0x1AC139) and a further firing (0x1E881B) pass zero. Ret 8.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<WeaponSound>>, GPointer<const Vector4>, float)>::Resolved Fire;
        /// Runs its phases for the frame: ends a loop that no shot renewed, and counts a tail down.
        ///
        /// @note (sound in EAX, seconds): from the weapon's frame update, once for each firing that has a sound
        ///       (0x1F02A8, 0x1F02BF). Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<WeaponSound>>, float)>::Resolved Update;

        /// @return Whether a shot's signal has its loop sounding.
        bool IsLooping() const noexcept
        {
            return State == Started || State == Looping;
        }
    };

    static_assert(offsetof(WeaponSound, Position) == 0x10 && offsetof(WeaponSound, Definition) == 0x58 && offsetof(WeaponSound, State) == 0x5C);
    static_assert(offsetof(WeaponSound, Claimed) == 0x78 && sizeof(WeaponSound) == 0x80);
    static_assert(offsetof(WeaponSoundDefinition, Looping) == 0xAC);

    /// One sound asked of the impact player: what struck what, how hard, and where.
    ///
    /// @note Built on the stack by each of the impact player's callers, such as a bullet's hit (0x146AD0), and
    ///       copied into the player's queue whole (0x13FF95 to 0x13FFDA).
    struct ImpactRequest
    {
        /// Unmapped: the sound's group (+0x0, 0x146B47) and the surface's material (+0x4), each an index into the
        /// bank's table at +0x30 (0x13FE57), and levels (+0x8 to +0x10), the first two of which pick a band of the
        /// sample (0x13FE70).
        Padding<0x20> Unknown0;
        /// Where it sounds, which the queue copies with movaps (0x13FFC3).
        Vector4 Position;
        /// What kind of sound it is, which picks the sample (0x13FEAA) and which a frame plays only the nearest
        /// contesting sound of (0x145AF6): 5 for a bullet's hit (0x146BC8).
        std::uint32_t Kind;
        /// Unmapped category (+0x34, 0x146BD0), which picks the sample's chance (0x13FF48), to the end of the part
        /// the queue copies.
        Padding<0x40 - 0x34> Unknown34;
    };

    static_assert(offsetof(ImpactRequest, Position) == 0x20 && offsetof(ImpactRequest, Kind) == 0x30 && sizeof(ImpactRequest) == 0x40);

    /// One of the sounds the impact player queued for the frame.
    ///
    /// @note 0x50 bytes a sound in the queue (0x13FF97).
    struct ImpactEntry
    {
        ImpactRequest Request; ///< The request, as the queue copies it.
        /// The sample it plays: its index in the bank's samples at +0x34 (0x14E801), which the frame's Resolve finds,
        /// or below 0 for none.
        std::int32_t Sample;
        /// Whether it stays silent this frame, nonzero: clear when queued (0x13FFE9), then set or cleared by the
        /// frame's choice of the contesting sounds (0x145B0E), by Resolve (0x145A29) and by the contesting sounds'
        /// chance (0x13FF5B). Play skips it when set (0x14E7E5).
        std::uint8_t Silent;
        /// Whether it contests, nonzero: the low byte of the flag it was queued with (0x13FFFA). A contesting sound
        /// plays only if it is the nearest of its kind to the listener among the frame's sounds (0x145A40), and
        /// then by its sample's chance (0x13FEF0); the others always play.
        std::uint8_t Contested;
        Padding<0x50 - 0x46> Unknown46; ///< Unmapped bytes to the next sound.
    };

    static_assert(offsetof(ImpactEntry, Sample) == 0x40 && offsetof(ImpactEntry, Silent) == 0x44 && offsetof(ImpactEntry, Contested) == 0x45 && sizeof(ImpactEntry) == 0x50);

    /// The player of impact and collision sounds: bullet hits, bodies, debris and objects striking the world.
    ///
    /// @note The sound output's player at +0x10 (0x146B30). Its callers queue requests, at most Capacity a frame,
    ///       which each of the sound output's frame updates then sorts out and plays: it chooses which contesting
    ///       sounds play (0x145A40), finds their samples (Resolve), lets each contesting sound play by its sample's
    ///       chance (0x13FEF0), and plays them (Play), at 0x151694 to 0x1516A5, 0x15534E to 0x15535F and 0x155A46
    ///       to 0x155A57.
    struct ImpactSound
    {
        /// The most sounds it queues in a frame (0x13FF8F).
        static constexpr std::uint32_t Capacity = 0x40;

        Padding<0xD0> Unknown0;                   ///< Unmapped bytes before Queued.
        std::array<ImpactEntry, Capacity> Queued; ///< The frame's sounds, the first Count of them.
        /// Unmapped bytes before Count, from the voices' slots (+0x14D0, 0x1C-byte steps, 0x14E876).
        Padding<0x2410 - 0xD0 - Capacity * sizeof(ImpactEntry)> Unknown14D0;
        std::uint32_t Count; ///< How many of Queued it queued this frame; Play clears it (0x14E942).

        /// Queues one sound for the frame, with whether it contests (ImpactEntry::Contested).
        ///
        /// @note (request in ECX, player in EDX, flag): from each impact's caller, 18 of them, such as a bullet's
        ///       hit (0x146BDC), which passes 1. Only the flag's low byte is kept (0x13FFFA). A full queue drops the
        ///       request. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<const ImpactRequest>>, InRegister<bjit::guest::Register::EDX, GPointer<ImpactSound>>, std::uint32_t)>::Resolved Queue;
        /// Finds the sample of each of the frame's sounds that is not silent, and silences those it finds none for.
        ///
        /// @note (player in EDI): from each of the sound output's frame updates (0x151699, 0x155353, 0x155A4B),
        ///       after their choice of the contesting sounds and before the contesting sounds' chance and Play.
        ///       Looks each up by its request's group, material, levels and kind (0x13FE40), either way round
        ///       (0x140060). Ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDI, GPointer<ImpactSound>>)>::Resolved Resolve;
        /// Plays the frame's queued sounds and clears the queue.
        ///
        /// @note (player in ESI): from each of the sound output's frame updates (0x1516A5, 0x15535F, 0x155A57),
        ///       after their other players. Clears Count at its end (0x14E942). Ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<ImpactSound>>)>::Resolved Play;
    };

    static_assert(offsetof(ImpactSound, Queued) == 0xD0 && offsetof(ImpactSound, Count) == 0x2410);

    /// The player of explosions' sounds, which plays the highest ranked explosion asked for each frame.
    ///
    /// @note The sound output's player at +0x24 (0x1768DA). Its frame update (0x152D00) starts the scheduled parts
    ///       whose time has come (0x152F4C), then the explosion asked for, unless one announced in the same frame
    ///       outranks it, which plays the low quality explosion (EXPLOWQ0, 0x14A3B0) instead.
    struct ExplosionSound
    {
        /// The kind of explosion that has no sound: Request and Announce ignore it (0x142839).
        static constexpr std::int32_t Silent = 6;

        /// Announces an explosion of a kind about to happen at a position, so that a lesser explosion asked for in
        /// the same frame gives way to it.
        ///
        /// @note (kind in ECX, player in EDX, position): when a vehicle or building is about to explode (0x14A084),
        ///       with its EXP_CAR, EXP_TRUCK or EXP_BUILD kind (0x13C690). Ranks the kind by its distance from the
        ///       listener (0x1427EE) and keeps the highest for the frame. Ret 4.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, std::int32_t>, InRegister<bjit::guest::Register::EDX, GPointer<ExplosionSound>>, GPointer<const Vector4>)>::Resolved Announce;
        /// Asks for an explosion of a kind at a position, which the player starts in its frame update if it ranks
        /// highest of those asked for in the frame.
        ///
        /// @note (kind in ECX, position in ESI, player in EDX): from the explosion manager, for each explosion it
        ///       sets off (0x1768E3, 0x162B48), with the kind from the explosion's definition (+0x270). Ranks the
        ///       kind by its distance from the listener, near or past DistantThreshold (0x14289B). Ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, std::int32_t>, InRegister<bjit::guest::Register::ESI, GPointer<const Vector4>>, InRegister<bjit::guest::Register::EDX, GPointer<ExplosionSound>>)>::Resolved Request;
        /// Starts the explosion asked for in the frame, then clears what the frame asked for and announced.
        ///
        /// @note (player): at the end of the player's frame update (0x153083), its only caller. Ret 4.
        FOUNDRY_API static GFunction<void(GPointer<ExplosionSound>)>::Resolved Start;
        /// Schedules a further part of an explosion's sound at a position: after a delay, for a duration.
        ///
        /// @note (player in EDX, position, delay, duration, two words the part keeps): from the explosion manager
        ///       with the delay and duration in the explosion's definition (+0x274, +0x278, 0x176910). Starts at the
        ///       level's time plus the delay (0x13E9AE); at most 16 wait at once. Ret 0x14.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EDX, GPointer<ExplosionSound>>, GPointer<const Vector4>, float, float, std::uint32_t, std::uint32_t)>::Resolved Schedule;
        /// Plays an explosion's low bass sound (EXPBASS) at a position, at a level.
        ///
        /// @note (position, level): from the routine that also sets off the EX_G_WIN effect (0x169566, 0x16952A),
        ///       with the explosion player's bass level (+0x1E4C). Plays through the sound system's one-shot player
        ///       (0x14DF9F), keeping nothing. Ret 8.
        FOUNDRY_API static GFunction<void(GPointer<const Vector4>, float)>::Resolved Bass;
    };

    /// One of the sound system's voices: a sound playing through a DirectSound buffer of its own, placed in the world
    /// by the library or panned by the game.
    ///
    /// @note Its setup (0x8EC60) creates Buffer for the sound it starts (0x8F16D) and fills Placement whole: Size
    ///       0x4C, which covers the Xbox's factors, all 1 (0x8EEAF to 0x8EF0D), and a Mode of HeadRelative for
    ///       Flags' 0x8 and Normal otherwise (0x8EE5E). Its frame update (0x8F290) releases Buffer once the sound
    ///       has ended (0x8F4D7). For a voice that follows something in the world, the update sets Placement's
    ///       position and velocity each frame, x negated as DirectSound's frame has it (0x8DDA0, 0x8DE00), marks
    ///       Flags' 0x10, and on seeing it either pans the voice itself from them, for Flags' 0x1000000 (0x8F6A7),
    ///       or hands Placement to Buffer (0x8F7D4).
    struct SoundVoice
    {
        Padding<0x28> Unknown0;                     ///< Unmapped bytes before Flags.
        std::uint32_t Flags;                        ///< How it plays: placed, panned by the game, changed this frame.
        Padding<0xBC - 0x2C> Unknown2C;             ///< Unmapped bytes before Buffer.
        GPointer<void> Buffer;                      ///< The IDirectSoundBuffer it plays through; null once released.
        runner::dsound::layout::Buffer3D Placement; ///< Its DS3DBUFFER, where its sound comes from.

        /// @param flags Where a voice's Flags are, as the frame update keeps them in EBP (0x8F29F).
        /// @return The voice.
        static GPointer<SoundVoice> FromFlags(bjit::guest::Address flags) noexcept
        {
            return GPointer<SoundVoice>(flags - static_cast<bjit::guest::Address>(offsetof(SoundVoice, Flags)));
        }
    };

    static_assert(offsetof(SoundVoice, Flags) == 0x28 && offsetof(SoundVoice, Buffer) == 0xBC && offsetof(SoundVoice, Placement) == 0xC0);

    /// The format of a wave's samples, as the wave driver takes it.
    ///
    /// @note Each wave BLACK makes at an address of its own fills one for 16-bit mono PCM, with Size the bytes it
    ///       places, Rate 16000 (0x1413D3) or 48000 (0x141B16) and the rest zero, and passes it as both of
    ///       Wave::Create's formats (0x1413A2, 0x141AFD).
    struct WaveFormat
    {
        std::uint32_t Rate; ///< Samples a second.
        /// The codec's GUID: PCM's, or ADPCM's at 0x286180, which the driver compares (0x7E15A).
        GPointer<const void> Codec;
        std::uint32_t Size;           ///< Bytes of samples.
        std::uint8_t Bits;            ///< Bits a sample.
        std::uint8_t Channels;        ///< Channels a frame; only a mono wave can be positional (0x7ED9D).
        Padding<0x1C - 0xE> UnknownE; ///< Unmapped bytes, which BLACK's own waves leave zero (0x1413CA to 0x1413D0).

        /// The PCM codec's GUID, which Codec points at for PCM samples (0x1413C3, 0x141AE9).
        FOUNDRY_API static GPointer<const void>::Resolved PCM;
    };

    static_assert(offsetof(WaveFormat, Codec) == 0x4 && offsetof(WaveFormat, Size) == 0x8 && offsetof(WaveFormat, Channels) == 0xD && sizeof(WaveFormat) == 0x1C);

    /// A sound's samples in sound memory, with their format: what a voice plays.
    ///
    /// @note Made by Create where the sound system's allocation callbacks place it, which WavePlacement directs, and
    ///       undone by Destroy. A SoundSample hands it to the channels that play it.
    struct Wave
    {
        /// Flags' bit of a wave placed in the world, which Create sets for a positional mono wave (0x7EDA3) and its
        /// sample answers voices with (0x13AE0).
        static constexpr std::uint32_t Positional = 0x2;
        /// Flags' bit of a wave in its maker's storage, which Destroy leaves to the maker (0x7EBDC).
        static constexpr std::uint32_t Kept = 0x4;

        Padding<0xC> Unknown0;          ///< Unmapped bytes before Driver.
        GPointer<const void> Driver;    ///< The wave driver's table it was made with: the Xbox's, 0x2C2C38 (0x7ED77).
        WaveFormat Format;              ///< Its samples' format, as made (0x7ED8A).
        WaveFormat PlayFormat;          ///< The format its voices play it in (0x7ED72).
        Padding<0x4C - 0x48> Unknown48; ///< Unmapped bytes before Data.
        GPointer<void> Data;            ///< Its samples, in sound memory.
        Padding<4> Unknown50;           ///< The driver's record of it (0x7ED63).
        std::uint32_t Flags;            ///< How it was made: Positional and Kept among others.
        GPointer<void> Device;          ///< The device it was made on (0x7ED7A).

        /// Makes a wave on a device, its samples where the sound system's allocation callbacks place them.
        ///
        /// @note (device, format, play format, positional, storage): through the Xbox's wave driver (0x7EF50). A
        ///       nonzero positional marks a mono wave Positional (0x7ED9D). Storage of sizeof(Wave) bytes stays the
        ///       caller's, marked Kept (0x7EF61); null takes a wave from the driver's free list. Returns the wave, or
        ///       null on failure. Cdecl.
        FOUNDRY_API static GFunction<GPointer<Wave>(GPointer<void>, GPointer<const WaveFormat>, GPointer<const WaveFormat>, std::uint32_t, GPointer<Wave>)>::Resolved Create;
        /// Undoes Create: frees its samples through the allocation callbacks, its driver's record and formats, and
        /// the wave unless Kept (0x7EBA0).
        ///
        /// @note (wave): cdecl; the sound system's own release jumps to it (0x8CE60).
        FOUNDRY_API static GFunction<void(GPointer<Wave>)>::Resolved Destroy;
    };

    static_assert(offsetof(Wave, Driver) == 0xC && offsetof(Wave, Format) == 0x10 && offsetof(Wave, PlayFormat) == 0x2C);
    static_assert(offsetof(Wave, Data) == 0x4C && offsetof(Wave, Flags) == 0x54 && sizeof(Wave) == 0x5C);

    /// Where the sound system's allocation callbacks place the next wave's samples: at an address the game gives
    /// rather than one they allocate.
    ///
    /// @note The callbacks BLACK installs (0x152BAC): the allocation (0xB7640) returns Location and clears Preset and
    ///       Size, the free (0xB7630) clears Location, and the size query (0xB7610) answers Size while Preset is set.
    ///       Each wave BLACK makes at an address of its own sets the three just before Wave::Create (0x141398,
    ///       0x141B22, 0x14F77E), and a byte at 0x2F3B00 that nothing reads.
    struct WavePlacement
    {
        /// Set while Location and Size are given.
        FOUNDRY_API static GPointer<std::uint8_t>::Resolved Preset;
        /// Where the next wave's samples go.
        FOUNDRY_API static GPointer<GPointer<void>>::Resolved Location;
        /// How many bytes there are.
        FOUNDRY_API static GPointer<std::uint32_t>::Resolved Size;

        /// Places the next wave's samples, as BLACK does before making each wave at an address of its own.
        ///
        /// @param location Where they go: sound memory, which the voices play from.
        /// @param bytes How many bytes there are.
        /// @note Shared by every thread making waves: call it just before Wave::Create, on the same thread.
        static void Set(GPointer<void> location, std::uint32_t bytes) noexcept
        {
            *Size.Get() = bytes;
            *Location.Get() = location;
            *Preset.Get() = 1;
        }
    };

    /// One sound of a bank, its wave and name, which requests play.
    ///
    /// @note 0x20 bytes each in the bank; the pass-by player's lists point at them (0x14DD85). Its virtual methods
    ///       read Data alone: whether it is positional (0x13AE0), its rate (0xB76D0) and its length (0xB7680).
    struct SoundSample
    {
        GPointer<const void> Methods;   ///< Its virtual table: Table for a sample of a wave.
        Padding<4> Unknown4;            ///< Unmapped bytes before Key.
        std::uint64_t Key;              ///< The ResourceKey of its name, as BulletByS0's.
        Padding<0x18 - 0x10> Unknown10; ///< Unmapped bytes before Data.
        GPointer<Wave> Data;            ///< Its wave.
        Padding<0x20 - 0x1C> Unknown1C; ///< Unmapped bytes to the end of SoundSample.

        /// The virtual table of a sample of a wave, which the bank's samples have.
        FOUNDRY_API static GPointer<const void>::Resolved Table;
    };

    static_assert(offsetof(SoundSample, Key) == 0x8 && offsetof(SoundSample, Data) == 0x18 && sizeof(SoundSample) == 0x20);

    /// What a channel is asked to play, and how: Fields says which of its fields apply, and the defaults' at
    /// 0x5652D0 apply for the others (0xBC860).
    struct PlayRequest
    {
        static constexpr std::uint32_t PositionField = 0x1;      ///< Position applies to a positional sample (0xBC90C).
        static constexpr std::uint32_t VelocityField = 0x2;      ///< Velocity applies to a positional sample (0xBC92B).
        static constexpr std::uint32_t SampleField = 0x4;        ///< Sample applies (0xBC886).
        static constexpr std::uint32_t GainField = 0x8;          ///< Gain applies (0xBC8BD).
        static constexpr std::uint32_t LevelField = 0x10;        ///< Level applies (0xBCA73).
        static constexpr std::uint32_t FrequencyField = 0x20;    ///< Frequency applies (0xBC8D6).
        static constexpr std::uint32_t MinDistanceField = 0x100; ///< MinDistance applies to a positional sample (0xBC99B).
        static constexpr std::uint32_t MaxDistanceField = 0x200; ///< MaxDistance applies to a positional sample (0xBC9C1).
        static constexpr std::uint32_t GroupField = 0x800;       ///< Group applies (0xBCB5B).
        static constexpr std::uint32_t PitchField = 0x4000;      ///< Pitch applies (0xBCAC9).
        /// The group of what passes the listener, the bullet-by's (0x14DE68), whose pitch and gain scales the
        /// groups' table at 0x2F3A58 holds.
        static constexpr std::uint8_t PassByGroup = 15;

        Padding<0x30> Unknown0; ///< Unmapped bytes before Position.
        Vector4 Position;       ///< Where it sounds.
        Vector4 Velocity;       ///< How fast that moves, in m/s, which the voice takes (0x8DD60).
        /// What it plays; with SampleField unset, the defaults' sample.
        GPointer<const SoundSample> Sample;
        /// Its gain, which the channel keeps; a request with GainField and a gain of 2^-16 or less does not start
        /// (0xBBD35).
        float Gain;
        /// A level from 0 to 1, which the channel keeps as its gain at the index in its +0x4A (0xBCA8F) and the voice
        /// in millibels at its +0x60 (0x8E550): 1 in the defaults, 0 in the bullet-by's one-shot (0x14DE8A).
        float Level;
        /// Its samples a second; with FrequencyField unset, the sample's rate (0xBC8EC).
        float Frequency;
        Padding<4> Unknown60; ///< Unmapped: a value a sample that is not positional takes (0xBCA26).
        /// Its pitch, which the channel keeps (0xBCAD3); the bullet-by's varies it by Pitch Variance (0x14DE70).
        float Pitch;
        Padding<0x70 - 0x68> Unknown68; ///< Unmapped bytes before MaxDistance.
        float MaxDistance;              ///< The voice's maximum distance, in metres (0x8DE90).
        float MinDistance;              ///< The voice's minimum distance, in metres (0x8DE60).
        Padding<0xA4 - 0x78> Unknown78; ///< Unmapped: the speaker bins' gains at +0x88 among others.
        std::uint32_t Fields;           ///< Which fields apply.
        std::uint8_t Group;             ///< Its volume group, which the channel keeps (0xBCB68).
        Padding<0xB0 - 0xA9> UnknownA9; ///< Unmapped bytes to the end of PlayRequest.

        /// The defaults, which SoundChannel::Play applies for each field Fields leaves out (0xBC89F).
        ///
        /// @note Zero in the image and filled once the sound system starts: in a live level 1, a Gain of 0.125, a
        ///       Level of 1, a MaxDistance of 100 m and a MinDistance of 1 m.
        FOUNDRY_API static GPointer<const PlayRequest>::Resolved Defaults;
    };

    static_assert(offsetof(PlayRequest, Position) == 0x30 && offsetof(PlayRequest, Sample) == 0x50 && offsetof(PlayRequest, Level) == 0x58);
    static_assert(offsetof(PlayRequest, Pitch) == 0x64 && offsetof(PlayRequest, MinDistance) == 0x74 && offsetof(PlayRequest, Fields) == 0xA4);
    static_assert(offsetof(PlayRequest, Group) == 0xA8 && sizeof(PlayRequest) == 0xB0);

    /// One of a player's channels: the voice it plays on, and what it plays.
    ///
    /// @note 0x54 bytes each in their player's pool, with the virtual table at 0x28D050. Its +0x44 to +0x49 index
    ///       its gains for its six speaker bins, which SetSpeakerGains sets, and its +0x4A the gain PlayRequest::Level
    ///       sets.
    struct SoundChannel
    {
        Padding<4> Unknown0;                ///< Its virtual table.
        GPointer<const SoundSample> Sample; ///< What it plays, which Play sets (0xBC895).
        Padding<0x35 - 0x8> Unknown8;       ///< Unmapped bytes before CustomBlock.
        /// Whether its voice keeps a block of its own at +0x1BC, which a manager sets for its channels (0x1404D2);
        /// with it clear, the channel's update gives the voice the default block at 0x28B7FC (0xB7E54). The
        /// bullet-by's one-shot clears it once started (0x14DEA3).
        std::uint8_t CustomBlock;
        Padding<0x38 - 0x36> Unknown36; ///< Unmapped bytes before Voice.
        GPointer<SoundVoice> Voice;     ///< The voice it plays on (0xBAA57).
        Padding<0x54 - 0x3C> Unknown3C; ///< Unmapped bytes to the end of SoundChannel.

        /// Starts a request on the channel.
        ///
        /// @note (culler in EAX, channel, request): ret 8. A request the culler refuses, or that GainField marks
        ///       too quiet, does not start (0xBBCF0); a null culler, as the bullet-by's (0x14DE88), refuses none.
        ///       Gives the voice the sample's wave (0x8E140), applies each field or its default, the speaker bins'
        ///       gains through SetSpeakerGains among them (0xBCA6E), and starts the voice (0xBCC10). Returns whether
        ///       it started.
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<void>>, GPointer<SoundChannel>, GPointer<const PlayRequest>)>::Resolved Play;
        /// Sets the gains of the channel's six speaker bins, and whether they reach a positional wave's voice.
        ///
        /// @note (channel in ESI, the gains of the bins its +0x44 to +0x49 index in order, override): ret 0x1C.
        ///       Nothing without the channel's +0x32 (0xB7EB5). A nonzero override marks the voice's wave with 0x80
        ///       (0x7EF10), which lets the channel's gains reach a positional wave's voice (0x8FB81). The bullet-by's
        ///       one-shot passes FrontGain to the first three, LFEGain to the fourth, SurroundGain to the last two
        ///       and OverridePan (0x14DEC5).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<SoundChannel>>, float, float, float, float, float, float, std::uint32_t)>::Resolved SetSpeakerGains;
    };

    static_assert(offsetof(SoundChannel, Sample) == 0x4 && offsetof(SoundChannel, CustomBlock) == 0x35 && offsetof(SoundChannel, Voice) == 0x38);
    static_assert(sizeof(SoundChannel) == 0x54);

    /// One channel of a pool, as its player hands it out.
    struct SoundChannelSlot
    {
        GPointer<SoundChannel> Channel; ///< The channel.
        /// How long it has been busy, which the pool takes the greatest of when none is free (0xBAA2A).
        std::uint32_t Age;
        std::uint8_t Busy;   ///< Set once handed out (0xBAA93).
        Padding<3> Unknown9; ///< Unmapped bytes to the end of SoundChannelSlot.
    };

    static_assert(offsetof(SoundChannelSlot, Age) == 0x4 && offsetof(SoundChannelSlot, Busy) == 0x8 && sizeof(SoundChannelSlot) == 0xC);

    /// The channels a player plays its sounds on, at the player's start.
    ///
    /// @note The front end's player hands itself to Acquire (0x148BB0), the pass-by player too (0x14DE12), and
    ///       another player its +0x40 (0x14C883).
    struct SoundChannelPool
    {
        std::array<SoundChannelSlot, 48> Slots; ///< The slots, Count of them used.
        std::int32_t Count;                     ///< How many slots it has.

        /// Hands out a channel: the first free, or else the one busy longest, whose voice it stops and releases.
        ///
        /// @note (pool in EAX): plain ret. Stops and releases a busy channel's voice (0x8DF20, 0x8E140) and clears
        ///       its flags but the first, then marks the slot busy and its age zero (0xBAA75). Returns the channel,
        ///       or null for a pool without one.
        FOUNDRY_API static GFunction<GPointer<SoundChannel>(InRegister<bjit::guest::Register::EAX, GPointer<SoundChannelPool>>)>::Resolved Acquire;
        /// Ages the busy slots and frees each whose channel has finished, once a frame.
        ///
        /// @note (pool): ret 4. From each player's frame update, the mission's for the pass-by player first
        ///       (0x1559A2). Frees a slot by its channel's state at +0x2C and flags at +0x30 (0xBAB49).
        FOUNDRY_API static GFunction<void(GPointer<SoundChannelPool>)>::Resolved Update;
    };

    static_assert(offsetof(SoundChannelPool, Count) == 0x240 && sizeof(SoundChannelPool) == 0x244);

    /// The player of what passes the listener: bullets, sniper rounds and RPGs.
    ///
    /// @note The sound output's player at +0x1C (0x168FC1), whose "Bullet By" tuning (named at 0x290808) its
    ///       statics hold. Its bullet-bys play once where the bullet passes closest, unless the sound system has
    ///       surround sound (+0xD39D, 0x14DD7C), when they hold one of four slots at +0x250 that follow the bullet.
    ///       Its "Sniper In" whoosh (0x14A9D0, player in ESI), one of the samples at +0x33C in turn (0x14AA3B), is
    ///       for the sniping behaviour's shot alone (0x1AC113), which plays it at once, from the level's +0xD0 moved
    ///       by half its +0xC0 (0x14AA1A).
    struct PassBySound
    {
        SoundChannelPool Channels; ///< The channels it plays on.

        /// Plays a bullet-by for a segment of a bullet's flight that passes near the listener.
        ///
        /// @note (end in EAX, start in ECX, player): ret 4. From the tracer (0x168FC9), which draws one on 80% of the
        ///       shots asking (0x168E20): the AI's that miss (0x1DC8BD) or hit near (0x1DC4EB), and the player's
        ///       bullets' hits (0x1DBABE). Finds the segment's closest approach to a point half a metre ahead of the
        ///       camera, and plays nothing beyond the "Outer Dist" of 5 m (0x2AB390) or within 0.01 m. The gain is 1
        ///       within the "Ducker Dist" of 1 m (0x2AB394) and falls from 0.5 to 0.1 out to the outer distance.
        ///       Plays one of BulletByS0 to BulletByS5 in turn at that point at once (0x14DD50).
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<const Vector4>>, InRegister<bjit::guest::Register::ECX, GPointer<const Vector4>>, GPointer<PassBySound>)>::Resolved BulletBy;
        /// The "Front Gain" (named at 0x28E024): the bullet-bys' gain on the first three speaker bins.
        ///
        /// @note Zero-filled data that nothing but the tuning writes, read where the bullet-by sets its gains
        ///       (0x14DEBD).
        FOUNDRY_API static GPointer<float>::Resolved FrontGain;
        /// The "LFE Gain" (named at 0x28E00C): the bullet-bys' gain on the fourth speaker bin, 1 (0x14DEB7).
        FOUNDRY_API static GPointer<float>::Resolved LFEGain;
        /// The "Surround Gain" (named at 0x28DFFC): the bullet-bys' gain on the last two speaker bins, 1 (0x14DEA7).
        FOUNDRY_API static GPointer<float>::Resolved SurroundGain;
        /// The "Override Pan" (named at 0x28DFEC): whether the bullet-bys' speaker gains reach their voices, 1
        /// (0x14DEAE).
        FOUNDRY_API static GPointer<std::uint8_t>::Resolved OverridePan;
    };

    static_assert(offsetof(PassBySound, Channels) == 0);

    /// The sound memory the sound system's waves play from, in a partition for the resident sounds and one for the
    /// level's.
    ///
    /// @note The sound system's at +0xD3E4. Its setup (0xBA270, from 0x152BD4) splits the 0x7FC000 bytes of sound
    ///       memory into 0x17E700 resident and 0x67D900 for the level, taken in steps of 0x40 bytes. The resident
    ///       sounds' nine blocks fill theirs exactly (0x2AB588, 0x13EE10). SoundOutput::Configure takes the level's
    ///       blocks from the start of its partition, which the level's release rewinds (0x144195).
    struct SoundArena
    {
        static constexpr std::uint32_t Resident = 0; ///< The resident sounds' partition.
        static constexpr std::uint32_t Level = 1;    ///< The level's partition.

        /// Takes bytes past a partition's last allocation.
        ///
        /// @note (arena in EAX, partition in ECX, bytes in EDX): plain ret. Returns the partition's cursor aligned
        ///       to its step, moved past the bytes, or null when they do not fit. BLACK calls it for the resident
        ///       partition (0x13EE6E); SoundOutput::Configure takes the level's blocks the same way inline (0x13F03A).
        FOUNDRY_API static GFunction<GPointer<void>(InRegister<bjit::guest::Register::EAX, GPointer<SoundArena>>, InRegister<bjit::guest::Register::ECX, std::uint32_t>, InRegister<bjit::guest::Register::EDX, std::uint32_t>)>::Resolved Allocate;
    };
}
