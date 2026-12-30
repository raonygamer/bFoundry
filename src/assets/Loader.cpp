#include <foundry/assets/Loader.hpp>

#include <foundry/Logger.hpp>
#include <foundry/assets/Props.hpp>
#include <foundry/assets/detail/ArchivePlan.hpp>
#include <foundry/assets/detail/CharacterSet.hpp>
#include <foundry/assets/detail/FileView.hpp>
#include <foundry/debug/Equipment.hpp>
#include <foundry/debug/WeaponSupply.hpp>

#include <array>
#include <map>
#include <mutex>

namespace foundry::assets
{
    /// Existing title services share the same cache, including requests made by the debugger.
    struct Loader::State
    {
        debug::Equipment& Equipment;                          ///< First-person stream selection and pickup catalog.
        debug::WeaponSupply& Weapons;                         ///< Positional sound banks and model lookup hook.
        Props& Objects;                                       ///< Native placements shared with the editor.
        std::map<Source, CharacterSet> Casts;                 ///< Accessed only on the stage loader's thread.
        std::array<ModelArchive, black::Mission::Count> Guns; ///< Immutable after each successful load.
        std::mutex Loading;                                   ///< Serializes first imports from the title and script loader.
        bool Ready = false;                                   ///< Private material binding is installed.
    };

    Loader::Loader(debug::Equipment& equipment, debug::WeaponSupply& weapons, Props& objects) :
        state(std::make_unique<State>(equipment, weapons, objects))
    {
    }

    Loader::~Loader() = default;

    void Loader::Install(HookGroup& hooks)
    {
        state->Ready = ModelArchive::Install(hooks);
        if (!state->Ready)
            Logger::Warn("assets: private material lookup unavailable");
    }

    bool Loader::RequireCharacters(script::Preparing& event, Source source, std::span<const std::uint32_t> types)
    {
        return state->Ready && ImportCharacters(state->Casts, event, source, types);
    }

    Props& Loader::GetProps() noexcept
    {
        return state->Objects;
    }

    bool Loader::RequireWeapon(std::uint64_t key)
    {
        return state->Weapons.Require(key);
    }

    std::uint64_t Loader::GetWeapon(GPointer<const black::GunVoice> voice) const
    {
        return state->Weapons.GetWeapon(voice);
    }

    bool Loader::Equip(black::Character& player, std::uint64_t key, std::uint16_t rounds)
    {
        return state->Equipment.Equip(player, key, rounds);
    }

    bool Loader::Supply(black::PickupManager& pickups, unsigned variant)
    {
        return state->Equipment.Supply(pickups, variant);
    }

    GPointer<void> Loader::LoadWeaponModel(std::uint64_t key)
    {
        if (!state->Ready || !key || !black::Mission::Levels)
            return nullptr;
        const std::scoped_lock lock(state->Loading);
        for (const auto& package : state->Guns)
            if (const auto model = package.Find(key))
                return model;
        for (std::size_t i = 0; i < state->Guns.size(); ++i)
        {
            auto& package = state->Guns[i];
            if (package.GetGeometry())
                continue;
            const Source source = { black::Mission::Levels[i] };
            const auto file = source.ReadWeapons();
            black::ModelBundle table;
            if (!FileView(file).Read(0, table) || !ArchivePlan::Contains(file, table.Geometry.GetAddress(), key))
                continue;
            if (!package.Load(file, table.Textures.GetAddress(), table.Geometry.GetAddress()))
                continue;
            Logger::Info("assets: retained {} weapon models from level {}", package.GetGeometry()->Count, source.Level);
            return package.Find(key);
        }
        return nullptr;
    }
}
