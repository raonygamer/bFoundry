#include <foundry/script/UnitScript.hpp>

#include <foundry/GPointer.hpp>

#include <bjit/guest/Machine.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <new>

namespace foundry::script
{
    /// Plans one contribution without changing a record the title or another mod owns.
    namespace
    {
        using namespace black;

        /// Location of an entry in the original table or in this contribution.
        struct Entry
        {
            ScriptKey Key;       ///< Identity shared by the table, trigger edges and orders.
            std::uint32_t Kind;  ///< Native dispatch index.
            std::uint32_t Index; ///< Position in the table after appending the new records.
        };

        /// A changed trigger. Only the source payload and its links need copying.
        struct Trigger
        {
            const AreaRecord* Area = nullptr;   ///< Original area for a volume trigger.
            const TimerRecord* Timer = nullptr; ///< Current or proposed timer for a timed relay.
            std::vector<ScriptKey> Keys;        ///< Authored links followed by additions in subscriber order.
        };

        /// Sources grouped by table index to rewrite each at most once.
        using Triggers = std::map<std::uint32_t, Trigger>;

        /// @param row Candidate order or spawn position.
        /// @return Whether BLACK can transform all coordinates, including the heading.
        bool IsFinite(const std::array<float, 4>& row) noexcept
        {
            return std::ranges::all_of(row, [](float value)
            {
                return std::isfinite(value);
            });
        }

        /// @param value Seconds or distance.
        /// @return Whether the value is usable by an order or timer.
        bool IsNonnegative(float value) noexcept
        {
            return std::isfinite(value) && value >= 0.f;
        }

        /// @param entries Sorted index of the proposed table.
        /// @param key Key an order or link refers to.
        /// @return Resolved entry, or null if absent.
        const Entry* FindEntry(std::span<const Entry> entries, ScriptKey key)
        {
            const auto found = std::ranges::lower_bound(entries, key, {}, &Entry::Key);
            return found != entries.end() && found->Key == key ? &*found : nullptr;
        }

        /// Accept only route and target ranges that belong to a resident template.
        ///
        /// @param machine Machine owning the records.
        /// @param existing Records available before this edit.
        /// @param spawn New spawn.
        /// @return True for an independent template or a matched pair of existing lists.
        /// @note USA 0x1B26C3 and 0x1B26DC use the counts and pointers together.
        bool HasValidLists(const bjit::guest::Machine& machine, std::span<const ScriptRecord> existing, const SpawnRecord& spawn)
        {
            if (!spawn.Targets && !spawn.TargetCount && !spawn.Routes && !spawn.RouteCount)
                return true;
            for (const auto& row : existing)
            {
                if (row.Kind < SpawnRecord::FirstEnemy || row.Kind > SpawnRecord::LastEnemy)
                    continue;
                SpawnRecord source;
                const auto address = std::bit_cast<std::uint32_t>(row.Payload);
                if (!address || !machine.ReadMemory(address, std::as_writable_bytes(std::span(&source, 1))))
                    continue;
                if (source.Targets == spawn.Targets && source.TargetCount == spawn.TargetCount && source.Routes == spawn.Routes && source.RouteCount == spawn.RouteCount)
                    return true;
            }
            return false;
        }

        /// Checks every object and preserves the supplied order within each list.
        ///
        /// @param machine Machine owning the records.
        /// @param records Existing relocated table.
        /// @param changes Borrowed additions and links.
        /// @param entries Destination for the sorted key index.
        /// @return First error or an empty string.
        std::string_view Index(const bjit::guest::Machine& machine, std::span<const ScriptRecord> records, const Changes& changes, std::vector<Entry>& entries)
        {
            entries.reserve(records.size() + changes.Holds.size() + changes.Spawns.size() + changes.Timers.size());
            std::uint32_t index = 0;
            for (const auto& record : records)
                entries.push_back({ record.Key, record.Kind, index++ });
            for (const auto& [key, order] : changes.Holds)
            {
                if (key == ScriptKey{} || !IsFinite(order.Placement) || !IsNonnegative(order.Radius) || order.Animations != HoldRecord::NoAnimations)
                    return "invalid hold order";
                entries.push_back({ key, HoldRecord::Kind, index++ });
            }
            for (const auto& [key, spawn] : changes.Spawns)
            {
                const auto kind = SpawnRecord::FirstEnemy + spawn.Class;
                if (key == ScriptKey{} || kind > SpawnRecord::LastEnemy || !IsFinite(spawn.Placement) || !IsNonnegative(spawn.Delay) || !IsNonnegative(spawn.Interval) ||
                    spawn.Links || spawn.LinkCount || !HasValidLists(machine, records, spawn))
                    return "invalid spawn";
                entries.push_back({ key, kind, index++ });
            }
            for (const auto& [key, timer] : changes.Timers)
            {
                if (key == ScriptKey{} || timer.Links || timer.LinkCount || !IsNonnegative(timer.Delay))
                    return "invalid timer";
                entries.push_back({ key, TimerRecord::Kind, index++ });
            }
            std::ranges::sort(entries, {}, &Entry::Key);
            if (std::ranges::adjacent_find(entries, {}, &Entry::Key) != entries.end())
                return "duplicate object key";
            for (const auto& spawn : changes.Spawns)
            {
                if (spawn.Data.Order == ScriptKey{})
                    continue;
                const auto* order = FindEntry(entries, spawn.Data.Order);
                if (!order || order->Kind < HoldRecord::Kind || order->Kind > 64)
                    return "missing or incompatible spawn order";
            }
            return {};
        }

        /// Prepares one writable link list for each area or timer to extend.
        ///
        /// @param script Current unit before the edit.
        /// @param entries Index including additions from this batch.
        /// @param changes Requested edges and new timers.
        /// @param triggers Destination keyed by native table position.
        /// @return First error or an empty string.
        /// @note The linked object stores its resolved counts in bytes at +0x14 and +0x15 (USA 0x1BFDF6).
        std::string_view Connect(const UnitScript& script, std::span<const Entry> entries, const Changes& changes, Triggers& triggers)
        {
            const auto firstTimer = entries.size() - changes.Timers.size();
            for (const auto& link : changes.Links)
            {
                const auto* source = FindEntry(entries, link.From);
                if (!source || !FindEntry(entries, link.To) || link.From == link.To || link.To == ScriptKey{})
                    return "missing or self-referencing trigger target";
                auto [it, added] = triggers.try_emplace(source->Index);
                auto& trigger = it->second;
                if (added)
                {
                    if (source->Index >= firstTimer)
                    {
                        trigger.Timer = &changes.Timers[source->Index - firstTimer].Data;
                    }
                    else
                    {
                        if (source->Kind == AreaRecord::Kind)
                            trigger.Area = script.GetArea(link.From);
                        else if (source->Kind == TimerRecord::Kind)
                            trigger.Timer = script.GetTimer(link.From);
                        if (!trigger.Area && !trigger.Timer)
                            return "trigger is not a readable area or timer";
                        const auto count = trigger.Area ? trigger.Area->LinkCount : trigger.Timer->LinkCount;
                        if (count >= UINT8_MAX)
                            return "trigger link count exhausted";
                        const auto links = script.GetLinks(link.From);
                        if (links.size() != count)
                            return "unreadable trigger links";
                        trigger.Keys.assign(links.begin(), links.end());
                    }
                }
                if (trigger.Keys.size() >= UINT8_MAX)
                    return "trigger link count exhausted";
                if (std::ranges::contains(trigger.Keys, link.To))
                    return "duplicate trigger link";
                trigger.Keys.push_back(link.To);
            }
            return {};
        }

        /// Sequential producer for a single checked allocation. All object payloads precede the link arrays.
        struct Storage
        {
            GPointer<std::byte> Next; ///< First unused byte, initially page aligned.

            /// @tparam T Type of the table or payload.
            /// @param count Number of contiguous elements to take.
            /// @return Aligned storage within this contribution's guest block.
            template <typename T>
            GPointer<T> Take(std::size_t count = 1)
            {
                const auto result = Next.As<T>();
                Next = Next + count * sizeof(T);
                return result;
            }

            /// @tparam T Native record type.
            /// @param row Index entry that will refer to the copy.
            /// @param value Payload to store.
            /// @return Writable copy borrowed until the stage is released.
            template <typename T>
            T& Write(ScriptRecord& row, const T& value)
            {
                static_assert(sizeof(T) % 16 == 0);
                const auto target = Take<T>();
                *target = value;
                row.Payload = std::bit_cast<std::int32_t>(target.GetAddress());
                return *target;
            }
        };

        /// @param count Combined number of records.
        /// @param changes New definitions.
        /// @param triggers Trigger payloads and link lists requiring independent storage.
        /// @return Guest bytes including aligned records and trailing links.
        std::uint64_t GetSize(std::size_t count, const Changes& changes, const Triggers& triggers)
        {
            std::uint64_t bytes = count * sizeof(ScriptRecord) + changes.Holds.size() * sizeof(HoldRecord);
            bytes += changes.Spawns.size() * sizeof(SpawnRecord) + changes.Timers.size() * sizeof(TimerRecord);
            const auto firstTimer = count - changes.Timers.size();
            for (const auto& [index, trigger] : triggers)
            {
                if (index < firstTimer)
                    bytes += trigger.Area ? sizeof(AreaRecord) : sizeof(TimerRecord);
                bytes += trigger.Keys.size() * sizeof(ScriptKey);
            }
            return bytes;
        }

        /// Writes a private table and every changed payload. The original memory stays intact.
        ///
        /// @param block Storage sized by GetSize.
        /// @param records Previous table in game order.
        /// @param changes Validated changes.
        /// @param triggers Expanded trigger outputs.
        /// @param count Total number of records.
        void Write(const GAllocation& block, std::span<const ScriptRecord> records, const Changes& changes, const Triggers& triggers, std::size_t count)
        {
            Storage storage = { GPointer<std::byte>(block.GetAddress()) };
            auto* table = storage.Take<ScriptRecord>(count).Get();
            std::ranges::copy(records, table);
            auto next = records.size();
            for (const auto& [key, order] : changes.Holds)
            {
                auto& row = table[next++];
                row = { HoldRecord::Kind, 0, key };
                storage.Write(row, order);
            }
            for (const auto& [key, spawn] : changes.Spawns)
            {
                auto& row = table[next++];
                row = { SpawnRecord::FirstEnemy + spawn.Class, 0, key };
                storage.Write(row, spawn);
            }
            const auto firstTimer = next;
            for (const auto& [key, timer] : changes.Timers)
            {
                auto& row = table[next++];
                row = { TimerRecord::Kind, 0, key };
                storage.Write(row, timer);
            }
            for (const auto& [index, trigger] : triggers)
            {
                if (trigger.Area)
                    storage.Write(table[index], *trigger.Area);
                else if (index < firstTimer)
                    storage.Write(table[index], *trigger.Timer);
            }
            for (const auto& [index, trigger] : triggers)
            {
                const auto keys = storage.Take<ScriptKey>(trigger.Keys.size());
                std::ranges::copy(trigger.Keys, keys.Get());
                const GPointer<void> payload(std::bit_cast<std::uint32_t>(table[index].Payload));
                const auto bind = [&](auto& source)
                {
                    source.Links = keys.GetAddress();
                    source.LinkCount = static_cast<std::uint32_t>(trigger.Keys.size());
                };
                if (trigger.Area)
                    bind(*payload.As<AreaRecord>());
                else
                    bind(*payload.As<TimerRecord>());
            }
        }
    }

    std::expected<void, std::string_view> UnitScript::Apply(const Changes& changes)
    {
        if (changes.Spawns.empty() && changes.Holds.empty() && changes.Timers.empty() && changes.Links.empty())
            return {};
        const auto records = GetRecords();
        if (records.size() != script.Count || script.Count > INT32_MAX)
            return std::unexpected("invalid record table");
        if (changes.Holds.size() > static_cast<std::size_t>(UINT16_MAX - script.OtherCounts[StageScript::OrderList]) ||
            changes.Spawns.size() > static_cast<std::size_t>(UINT16_MAX - script.Spawns) ||
            changes.Timers.size() > static_cast<std::size_t>(UINT16_MAX - script.Counts[StageScript::TimerList]))
            return std::unexpected("script list count exhausted");
        try
        {
            std::vector<Entry> entries;
            if (const auto error = Index(guest, records, changes, entries); !error.empty())
                return std::unexpected(error);
            Triggers triggers;
            if (const auto error = Connect(*this, entries, changes, triggers); !error.empty())
                return std::unexpected(error);

            const auto bytes = GetSize(entries.size(), changes, triggers);
            GAllocation block;
            if (bytes > UINT32_MAX || !block.Reserve(guest, static_cast<std::uint32_t>(bytes)))
                return std::unexpected("script allocation failed");
            Write(block, records, changes, triggers, entries.size());
            const auto table = block.GetAddress();
            pages.push_back(std::move(block));
            script.Records = table;
            script.Count = static_cast<std::uint32_t>(entries.size());
            script.Spawns += static_cast<std::uint16_t>(changes.Spawns.size());
            script.OtherCounts[StageScript::OrderList] += static_cast<std::uint16_t>(changes.Holds.size());
            script.Counts[StageScript::TimerList] += static_cast<std::uint16_t>(changes.Timers.size());
            return {};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected("host allocation failed");
        }
    }
}
