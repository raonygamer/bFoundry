#pragma once

#include <foundry/black/Collision.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/black/Weapon.hpp>

/// @file
/// BLACK's live combat call frames. The named base register is valid only at the indicated instruction.

namespace black
{
    /// Stack arguments at ESP before Bullet::Step calls WorldHit::Trace.
    ///
    /// @note USA 0x1E274F to 0x1E2779 push the trace options, ignore pointer, mask and world.
    ///       The character test at 0x1CDDFD skips the indicated body. 0x1CDED0 admits the player on bit 3.
    struct BulletTraceArguments
    {
        static constexpr std::uint32_t Player = 8; ///< Include the first-person controller in the trace.

        GPointer<World> Scene;      ///< World being traced.
        std::uint32_t Mask;         ///< Collision categories for this segment.
        GPointer<Character> Ignore; ///< Body excluded from the character intersection.
        std::uint32_t Options;      ///< Set to one for a travelling pellet.
        GPointer<WorldHit> Result;  ///< Hit record written on contact.
    };

    static_assert(offsetof(BulletTraceArguments, Mask) == 4 && offsetof(BulletTraceArguments, Ignore) == 8);
    static_assert(offsetof(BulletTraceArguments, Result) == 0x10 && sizeof(BulletTraceArguments) == 0x14);

    /// Frame at EBP in the player's bullet handler (USA 0x1ED990).
    ///
    /// @note 0x1ED9CC tests the firing brain before applying the hit at 0x1EDA02.
    struct PlayerHitFrame
    {
        std::uint32_t SavedBase; ///< Previous EBP.
        std::uint32_t Return;    ///< Return address in the caller.
        BulletHit Hit;           ///< Arguments supplied by the character hit dispatcher.
    };

    static_assert(offsetof(PlayerHitFrame, Hit) == 8 && sizeof(PlayerHitFrame) == 0x20);

    /// Frame at EBP in Character::Strike (USA 0x1DFAA4 and 0x1DFB52).
    ///
    /// @note 0x1ED6C4 passes the attacker last. The callee stores the resolved power in the third word.
    struct StrikeFrame
    {
        std::uint32_t SavedBase;            ///< Previous EBP.
        std::uint32_t Return;               ///< Return address in the caller.
        Padding<4> Unknown8;                ///< First argument.
        GPointer<const Vector4> Direction;  ///< Aligned strike direction.
        float Power;                        ///< Replaced by the resolved strike power.
        GPointer<const Character> Attacker; ///< Character performing the strike.
    };

    static_assert(offsetof(StrikeFrame, Direction) == 0xC && offsetof(StrikeFrame, Power) == 0x10);
    static_assert(offsetof(StrikeFrame, Attacker) == 0x14 && sizeof(StrikeFrame) == 0x18);

    /// Known prefix at EBP during the player's respawn (USA 0x1DEC70).
    ///
    /// @note 0x1DECD6 passes the first argument to Loadout::SetDefault when starting a fresh mission.
    struct RespawnFrame
    {
        std::uint32_t SavedBase;    ///< Previous EBP.
        std::uint32_t Return;       ///< Return address in the caller.
        GPointer<const void> Start; ///< Mission's initial equipment record.
    };

    static_assert(offsetof(RespawnFrame, Start) == 8 && sizeof(RespawnFrame) == 0xC);

    /// Positional sound caller at ESP after SoundChannel::Play returns (USA 0x14B05B).
    ///
    /// @note 0x14AFD5 takes the address of the request before pushing its arguments. The call
    ///       removes them, leaving the weapon voice saved by the caller at the top of the stack.
    struct WeaponPlaybackFrame
    {
        GPointer<WeaponSound> Voice; ///< Weapon sound restored to ESI.
        Padding<0x20 - 4> Unknown4;  ///< Mixing temporaries.
        PlayRequest Request;         ///< Request consumed by the channel.
    };

    static_assert(offsetof(WeaponPlaybackFrame, Request) == 0x20 && sizeof(WeaponPlaybackFrame) == 0xD0);
}
