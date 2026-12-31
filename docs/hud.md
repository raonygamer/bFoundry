# The player's HUD

The runtime draws the health and weapon panels itself, as a [scene](ui-scenes.md) made of figures, so they are sharp at every resolution and UI SCALE. BLACK draws the rest of its HUD: the reticle, hit direction, prompts and messages.

[HUDSurface](../include/foundry/ui/hud/HUDSurface.hpp) builds the scene the first time the player's HUD shows in a level and destroys it with the level. BLACK decides when the panels show. They hide where it hides its own, as through a scope, in a cinematic or with the HUD switched off, and its fades cover them. The title's own panels keep updating without being drawn. If the runtime cannot draw scenes, BLACK draws its own panels.

## Changing it

Handlers take part as the HUD is built, as with the runtime's other screens. Subscribe on the title's thread.

| Event | Published | Use |
| --- | --- | --- |
| [HUDBuilding](../include/foundry/ui/hud/HUDEvents.hpp) | Before any node exists | Add, remove, move, replace or restyle panels |
| [HUDOpened](../include/foundry/ui/hud/HUDEvents.hpp) | After every panel built its nodes | Add nodes to a panel or change those it has |

`HUDBuilding::Panels` lists the panels from the bottom up. Each entry has an ID, a place in the picture (`Align`, from zero at the top left to one at the bottom right), the space it keeps to the edges (`Margin`) and the panel. The runtime's are `health` at the top left and `weapon` at the top right. Use a mod-prefixed ID for your own.

```cpp
building = events.Subscribe<HUDBuilding>([](HUDBuilding& event)
{
    if (auto* health = event.FindPanel<HealthPanel>("health"))
        health->Style.Strokes = 30;
    event.Find("weapon")->Align = { 1.f, 1.f };
    event.Panels.push_back({ .ID = "my_mod:compass", .Align = { 0.5f, 0.f }, .Margin = { 0.f, 27.f, 0.f, 0.f }, .Panel = std::make_unique<Compass>() });
});
```

A panel derives from [HUDPanel](../include/foundry/ui/hud/HUDPanel.hpp). `Construct` builds its nodes once, and `Update` receives a [HUDState](../include/foundry/ui/hud/HUDState.hpp) each frame the HUD shows: health, medkits, weapon, rounds, reserve and grenades. Sizes are in pixels of a picture 480 lines high at a UI SCALE of 1. [PanelArtwork](../include/foundry/ui/hud/PanelArtwork.hpp) has the figures of the runtime's panels, and [StrokeGauge](../include/foundry/ui/hud/StrokeGauge.hpp) draws gauges with them. Numbers are `Text` in the game's own font, `GetMenuFont()`.

To replace a panel, assign another to its entry's `Panel`. `FindPanel` then returns null for handlers looking for the original type, so check its result.

## Reloadable mods

A mod started during a level missed the building of its HUD. Call `GetRuntime().GetFeatures().GetInterface().GetPanels().Rebuild()` after subscribing. In `Stop`, reset the subscriptions first and call `Close()` on the same object, which destroys the mod's panels and nodes before its library is unloaded. The next frame builds the HUD without them.

## Verification

Run the `foundry-hud-panel` and `foundry-path` suites in `brunner-tests`. They cover how figures are filled and what the panels show as health, rounds and weapons change.
