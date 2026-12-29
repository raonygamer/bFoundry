#pragma once

#include <foundry/black/Black.hpp>

#include <foundry/Padding.hpp>

#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's one-shot world sounds (USA default.xbe).
namespace black
{
    struct PlayRequest;
    struct SoundDictionary;

    /// Character animation cues. The player and AI share this bank.
    /// @note At 0x14D67D the sound output's +0x18 supplies this player, then 0x14D68B loads its dictionary.
    struct FoleyPlayer
    {
        foundry::Padding<4> Unknown0;               ///< Unmapped header before the dictionary.
        GPointer<const SoundDictionary> Dictionary; ///< Named movement, equipment and clothing samples.
    };

    /// Result storage for a one-shot sound. BLACK discards it after a character cue.
    /// @note 0xBD4DC..0xBD4F1 fills all four words. Entry is null on exhaustion or culling.
    struct SoundTicket
    {
        foundry::Padding<8> Unknown0; ///< Methods and flags.
        GPointer<void> Entry;         ///< Borrowed voice entry, valid only for this generation.
        std::uint32_t Generation;     ///< Entry's +8 at the time of the request.
    };

    /// The world sound queue embedded in the game's sound system.
    /// @note USA 0x14D8D8 selects the queue at +0xB308. The free list ends at +0x2020,
    ///       and 0xBD4BE reads the culler at +0x206C.
    struct SoundQueue
    {
        foundry::Padding<0x2020> Unknown0;             ///< Fixed voice records and index stack.
        std::uint32_t Available;                       ///< Entries still available on the stack.
        foundry::Padding<0x206C - 0x2024> Unknown2024; ///< Queue bookkeeping.
        GPointer<void> Culler;                         ///< Sound culler passed to the entry's start routine.

        /// Submit one sound through the title's culling and mixing path.
        /// @note USA 0x14D8CC passes the request, then the result, and the queue in ESI.
        ///       Ret 8. The returned pointer aliases the supplied result even on failure.
        FOUNDRY_API static GFunction<GPointer<SoundTicket>(InRegister<bjit::guest::Register::ESI, GPointer<SoundQueue>>, GPointer<SoundTicket>, GPointer<const PlayRequest>)>::Resolved Submit;
    };

    static_assert(offsetof(FoleyPlayer, Dictionary) == 4);
    static_assert(sizeof(SoundTicket) == 0x10 && offsetof(SoundTicket, Entry) == 8);
    static_assert(offsetof(SoundQueue, Available) == 0x2020 && offsetof(SoundQueue, Culler) == 0x206C && sizeof(SoundQueue) == 0x2070);
}
