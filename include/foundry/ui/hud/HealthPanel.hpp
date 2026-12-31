#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/hud/HUDPanel.hpp>
#include <foundry/ui/scene/Geometry.hpp>

#include <array>

namespace foundry::ui::hud
{
    /// The bar of health and the medkits under it.
    ///
    /// Its nodes are "top", with "plate", "edge" and "gauge", and "bottom", with "plate", "edge" and "medkits", under
    /// the panel's.
    ///
    /// @note It behaves as BLACK's own panel: 22 strokes of which one lights each 0.05 s while healing (0x1385C0),
    ///       pulsing from a share of 0.19 down (0x1381C0), and the movements of a medkit taken and used (0x1376A0).
    class FOUNDRY_API HealthPanel final : public HUDPanel
    {
    public:
        /// Colours and measures a mod can change before the panel is built.
        struct FOUNDRY_API Design
        {
            /// Starts with the title's own look.
            Design() noexcept;

            scene::Colour Plate;      ///< Plates.
            scene::Colour Edge;       ///< Light along the plates.
            scene::Colour Healthy;    ///< Strokes above LowShare.
            scene::Colour Weak;       ///< Strokes at LowShare.
            scene::Colour Dying;      ///< Strokes as health runs out, which Weak turns into.
            scene::Colour Spent;      ///< Strokes of the health lost.
            scene::Colour Medkit;     ///< Medkits carried.
            scene::Colour NoMedkit;   ///< Places for more.
            float LowShare = 0.19f;   ///< Share of the bar at which it turns to Weak and pulses.
            unsigned Strokes = 22;    ///< Strokes in the bar.
            float HealStep = 0.05f;   ///< Seconds between two strokes lighting.
            float PulseHalf = 0.5f;   ///< Seconds the strokes stay large and then small.
            float PulseScale = 1.25f; ///< Size of the large ones.
        };

        /// @copydoc HUDPanel::Construct
        void Construct(scene::NodeTree& tree, scene::NodeID panel) override;
        /// @copydoc HUDPanel::Update
        void Update(scene::NodeTree& tree, const HUDState& state, float seconds) override;

        Design Style; ///< Read as the panel is built and updated.

    private:
        /// Places for medkits.
        static constexpr unsigned MedkitPlaces = 3;

        /// Moves the bar towards the player's health.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param share Share of the bar.
        /// @param seconds Time since the last call.
        void UpdateBar(scene::NodeTree& tree, float share, float seconds);
        /// Follows the medkits carried, one movement at a time.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param carried Medkits now.
        void UpdateMedkits(scene::NodeTree& tree, unsigned carried);
        /// Tints the places by the medkits shown.
        ///
        /// @param tree Tree of the HUD's scene.
        void TintMedkits(scene::NodeTree& tree);

        scene::NodeID root;                              ///< The panel's node, which plays the jolt of a used medkit.
        scene::NodeID gauge;                             ///< The strokes.
        scene::NodeID row;                               ///< Parent of the medkits, which plays their movements.
        std::array<scene::NodeID, MedkitPlaces> medkits; ///< The medkits from the left.
        unsigned lit = 0;                                ///< Strokes lit.
        float healWait = 0.f;                            ///< Seconds before the next may light.
        float pulse = 0.f;                               ///< Seconds into the pulse.
        unsigned shown = 0;                              ///< Medkits shown.
        bool spending = false;                           ///< Whether the first medkit is still to come back as one less.
        bool started = false;                            ///< Whether the panel has shown a state.
    };
}
