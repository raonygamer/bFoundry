#pragma once

#include <foundry/events/Event.hpp>
#include <foundry/ui/hud/HUDPanel.hpp>

#include <algorithm>
#include <string_view>
#include <vector>

/// Events published as the player's HUD is built. References are valid only during dispatch, on the title's thread.
namespace foundry::ui::hud
{
    class HUDScene;

    /// Lets mods add, replace, restyle, move and remove panels before any of the HUD's nodes exist.
    ///
    /// @code
    /// building = events.Subscribe<HUDBuilding>([](HUDBuilding& event)
    /// {
    ///     if (auto* health = event.FindPanel<HealthPanel>("health"))
    ///         health->Style.Healthy = ShadedFromARGB(0xFF3A7FC2);
    /// });
    /// @endcode
    class HUDBuilding final : public events::EventOf<HUDBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.hud.building"; ///< Event bus key.

        /// Borrows the panels about to be built.
        ///
        /// @param panels The runtime's panels, "health" and "weapon", and those of handlers before this one.
        explicit HUDBuilding(std::vector<HUDPanelEntry>& panels) noexcept :
            Panels(panels)
        {
        }

        /// Finds an entry to move or to give another panel.
        ///
        /// @param id Its stable name.
        /// @return The entry, or null. Valid until Panels changes.
        HUDPanelEntry* Find(std::string_view id) noexcept
        {
            const auto found = std::ranges::find(Panels, id, &HUDPanelEntry::ID);
            return found != Panels.end() ? &*found : nullptr;
        }

        /// Finds a panel to restyle.
        ///
        /// @tparam T The panel's type.
        /// @param id Its entry's stable name.
        /// @return The panel, or null where there is none or a mod replaced it with another type.
        template <typename T>
        T* FindPanel(std::string_view id) noexcept
        {
            const HUDPanelEntry* const entry = Find(id);
            return entry ? dynamic_cast<T*>(entry->Panel.get()) : nullptr;
        }

        std::vector<HUDPanelEntry>& Panels; ///< Panels from the bottom up.
    };

    /// Reports a HUD whose panels are built, so that mods can add nodes of their own or change those there are.
    class HUDOpened final : public events::EventOf<HUDOpened>
    {
    public:
        static constexpr std::string_view Name = "foundry.hud.opened"; ///< Event bus key.

        /// Identifies the HUD.
        ///
        /// @param scene Scene before its first update.
        explicit HUDOpened(HUDScene& scene) noexcept :
            Scene(scene)
        {
        }

        HUDScene& Scene; ///< Live scene. It is destroyed as the level ends or a mod asks for a new one.
    };
}
