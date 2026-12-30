#pragma once

#include <foundry/Export.hpp>
#include <foundry/GAllocation.hpp>
#include <foundry/GPointer.hpp>
#include <foundry/black/UnitFile.hpp>

#include <expected>
#include <span>
#include <string_view>
#include <vector>

/// Reading and extending BLACK's relocated unit scripts before their objects are created.
namespace foundry::script
{
    /// One new object, identified independently of its position in the script.
    ///
    /// @tparam T Relocated payload type from the unit format.
    template <typename T>
    struct Addition
    {
        black::ScriptKey Key; ///< Nonzero key unique in this unit.
        T Data;               ///< Payload without outgoing links. Use Changes::Links for those.
    };

    /// A trigger edge. Existing edges keep their order.
    struct Link
    {
        black::ScriptKey From; ///< Area or timer to extend.
        black::ScriptKey To;   ///< Object to trigger, including objects in this batch.
    };

    /// One independent contribution. The runtime borrows these ranges for Apply only.
    ///
    /// @note Copy an enemy template from this script to retain its route and targeting lists.
    ///       Clear Links and LinkCount when copying, so the new enemy cannot finish an existing objective twice.
    struct Changes
    {
        std::span<const Addition<black::HoldRecord>> Holds = {};   ///< Hold orders for the new characters.
        std::span<const Addition<black::SpawnRecord>> Spawns = {}; ///< Enemy definitions, kind selected by Class.
        std::span<const Addition<black::TimerRecord>> Timers = {}; ///< Relays with a delay in seconds.
        std::span<const Link> Links = {};                          ///< New links from existing or new triggers.
    };

    /// A unit's relocated script and the extra guest pages it may reference.
    ///
    /// @note The loader owns this object through the unit's lifetime. Mods use it only in Preparing.
    ///       BLACK allocates its lists once at USA 0x1D77A0 and keeps pointers to spawn data at 0x1AF988.
    ///       Each successful edit becomes visible to the next subscriber before either step.
    class FOUNDRY_API UnitScript
    {
    public:
        /// @param machine Machine owning the stage file.
        /// @param header Relocated header that remains live until the script is retired.
        UnitScript(bjit::guest::Machine& machine, black::StageScript& header) noexcept;

        /// Releases guest storage once the game has finished using the script.
        ~UnitScript();

        /// A relocated header has only one editor.
        UnitScript(const UnitScript&) = delete;
        /// A relocated header has only one editor.
        UnitScript& operator=(const UnitScript&) = delete;

        /// @return Current records in game order. Empty for an unusable table.
        std::span<const black::ScriptRecord> GetRecords() const noexcept;

        /// @param key Object to look up, independent of file order.
        /// @return Matching current record, or null if absent.
        const black::ScriptRecord* Find(black::ScriptKey key) const noexcept;

        /// @param key Enemy spawn definition to inspect.
        /// @return The template, or null for a different kind or unreadable payload.
        const black::SpawnRecord* GetSpawn(black::ScriptKey key) const noexcept;

        /// @param key Hold order to inspect.
        /// @return The order, or null for a different kind or unreadable payload.
        const black::HoldRecord* GetHold(black::ScriptKey key) const noexcept;

        /// @param key Area to inspect.
        /// @return The volume, or null for a different kind or unreadable payload.
        const black::AreaRecord* GetArea(black::ScriptKey key) const noexcept;

        /// @param key Timed relay to inspect.
        /// @return The timer, or null for a different kind or unreadable payload.
        const black::TimerRecord* GetTimer(black::ScriptKey key) const noexcept;

        /// @param key Area, timer or spawn to inspect.
        /// @return Its current outgoing keys, empty for no links or an unsupported record.
        std::span<const black::ScriptKey> GetLinks(black::ScriptKey key) const noexcept;

        /// Allocates guest data whose lifetime is the stage file's, including cached retries.
        ///
        /// @param bytes Required CPU-visible bytes.
        /// @return Stable page-aligned storage, or null on failure. Only during Preparing.
        GPointer<std::byte> Allocate(std::uint32_t bytes);

        /// Validates a whole batch, then publishes its aligned guest records and list capacities together.
        ///
        /// @param changes Definitions and edges to append. References may point forward within the batch.
        /// @return Success, or a static diagnostic. On failure no previously accepted change is lost.
        /// @note Call synchronously while handling Preparing. Resolve fresh views after applying a change.
        [[nodiscard]] std::expected<void, std::string_view> Apply(const Changes& changes);

    private:
        bjit::guest::Machine& guest;    ///< Owns the memory containing the script.
        black::StageScript& script;     ///< Header read by BLACK after all subscribers return.
        std::vector<GAllocation> pages; ///< Stable payloads owned for as long as the game can reference them.
    };
}
