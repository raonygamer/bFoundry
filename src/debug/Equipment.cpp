#include <foundry/debug/Equipment.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/assets/Loader.hpp>
#include <foundry/black/Equipment.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <runner/Disc.hpp>

#include <algorithm>
#include <cstring>
#include <format>
#include <utility>

namespace foundry::debug
{
    namespace
    {
        using namespace black;
        using namespace std::string_view_literals;
        /// File opens on the two stream submission paths.
        constexpr std::array<game::CodeSite, 2> Opens = { { { { 0x001F7F24 }, "8D 47 10 50 E8 ? ? ? ? 89 07 C7 87 30 01 00 00" }, { { 0x001FBA0F }, "8D 45 10 50 E8 ? ? ? ? 89 45 00 8A 85 39 01 00 00" } } };

        /// @return Resources owned by the same manager as the game's string table.
        Resources* Current()
        {
            return StringTable::Current ? GPointer<Resources>(*StringTable::Current).Get() : nullptr;
        }

        /// @param level Resource level on the mounted disc.
        /// @param file First-person model stem.
        /// @return Whether the model and its matching sound bank can stream together.
        bool Complete(unsigned level, std::string_view file)
        {
            const auto* disc = GetRunner().Disc;
            const auto stem = std::format("levels/level_{:02}/fpguns/{}", level, file);
            return disc && disc->Contains(stem + ".db") && disc->Contains(stem + ".wdd");
        }

        /// @param address Stream job selected by the loader.
        void Resolve(bjit::guest::Address address)
        {
            const auto* disc = GetRunner().Disc;
            auto* resources = Current();
            if (!disc || !resources)
                return;
            auto* request = bjit::guest::ToPointer<StreamJob>(address);
            const auto job = std::ranges::find_if(resources->Jobs, [request](const auto& entry)
            {
                return &entry == request;
            });
            if (job == resources->Jobs.end())
                return;
            const std::string_view name(job->Path.data(), strnlen(job->Path.data(), job->Path.size()));
            if (name.size() == job->Path.size())
                return;
            constexpr std::string_view Prefix = "levels/level_";
            constexpr std::string_view Folder = "/fpguns/";
            auto lower = [](char ch)
            {
                return ch == '\\' ? '/' : static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
            };
            const auto start = std::ranges::search(name, Prefix, {}, lower);
            if (start.empty())
                return;
            const auto digit = static_cast<std::size_t>(start.end() - name.begin());
            if (name.size() < digit + 2 + Folder.size() + 4 || !std::ranges::equal(name.substr(digit + 2, Folder.size()), Folder, {}, lower))
                return;
            const auto file = name.substr(digit + 2 + Folder.size());
            if (file.find_first_of("/\\") != file.npos)
                return;
            const auto dot = file.rfind('.');
            if (dot == file.npos || (!std::ranges::equal(file.substr(dot), ".db"sv, {}, lower) && !std::ranges::equal(file.substr(dot), ".wdd"sv, {}, lower)))
                return;
            const auto stem = file.substr(0, dot);
            if (name[digit] != '0' || name[digit + 1] < '0' || name[digit + 1] > '8' || Complete(static_cast<unsigned>(name[digit + 1] - '0'), stem))
                return;
            for (unsigned i = 0; i < Mission::Count; ++i)
            {
                const auto level = Mission::Levels.Get()[i];
                if (Complete(level, stem))
                {
                    job->Path[digit + 1] = static_cast<char>('0' + level);
                    Logger::Info("equipment: streaming {} from level {}", file, level);
                    return;
                }
            }
        }

    }

    void Equipment::Install(HookGroup& hooks)
    {
        if (!GetRunner().Disc || !game::Present(game::CodeSearch(*GetRunner().Machine), "equipment streams", Opens))
            return;
        for (std::size_t i = 0; i < Opens.size(); ++i)
        {
            const auto reg = i ? bjit::guest::Register::EBP : bjit::guest::Register::EDI;
            hooks.HookInstruction(Opens[i].Address, [reg](bjit::hook::InstructionContext& context)
            {
                if (black::Mission::Levels)
                    Resolve(context.GetRegister(reg));
            });
        }
        available = true;
    }

    bool Equipment::Equip(black::Character& player, std::uint64_t name, std::uint16_t rounds)
    {
        auto& inventory = player.Carried;
        const auto slots = inventory.GetSlots();
        const auto* database = WeaponDatabase::Current ? WeaponDatabase::Get() : nullptr;
        if (!available || !Mission::Levels || !database || !database->Table || player.Health <= 0 || !inventory.Weapon ||
            inventory.Busy || inventory.State != Inventory::Activity::None || inventory.Slot < 0 || inventory.Slot > 1 ||
            slots.size() < 2 || slots[static_cast<unsigned>(inventory.Slot)] != inventory.Weapon)
            return false;
        for (std::uint8_t id = 0; id < database->Table->Count; ++id)
        {
            const auto* definition = database->Definition(id);
            if (!definition || definition->Name != name || !definition->Optics)
                continue;
            if (inventory.Weapon->ID == id)
                return true;
            const auto stem = ResourceKey::Decode(name);
            bool found = false;
            for (unsigned i = 0; i < Mission::Count && !found; ++i)
                found = Complete(Mission::Levels.Get()[i], stem);
            if (!found)
                return false;

            // The next pickup can drop this gun. 0x1E0EB0 looks up its world model by
            // ID and passes it straight to the collision setup, even when it was absent.
            const auto manager = PickupManager::Current ? *PickupManager::Current : nullptr;
            if (!manager || !manager->Catalog || !manager->Catalog->Equipment || !manager->Models)
                return false;
            unsigned variant = 0;
            const auto count = manager->Catalog->Counts.front();
            while (variant < count && manager->Catalog->Equipment[variant].Weapon != id)
                ++variant;
            if (!count || !Supply(*manager, variant == count ? 0 : variant))
                return false;

            // 0x1F06C4 and 0x1F0798 poll the loader before binding the animator. Only the other
            // of the two animated slots can be drawn, even when the inventory has extra slots.
            const auto held = std::ranges::find_if(slots, [id](const auto& weapon)
            {
                return weapon && weapon->ID == id;
            });
            if (held != slots.end())
            {
                std::swap(*held, slots[1u - static_cast<unsigned>(inventory.Slot)]);
                inventory.State = Inventory::Activity::Switching;
            }
            else
            {
                inventory.Pickup = name;
                inventory.PickupID = static_cast<std::int8_t>(id);
                inventory.PickupRounds = rounds;
                inventory.State = Inventory::Activity::Taking;
            }
            inventory.Busy = 1;
            inventory.Delay = 0;
            return true;
        }
        return false;
    }

    int Equipment::Definition(unsigned variant)
    {
        const auto manager = black::PickupManager::Current ? *black::PickupManager::Current : nullptr;
        const auto* database = black::WeaponDatabase::Current ? black::WeaponDatabase::Get() : nullptr;
        if (!manager || !manager->Catalog || variant >= manager->Catalog->Counts.front() || !manager->Catalog->Equipment || !database || !database->Table)
            return -1;
        const auto key = manager->Catalog->Equipment[variant].Item;
        for (int i = 0; i < database->Table->Count; ++i)
        {
            const auto* definition = database->Definition(static_cast<unsigned>(i));
            if (definition && definition->Name == key && definition->Optics)
                return i;
        }
        return -1;
    }

    bool Equipment::Supply(black::PickupManager& manager, unsigned variant)
    {
        if (Definition(variant) < 0)
            return false;
        if (manager.Models[variant])
            return true;
        if (!available || !Mission::Levels)
            return false;
        // Held weapons can be in the stage dictionary without a placed pickup. Their
        // original materials have already been resolved against this stage's textures.
        const auto model = manager.Catalog->Equipment[variant].Model;
        if (auto* resources = Current(); resources && Resources::FindModel)
            manager.Models[variant] = Resources::FindModel(GPointer<Resources>::Of(resources), static_cast<std::uint32_t>(model), static_cast<std::uint32_t>(model >> 32));
        if (!manager.Models[variant])
            manager.Models[variant] = Load(model);
        return manager.Models[variant] != nullptr;
    }

    GPointer<void> Equipment::Load(std::uint64_t model)
    {
        return GetRuntime().GetAssets().LoadWeaponModel(model);
    }
}
