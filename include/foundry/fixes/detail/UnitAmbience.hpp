#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/Sound.hpp>
#include <foundry/black/Streaming.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>

namespace foundry
{
    class HookGroup;
}

namespace foundry::fixes::detail
{
    /// Continues the positional sounds of earlier stages in the title's own sound update.
    class FOUNDRY_API UnitAmbience
    {
    public:
        /// @param hooks Owner of the title's registration, handover and playback hooks.
        /// @return Optional stage sound service, empty when the release lacks a required site.
        static std::shared_ptr<UnitAmbience> Install(HookGroup& hooks);

        /// Records which placements belong to each stage before the native cleanup.
        ///
        /// @param source Active unit leaving a streaming slot.
        /// @param successor Other regular unit, whose placements must remain in the player.
        /// @param capacity Number of possible retained units in this mission.
        void Begin(const black::UnitSlot& source, const black::UnitSlot& successor, std::uint32_t capacity);

        /// Leaves the scoped handover, restoring the ordinary sound cleanup.
        void End() noexcept;

        /// Identifies a complete set of placements in one stage and moves their playback state.
        ///
        /// @param machine Title address space.
        /// @param player Main player receiving this level's registrations.
        /// @param arena Live stage allocation containing the original placement records.
        /// @param capacity Maximum number of handovers for this world.
        /// @return True when all matching sounds moved or none were registered. Failure leaves the player unchanged.
        bool Capture(bjit::guest::Machine& machine, GPointer<black::AmbientPlayer> player, const black::LevelArena& arena, std::uint32_t capacity);

        /// @return Title-side sound tables in handover order. Valid until Stop.
        std::span<const black::AmbientPlayer> GetPlayers() const noexcept;

        /// Stops any borrowed voices before the level's sample dictionary and stage arenas leave.
        void Stop();

    private:
        /// @param player Player just visited by the sound update.
        /// @return Next table, or the level player when the original loop should resume.
        GPointer<black::AmbientPlayer> Next(GPointer<black::AmbientPlayer> player) const noexcept;

        GAllocation tables;                                                                                ///< One private table per earlier stage that registered sounds.
        std::uint32_t count = 0;                                                                           ///< Number of tables with committed storage.
        GPointer<black::AmbientPlayer> owner;                                                              ///< Main player sharing its queue and sample dictionary.
        GPointer<const black::UnitSlot> retiring;                                                          ///< Unit whose cleanup is in progress.
        std::array<GPointer<const black::AmbientPlacement>, black::AmbientPlayer::Capacity> preserve = {}; ///< Successor's exact placements.
        bool reported = false;                                                                             ///< At most one warning on saturating the native registration table.
    };
}
