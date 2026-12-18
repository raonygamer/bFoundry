#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's profile manager (USA default.xbe).

namespace black
{
    using foundry::Padding;

    /// The campaign's difficulties, by the index the game keeps in Game::Difficulty.
    ///
    /// @note The difficulty names come from these indices at 0x1F7FC0: FE_EASY, FE_NORMAL, FE_HARD and
    ///       FE_BLACKOPS.
    enum class Difficulty : std::uint32_t
    {
        Easy,
        Normal,
        Hard,
        BlackOps,
    };

    /// Number of difficulties the profile keeps progress for.
    inline constexpr std::size_t DifficultyCount = 4;

    /// How far a mission's play on one difficulty got.
    ///
    /// @note The live profile's reset writes Unplayed (0x1F5530); the mission's record keeps the best result at
    ///       0x1FCA28. LevelSelect marks a difficulty done only for TargetMet (0x11B8B7), and the operator profile
    ///       counts any result past Attempted (0x11C4DA).
    enum class MissionResult : std::int32_t
    {
        Unplayed = -1,
        Attempted = 0,
        Completed = 1,
        TargetMet = 2, ///< Completed with the difficulty's objective target met.
    };

    /// One mission's progress on one difficulty.
    ///
    /// @note The mission's record writes the rest of the entry through EBP from 0x1FC6B7 to 0x1FC7FB: body count,
    ///       best time, objectives and flags.
    struct MissionProgress
    {
        MissionResult Result;         ///< Best result reached.
        Padding<0x1A - 0x4> Unknown4; ///< Unmapped statistics.
        /// Whether the mission can be started on this difficulty, which StartLevel requires (0x124D2E).
        std::uint8_t Unlocked;
        Padding<0x20 - 0x1B> Unknown1B; ///< Unmapped bytes after Unlocked.
    };

    static_assert(sizeof(MissionProgress) == 0x20 && offsetof(MissionProgress, Result) == 0 && offsetof(MissionProgress, Unlocked) == 0x1A);

    /// The live profile's head: its progress through the campaign.
    ///
    /// @note SetupOperatorProfileStrings walks Missions from 0x2D0D84 to 0x2D1184 (0x11C4C5), StartLevel indexes it
    ///       by difficulty times eight plus the mission's position in Mission::Levels (0x124D28).
    struct CampaignProgress
    {
        /// Per difficulty, the last mission the record unlocked on it (0x1FC903).
        std::array<std::uint8_t, DifficultyCount> LastUnlocked;
        /// Each difficulty's missions, in the order of Mission::Levels.
        std::array<std::array<MissionProgress, Mission::Count>, DifficultyCount> Missions;

        /// The live profile, which the profile's image applies to (0x1FB3A9) and the mission's record updates.
        FOUNDRY_API static GPointer<CampaignProgress>::Resolved Live;

        /// Reads the resolved live profile.
        ///
        /// @return The profile, or null if its address did not resolve.
        static CampaignProgress* Get() noexcept
        {
            return Live.Get();
        }
    };

    static_assert(offsetof(CampaignProgress, Missions) == 4 && sizeof(CampaignProgress) == 0x404);

    /// The operator profile's completion: each mission's share of it and the rank it gives.
    ///
    /// @note SetupOperatorProfileStrings (0x11C480) adds Weights of each counted mission, then multiplies the sum
    ///       by RankScale and truncates it into the rank, from 0 to 5 (0x11C56C).
    struct Completion
    {
        /// Highest rank, which reads "Black Ops" (FE_LEVELRATING_5).
        static constexpr std::int32_t TopRank = 5;
        /// Percent each mission adds, by difficulty and mission: 20, 30, 40 and 10 per difficulty, 100 in all.
        FOUNDRY_API static GPointer<const std::array<std::array<std::int8_t, Mission::Count>, DifficultyCount>>::Resolved Weights;
        /// What a percent is worth in ranks: 0.05.
        FOUNDRY_API static GPointer<const float>::Resolved RankScale;
    };

    /// The profile manager: the profile save, its slots, its work and its messages.
    ///
    /// @note Its message's code takes it in ESI (0x1F3140), its work's start in EDI (0x1FB560), its work's
    ///       dispatcher in EAX (0x1F6F60). The save is one file named after the save, in the save's folder,
    ///       holding the profiles' slots: the dispatcher opens it through the memory card at +0x588 (0x1F71EB,
    ///       0x1F7303), and reads and writes FileSize bytes from Slots (0x1F733E, 0x1F33AD).
    struct ProfileManager
    {
        /// The work's stages, as the dispatcher at 0x1F6F60 runs them.
        ///
        /// @note The dispatcher switches on State (0x1F6F71) up to 0x1D; IsDone (0x1F2D40) and IsFailed (0x1F2D20)
        ///       test for Done and Failed alone.
        enum class Work : std::uint32_t
        {
            /// Finds the save before writing the file FileCount names, as each file of a write does (0x1F7163).
            FindToWrite = 0x0F,
            /// Opens the save's file for writing, creating the save if SaveFound is clear (0x1F71C9).
            OpenToWrite = 0x11,
            /// Waits for the written file to close, then writes the next of FileCount or ends (0x1F72A2).
            WriteClosed = 0x16,
            /// Opens the save's file for reading (0x1F72F3).
            OpenToRead = 0x18,
            ReadOpened = 0x19, ///< Waits for the file opened for reading (0x1F7319).
            CloseRead = 0x1C,  ///< Closes the file read (0x1F73A4).
            /// Waits for the read file to close, then ends (0x1F73C0).
            ReadClosed = 0x1D,
            Done = 0x1F,   ///< Operation completed successfully.
            Failed = 0x20, ///< Operation ended in an error.
        };

        /// Profiles one save holds.
        ///
        /// @note A slot index past 2 is refused (0x1FF15E); the file's 0x1800 bytes hold three slots.
        static constexpr std::size_t SlotCount = 3;
        /// Bytes of one profile's slot: its image from +0x18 (0x1FE6B7, 0x1DE dwords).
        static constexpr std::size_t SlotSize = 0x778;
        /// Bytes of the save's file, the signature included (0x1800 in the save on disk).
        static constexpr std::size_t FileBytes = 0x1800;
        /// Bytes of the file Sign and Verify cover; the 20-byte signature follows them (0x1F2E32, 0x1F2DEC).
        static constexpr std::size_t SignedBytes = 0x17EC;

        Padding<0x34> Unknown0;          ///< Unmapped bytes before State.
        Work State;                      ///< Current stage of the active profile operation.
        std::uint8_t SaveFound;          ///< Whether the search before a write found the save (0x1F71BB).
        Padding<0x504 - 0x39> Unknown39; ///< Unmapped bytes before SecondsLeft.
        /// The seconds the message shown holds for.
        float SecondsLeft;
        Padding<0x50C - 0x508> Unknown508; ///< Unmapped bytes before SelectedSlot.
        /// The slot a profile is loaded from or saved to, as the profile list chose it (0x1FEC0C, 0x204651).
        std::int32_t SelectedSlot;
        Padding<0x51C - 0x510> Unknown510; ///< Unmapped bytes before FileSize.
        std::uint32_t FileSize;            ///< Bytes of the save's file, which the read and the write move (0x1F733E).
        Padding<0x524 - 0x520> Unknown520; ///< Unmapped bytes before CurrentSlot.
        /// The slot of the profile in play, or -1 (0x204700, 0x1FF001); the autosave writes it (0x1FE6A7).
        std::int32_t CurrentSlot;
        Padding<0x54E - 0x528> Unknown528; ///< Unmapped bytes before SaveName.
        /// The save's name, which also names its file: FE_MCSAVE_PROFILE in the language shown (0x1F7909).
        std::array<char, 0x570 - 0x54E> SaveName;
        Padding<0x578 - 0x570> Unknown570; ///< Unmapped bytes before FileCount.
        /// Files left to write, counting down from 1 (0x1F713E, 0x1F72C2).
        std::int32_t FileCount;
        GPointer<const char> FileName;              ///< Name of the file the write opens (0x1F7163).
        GPointer<const std::uint32_t> FileLength;   ///< Bytes the write writes (0x1F722C).
        GPointer<const std::byte> FileData;         ///< What the write writes (0x1F7233).
        std::array<std::byte, 0x1268 - 0x588> Card; ///< The memory card its files go through, EA's (0xC4F30).
        /// The save's profiles, as its file holds them.
        std::array<std::array<std::byte, SlotSize>, SlotCount> Slots;

        /// Cell containing the manager, which the title's frame hands its update (0x20F781).
        FOUNDRY_API static GPointer<GPointer<ProfileManager>>::Resolved Current;
        /// Signs FileBytes at EAX: writes the console's signature of its first SignedBytes after them.
        ///
        /// @note The write's preparation signs Slots with it before each save (0x1F712C), through
        ///       XCalculateSignatureBegin with the non-roamable flag, Update and End.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::EAX, GPointer<std::byte>>)>::Resolved Sign;
        /// Checks FileBytes at EAX against the signature Sign wrote, returning whether it matches in AL.
        ///
        /// @note The check of a loaded save's slots asks it of Slots once their own checksums pass (0x1F7643).
        FOUNDRY_API static GFunction<bool(InRegister<bjit::guest::Register::EAX, GPointer<const std::byte>>)>::Resolved Verify;

        /// @return The manager, or null before the title makes it.
        static ProfileManager* Get() noexcept
        {
            return Current ? Current->Get() : nullptr;
        }
    };

    static_assert(offsetof(ProfileManager, State) == 0x34 && offsetof(ProfileManager, SaveFound) == 0x38 && offsetof(ProfileManager, SecondsLeft) == 0x504 && offsetof(ProfileManager, SelectedSlot) == 0x50C && offsetof(ProfileManager, FileSize) == 0x51C && offsetof(ProfileManager, CurrentSlot) == 0x524);
    static_assert(offsetof(ProfileManager, SaveName) == 0x54E && offsetof(ProfileManager, FileCount) == 0x578 && offsetof(ProfileManager, FileName) == 0x57C && offsetof(ProfileManager, FileLength) == 0x580 && offsetof(ProfileManager, FileData) == 0x584 && offsetof(ProfileManager, Card) == 0x588 && offsetof(ProfileManager, Slots) == 0x1268);
}
