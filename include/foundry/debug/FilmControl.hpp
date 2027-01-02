#pragma once

#include <foundry/Export.hpp>
#include <foundry/GPointer.hpp>

#include <cstdint>
#include <string>

namespace black
{
    struct FilmPlayer;
    struct FrontEndState;
}

namespace foundry::debug
{
    /// Controls title playback on the title thread. Use the instance owned by MissionTools.
    class FOUNDRY_API FilmControl
    {
    public:
        /// @param film Index in the title's film table.
        /// @return Film caption without locale placeholders or a question mark for unknown films.
        static std::string GetName(std::uint32_t film);

        /// @param film Index in the title's film table.
        /// @return Whether the mounted disc has this film for the active locale.
        static bool IsAvailable(std::uint32_t film);

        /// Requests a front end film by table index.
        ///
        /// @param film Nonzero index in the title's film table.
        /// @return False for invalid indices or when playback is unavailable.
        bool Play(std::uint32_t film);
        /// Cancels any pending restart and requests a stop.
        ///
        /// @return False when there is no player.
        bool Stop();
        /// Requests the current film's skip transition.
        ///
        /// @return False when the player is idle.
        bool Skip();
        /// Replays the last started film.
        ///
        /// @return False when no film can be restarted.
        bool Restart();
        /// Changes the player's repeat setting.
        ///
        /// @param enabled Whether to replay at the end.
        /// @return False when the player is unavailable.
        bool SetLooping(bool enabled);
        /// @return True while the current player is set to repeat.
        bool IsLooping() const;
        /// Checks whether the title considers a player active.
        ///
        /// @param player Live player to check.
        /// @return True in the playback state range.
        static bool IsPlaying(const black::FilmPlayer& player) noexcept;

    private:
        friend class MissionTools;
        /// Completes a restart after the title has processed the stop.
        void Frame();

        GPointer<black::FrontEndState> owner; ///< Front end which requested the restart.
        std::uint32_t pendingFilm = 0;        ///< Zero when no restart is queued.
        std::uint32_t stoppedAt = 0;          ///< Frame that issued the stop.
    };
}
