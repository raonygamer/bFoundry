#include <foundry/ui/hud/HUDState.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/arsenal/AmmoRegistry.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/Weapon.hpp>

#include <algorithm>

namespace foundry::ui::hud
{
    namespace
    {
        constexpr std::uint32_t HandGrenade = 7; ///< Kind of ammunition thrown by hand, the count read at 0x13A877.

        /// Finds the player's health when nothing is missing.
        ///
        /// @note 0x15BB0 divides by 1200 on the first two difficulties and by 750 on the others.
        /// @param game Game holding the difficulty.
        /// @return Character::Health of an unhurt player.
        float FullHealth(const black::Game& game) noexcept
        {
            return game.Difficulty < 2 ? 1200.f : 750.f;
        }
    }

    std::optional<HUDState> HUDState::Read()
    {
        const black::World* const world = black::World::Get();
        const black::Game* const game = black::Game::Get();
        if (!world || !game)
            return std::nullopt;
        const black::Character& player = world->Local;
        const black::Inventory& carried = player.Carried;
        const arsenal::AmmoRegistry& ammo = GetRuntime().GetAmmo();
        // The bar shows the square of the share, which 0x15BB0 returns.
        const float share = std::clamp(player.Health / FullHealth(*game), 0.f, 1.f);
        HUDState state = { .Health = share * share, .Medkits = player.HealthPacks, .Grenades = ammo.GetReserve(carried, HandGrenade), .Unlimited = world->SilverWeapons != 0 };
        if (const auto weapon = carried.Weapon; weapon && weapon->Optics && weapon->Primary)
        {
            state.Weapon = weapon->ID;
            state.AmmoKind = weapon->Optics->AmmoKind;
            state.Rounds = weapon->Primary->Rounds;
            state.MagazineSize = weapon->Optics->MagazineSize;
            state.Reserve = ammo.GetReserve(carried, state.AmmoKind);
            state.Reloading = weapon->State == black::WeaponInstance::Reloading;
            state.Loading = weapon->State == black::WeaponInstance::LoadingSingly;
        }
        return state;
    }
}
