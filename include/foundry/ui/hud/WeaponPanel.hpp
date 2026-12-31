#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/hud/HUDPanel.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <array>
#include <random>
#include <string>

namespace foundry::ui::hud
{
    /// The rounds in the weapon, those carried for it and the hand grenades.
    ///
    /// Its nodes are "top", with "plate", "edge", "gauge" and "rounds", and "bottom", with "plate", "edge" and "counts",
    /// under the panel's.
    ///
    /// @note It behaves as BLACK's own panel: at most 15 strokes (0x12D770), one flying off with each shot (0x134BF0),
    ///       the gauge draining and filling as the magazine or the weapon changes (0x134CE0) while the upper plate slides
    ///       away and back (0x12CF50), and counts that flash as they grow (0x12AFD0). Unlike there, a magazine of fewer
    ///       than 15 rounds never shows strokes for more, whatever the weapon before held.
    class FOUNDRY_API WeaponPanel final : public HUDPanel
    {
    public:
        /// Colours and measures a mod can change before the panel is built.
        struct FOUNDRY_API Design
        {
            /// Starts with the title's own look.
            Design() noexcept;

            scene::Colour Plate;     ///< Plates.
            scene::Colour Edge;      ///< Light along the plates.
            scene::Colour Loaded;    ///< Strokes of the rounds in the weapon.
            scene::Colour Spent;     ///< Strokes of those fired.
            scene::Colour Digits;    ///< Numbers.
            scene::Colour Grenade;   ///< The hand grenade beside its count.
            scene::Colour Glow;      ///< Flash behind a count that grew.
            unsigned Strokes = 15;   ///< Most strokes in the gauge.
            float SwapHalf = 0.5f;   ///< Seconds the gauge takes to drain and again to fill.
            float EjectWait = 0.04f; ///< Least seconds between two strokes flying off for a magazine above Strokes.
        };

        /// @copydoc HUDPanel::Construct
        void Construct(scene::NodeTree& tree, scene::NodeID panel) override;
        /// @copydoc HUDPanel::Update
        void Update(scene::NodeTree& tree, const HUDState& state, float seconds) override;

        Design Style; ///< Read as the panel is built and updated.

    private:
        static constexpr unsigned ThrownStrokes = 8; ///< Strokes that can be in the air at once.
        static constexpr unsigned MostShown = 999;   ///< Largest number three digits hold.

        /// A number and what flashes as it grows.
        struct Count
        {
            scene::NodeID Digits; ///< Its text.
            scene::NodeID Flash;  ///< Parent of the digits and glows, which plays the flash.
            unsigned Shown = 0;   ///< Number shown.
        };

        /// Follows the rounds in the weapon through shots, reloads and changes of weapon.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param state What the player has.
        /// @param seconds Time since the last call.
        void UpdateMagazine(scene::NodeTree& tree, const HUDState& state, float seconds);
        /// Shows a number of rounds in the weapon.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param rounds Rounds to show.
        /// @param magazine Rounds in a full magazine.
        void ShowRounds(scene::NodeTree& tree, unsigned rounds, unsigned magazine);
        /// Throws a stroke off the gauge.
        ///
        /// @param tree Tree of the HUD's scene.
        void ThrowStroke(scene::NodeTree& tree);
        /// Shows a count and flashes it if it grew.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param count The count.
        /// @param value Number to show.
        /// @param digits Its text.
        /// @param flash Whether growing flashes.
        static void ShowCount(scene::NodeTree& tree, Count& count, unsigned value, std::string digits, bool flash);

        scene::NodeID root;                              ///< The panel's node, which plays the shake of a reload.
        scene::NodeID gauge;                             ///< The strokes.
        scene::NodeID rounds;                            ///< Rounds in the weapon.
        std::array<scene::NodeID, ThrownStrokes> thrown; ///< Strokes waiting to fly off, each with its movement.
        unsigned nextThrown = 0;                         ///< Which flies off next.
        float throwWait = 0.f;                           ///< Seconds before another may.
        Count reserve;                                   ///< Rounds carried for the weapon.
        Count grenades;                                  ///< Hand grenades carried.
        HUDState before;                                 ///< State of the last update.
        bool started = false;                            ///< Whether there was one.
        bool swapping = false;                           ///< Whether the gauge drains or fills.
        float swapTime = 0.f;                            ///< Seconds since it started to drain.
        unsigned drainFrom = 0;                          ///< Rounds shown at that time.
        unsigned drainMagazine = 0;                      ///< Full magazine of the weapon shown then.
        std::minstd_rand random;                         ///< Picks which way strokes fly.
    };
}
