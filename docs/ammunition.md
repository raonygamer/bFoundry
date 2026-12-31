# Ammunition kinds

BLACK numbers its ammunition from 0 to 9 and stores the reserves of each character in [Inventory::Ammo](../include/foundry/black/Inventory.hpp). All ten are in use. [AmmoRegistry](../include/foundry/arsenal/AmmoRegistry.hpp) owns the numbering from there on, so a mod can give a weapon ammunition of its own.

```cpp
auto& ammo = foundry::GetRuntime().GetAmmo();
const auto kind = ammo.Register({ .Name = "my_mod:heavy_slug", .Limit = 20, .Box = 5 });
if (kind)
{
    weapon.AmmoKind = static_cast<std::uint8_t>(*kind);
}
```

Names have a namespace and a part after the colon, each starting with a letter. Registering a name again updates its limit and box and returns the number it had, across reloads of the mod. `Register` returns nothing for an invalid name, a limit of zero, one of the game's own names, or when all 32 places are taken. It also refuses everything where the title's code is not the release it knows, which `IsAvailable` tells beforehand.

| Number | Name | Limit |
| --- | --- | --- |
| 0 | `black:pistol` | 100 |
| 1 | `black:shotgun` | 120 |
| 2 | `black:smg` | 500 |
| 3 | `black:rifle` | 500 |
| 4 | `black:rocket` | 50 |
| 5 | `black:launched_grenade` | 12 |
| 6 | `black:sniper` | 60 |
| 7 | `black:hand_grenade` | 9 |
| 8 | `black:heavy` | 600 |
| 9 | `black:magnum` | 60 |

Read and change reserves through the registry for every kind, the game's own included: `GetReserve`, `SetReserve`, `Add` and `Take` keep to the limit. They take an `Inventory` for a living character and a `Loadout` for what a mission or checkpoint starts with. Use them on the title's thread.

## How the title sees it

Rounds of the added kinds live beside the title's memory, one row for each inventory and loadout, in guest pages the registry owns. The twenty instructions that index `Inventory::Ammo` by a weapon's kind are redirected to the right row, so reloading, counting and the switch away from an empty weapon follow the title's own code. The functions that add, spend and clear rounds (USA `1B56C0`, `1B57A0` and `1B57F0`) are answered by the registry for added kinds. Saving and restoring a loadout copies its row.

Nothing is written to the player's saved progress. After a restart, a kind has no rounds until its mod gives some.

## Verification

Run the `foundry-ammo` suite in `brunner-tests`. It covers numbering, names, limits, storage by owner and a title whose code does not match.
