#include <foundry/script/UnitScript.hpp>

#include <foundry/GPointer.hpp>

#include <bjit/guest/Machine.hpp>

#include <algorithm>
#include <bit>

namespace foundry::script
{
    /// Checked views into a file after the title has applied the pointer fixups.
    namespace
    {
        using namespace black;

        /// Validates each guest page before borrowing the range, including the last partial page.
        ///
        /// @tparam T Element of a table in the script.
        /// @param machine Machine owning the unit.
        /// @param address Absolute address after relocation.
        /// @param count Element count in the title's header.
        /// @return Empty on a missing, unaligned or unmapped range, or if the size wraps.
        /// @note The loader cannot release the file during the synchronous preparation event.
        template <typename T>
        std::span<const T> View(const bjit::guest::Machine& machine, std::uint32_t address, std::uint32_t count) noexcept
        {
            if (!address || !count || address % alignof(T) || count > (UINT32_MAX - address) / sizeof(T))
                return {};
            const auto end = address + count * sizeof(T);
            std::array<std::byte, 1> probe;
            constexpr auto Page = bjit::guest::PageSize;
            for (std::uint64_t at = address; at < end; at += Page - at % Page)
                if (!machine.ReadMemory(static_cast<std::uint32_t>(at), probe))
                    return {};
            return { GPointer<const T>(address).Get(), count };
        }

        /// @tparam T Kind of template to borrow.
        /// @param machine Machine owning the unit.
        /// @param record Index entry found by key.
        /// @param first Lowest compatible dispatch index.
        /// @param last Highest compatible dispatch index.
        /// @return The typed payload for the requested kind, or null for a missing or invalid record.
        template <typename T>
        const T* Payload(const bjit::guest::Machine& machine, const ScriptRecord* record, std::uint32_t first = T::Kind, std::uint32_t last = T::Kind) noexcept
        {
            if (!record || record->Kind < first || record->Kind > last)
                return nullptr;
            return View<T>(machine, std::bit_cast<std::uint32_t>(record->Payload), 1).data();
        }
    }

    GPointer<std::byte> UnitScript::Allocate(std::uint32_t bytes)
    {
        GAllocation block;
        if (!bytes || !block.Reserve(guest, bytes))
            return nullptr;
        const GPointer<std::byte> result(block.GetAddress());
        pages.emplace_back(std::move(block));
        return result;
    }

    UnitScript::UnitScript(bjit::guest::Machine& machine, black::StageScript& header) noexcept :
        guest(machine),
        script(header)
    {
    }

    UnitScript::~UnitScript() = default;

    std::span<const ScriptRecord> UnitScript::GetRecords() const noexcept
    {
        return View<ScriptRecord>(guest, script.Records, script.Count);
    }

    const ScriptRecord* UnitScript::Find(ScriptKey key) const noexcept
    {
        const auto records = GetRecords();
        const auto found = std::ranges::find(records, key, &ScriptRecord::Key);
        return found == records.end() ? nullptr : &*found;
    }

    const SpawnRecord* UnitScript::GetSpawn(ScriptKey key) const noexcept
    {
        return Payload<SpawnRecord>(guest, Find(key), SpawnRecord::FirstEnemy, SpawnRecord::LastEnemy);
    }

    const HoldRecord* UnitScript::GetHold(ScriptKey key) const noexcept
    {
        return Payload<HoldRecord>(guest, Find(key));
    }

    const AreaRecord* UnitScript::GetArea(ScriptKey key) const noexcept
    {
        return Payload<AreaRecord>(guest, Find(key));
    }

    const TimerRecord* UnitScript::GetTimer(ScriptKey key) const noexcept
    {
        return Payload<TimerRecord>(guest, Find(key));
    }

    std::span<const ScriptKey> UnitScript::GetLinks(ScriptKey key) const noexcept
    {
        const auto* record = Find(key);
        if (const auto* area = Payload<AreaRecord>(guest, record))
            return View<ScriptKey>(guest, area->Links, area->LinkCount);
        if (const auto* timer = Payload<TimerRecord>(guest, record))
            return View<ScriptKey>(guest, timer->Links, timer->LinkCount);
        if (const auto* spawn = Payload<SpawnRecord>(guest, record, SpawnRecord::FirstEnemy, SpawnRecord::LastEnemy))
            return View<ScriptKey>(guest, spawn->Links, spawn->LinkCount);
        return {};
    }
}
