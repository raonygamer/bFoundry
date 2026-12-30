#include <foundry/fixes/detail/WeaponPages.hpp>

#include <algorithm>
#include <memory>
#include <new>
#include <utility>

namespace foundry::fixes
{
    namespace
    {
        /// @param view Native page holding a weapon or mode array.
        /// @param secondary Whether a second mode follows the primary.
        /// @return Whether both native searches will terminate inside the same page.
        bool Fits(const black::WeaponDatabase& view, bool secondary) noexcept
        {
            if (!view.ModeOccupied || !view.Modes)
                return false;
            const auto* first = view.ModeOccupied.Get();
            const auto* last = first + black::WeaponDatabase::ModeCount;
            const auto* slot = std::find(first, last, 0);
            return slot != last && (!secondary || std::find(slot + 1, last, 0) != last);
        }

        /// @param view Database containing the local array.
        /// @param weapon Candidate weapon.
        /// @return Local index only for the exact start of an occupied object.
        std::optional<std::size_t> Local(const black::WeaponDatabase& view, const black::WeaponInstance& weapon) noexcept
        {
            if (!view.Instances || !view.Occupied)
                return {};
            const auto offset = reinterpret_cast<std::uintptr_t>(&weapon) - reinterpret_cast<std::uintptr_t>(view.Instances.Get());
            const auto index = offset / sizeof(weapon);
            if (index >= black::WeaponDatabase::InstanceCount || offset % sizeof(weapon) || !view.Occupied[index])
                return {};
            return index;
        }
    }

    void WeaponPages::Reset(Database& root) noexcept
    {
        pages.Clear();
        owner = &root;
        first = 0;
    }

    WeaponPages::Database& WeaponPages::Get(std::size_t page) const noexcept
    {
        return GPointer<Page>(pages[page])->View;
    }

    WeaponPages::Database* WeaponPages::Append(bjit::guest::Machine& machine)
    {
        try
        {
            GAllocation storage;
            if (!storage.Reserve(machine, sizeof(Page)))
                return nullptr;
            // USA 0x1BB460 and 0x1C2620 zero each record's transient fields. The
            // definition, owner and mode state come from the normal initialization.
            auto* page = std::construct_at(GPointer<Page>(storage.GetAddress()).Get());
            auto& view = page->View;
            view.Table = owner->Table;
            view.Instances = GPointer<Weapon>::Of(page->Guns.data());
            view.Occupied = GPointer<std::uint8_t>::Of(page->Used.data());
            view.Modes = GPointer<Mode>::Of(page->Modes.data());
            view.ModeOccupied = GPointer<std::uint8_t>::Of(page->Active.data());
            if (!pages.Append(std::move(storage)))
                return nullptr;
            return &view;
        }
        catch (const std::bad_alloc&)
        {
            return nullptr;
        }
    }

    WeaponPages::Database* WeaponPages::Prepare(bjit::guest::Machine& machine, std::uint32_t id)
    {
        const auto* definition = owner ? owner->Definition(id) : nullptr;
        if (!definition || !definition->Optics || !owner->Instances || !owner->Occupied || !owner->Modes || !owner->ModeOccupied)
            return nullptr;
        if (owner->CanCreate(id))
            return owner;
        for (auto i = first; i < pages.GetSize(); ++i)
        {
            auto& view = Get(i);
            view.Table = owner->Table;
            if (view.CanCreate(id))
                return &view;
            if (i == first && std::find(view.Occupied.Get(), view.Occupied.Get() + Database::InstanceCount, 0) == view.Occupied.Get() + Database::InstanceCount)
                ++first;
        }
        return Append(machine);
    }

    WeaponPages::Database* WeaponPages::Modes(bjit::guest::Machine& machine, const Weapon& weapon, bool secondary)
    {
        if (!owner)
            return nullptr;
        auto* view = Extra(GPointer<const Weapon>::Of(&weapon).GetAddress());
        if (view && Fits(*view, secondary))
            return view;
        if (Fits(*owner, secondary))
            return owner;
        // An in-place loadout change can require two modes where the old
        // weapon owned only one. Keep both together for the release at 0x1C2A30.
        for (std::size_t i = 0; i < pages.GetSize(); ++i)
            if (Fits(Get(i), secondary))
                return &Get(i);
        return Append(machine);
    }

    WeaponPages::Database* WeaponPages::Extra(bjit::guest::Address address) const noexcept
    {
        const auto page = pages.Find(address);
        return page ? &Get(*page) : nullptr;
    }

    std::optional<std::size_t> WeaponPages::Index(const Database& root, const Weapon& weapon) const noexcept
    {
        if (const auto index = Local(root, weapon))
            return index;
        if (Owns(root))
            if (const auto page = pages.Find(GPointer<const Weapon>::Of(&weapon).GetAddress()))
                if (const auto index = Local(Get(*page), weapon))
                    return (*page + 1) * Database::InstanceCount + *index;
        return {};
    }

    void WeaponPages::Revisit(bjit::guest::Address address) noexcept
    {
        if (const auto page = pages.Find(address))
            first = std::min(first, *page);
    }
}
