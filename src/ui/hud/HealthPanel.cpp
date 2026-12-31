#include <foundry/ui/hud/HealthPanel.hpp>

#include <foundry/ui/hud/PanelArtwork.hpp>
#include <foundry/ui/hud/PanelParts.hpp>
#include <foundry/ui/hud/StrokeGauge.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Shape.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <string>

namespace foundry::ui::hud
{
    using namespace scene;

    namespace
    {
        constexpr Edges GaugeMargin = { 6.f, 12.f, 0.f, 0.f };       ///< Space between the upper plate and its strokes.
        constexpr Edges MedkitMargin = { 16.f, 6.f, 0.f, 0.f };      ///< Space between the lower plate and its medkits.
        constexpr float MedkitSpacing = 5.f;                         ///< Space between two medkits.
        constexpr float StrokePitch = 5.f;                           ///< Distance between the starts of two strokes.
        constexpr float Radians = std::numbers::pi_v<float> / 180.f; ///< Of one degree.

        /// Seconds from the use of a medkit to the moments of its movement (0x1376A0).
        namespace use
        {
            constexpr float Risen = 0.2f;   ///< It has turned green over the strokes, and the panel jolts.
            constexpr float Growing = 0.3f; ///< It starts to grow.
            constexpr float Grown = 0.4f;   ///< It has its full size and starts to fade.
            constexpr float Gone = 0.6f;    ///< It has faded.
            constexpr float Back = 0.65f;   ///< The place shows what is left.
        }

        /// The first medkit rising over the strokes, growing and fading.
        ///
        /// @return Clip for the row of medkits.
        std::shared_ptr<const AnimationClip> UseClip()
        {
            constexpr float Rise = -23.f; // From its place to the middle of the strokes.
            constexpr float Large = 4.f;
            const auto turn = [](AnimatedProperty channel, float green)
            {
                return AnimationTrack{ "0", channel, { { 0.f, 1.f }, { use::Risen, green }, { use::Back, 1.f, Curve::Step } } };
            };
            return Movement({
                AnimationTrack{ "0", AnimatedProperty::TranslationY, { { 0.f, 0.f }, { use::Risen, Rise }, { use::Gone, Rise }, { use::Back, 0.f, Curve::Step } } },
                AnimationTrack{ "0", AnimatedProperty::Scale, { { 0.f, 1.f }, { use::Growing, 1.f }, { use::Grown, Large }, { use::Gone, Large }, { use::Back, 1.f, Curve::Step } } },
                AnimationTrack{ "0", AnimatedProperty::Opacity, { { 0.f, 1.f }, { use::Grown, 1.f }, { use::Gone, 0.f }, { use::Back, 1.f, Curve::Step } } },
                // From the medkits' light grey to the title's green, 0, 0.8 and 0.1.
                turn(AnimatedProperty::MultiplyRed, 0.f),
                turn(AnimatedProperty::MultiplyGreen, 0.89f),
                turn(AnimatedProperty::MultiplyBlue, 0.11f),
            });
        }

        /// The panel as a medkit is used: the upper plate slides out, everything tips and comes back.
        ///
        /// @return Clip for the panel, whose first moments wait for the medkit to rise.
        std::shared_ptr<const AnimationClip> JoltClip()
        {
            constexpr float Slide = -90.f, Tilt = -20.f * Radians;
            constexpr float Out = use::Risen + 0.15f, Tipped = Out + 0.1f, Level = Tipped + 0.1f, Home = Level + 0.15f;
            return Movement({
                AnimationTrack{ "top", AnimatedProperty::TranslationX, { { use::Risen, 0.f }, { Out, Slide }, { Level, Slide }, { Home, 0.f } } },
                AnimationTrack{ "", AnimatedProperty::Rotation, { { Out, 0.f }, { Tipped, Tilt }, { Level, 0.f } } },
            });
        }

        /// A medkit dropping into its place (0x1376A0).
        ///
        /// @param place Name of the place.
        /// @return Clip for the row of medkits.
        std::shared_ptr<const AnimationClip> TakeClip(const std::string& place)
        {
            constexpr float Landed = 0.3f;
            return Movement({
                AnimationTrack{ place, AnimatedProperty::Scale, { { 0.f, 4.f }, { Landed, 1.f } } },
                AnimationTrack{ place, AnimatedProperty::Opacity, { { 0.f, 0.f }, { Landed, 1.f } } },
            });
        }
    }

    HealthPanel::Design::Design() noexcept :
        Plate({ 0.f, 0.f, 0.f, 0.7f }),
        Edge(Faded(screens::Shaded, 0.68f)),
        Healthy(Tinted({ 0.1f, 0.5f, 0.1f, 1.f }, screens::Shaded)),
        Weak(Tinted({ 0.7f, 0.4f, 0.1f, 1.f }, screens::Shaded)),
        Dying(Tinted({ 0.8f, 0.f, 0.f, 1.f }, screens::Shaded)),
        Spent(Tinted({ 0.f, 0.7f, 0.1f, 0.2f }, screens::Shaded)),
        Medkit(Tinted({ 0.9f, 0.9f, 0.9f, 1.f }, screens::Shaded)),
        NoMedkit(Faded(Medkit, 0.2f))
    {
    }

    void HealthPanel::Construct(NodeTree& tree, NodeID panel)
    {
        const PanelArtwork& artwork = PanelArtwork::Get();
        const PlateStyle plates = { .Fill = Style.Plate, .Edge = Style.Edge };
        root = panel;
        tree.Add<Stack>(panel, Stack{ .Direction = Stack::Axis::Vertical });
        // The panel tips around a point beyond the picture's edge, beside the lower plate (0x137F10).
        tree.EditTransform(panel).Pivot = { -0.23f, 0.6f };
        tree.Add<Animation>(panel, Animation{ .Clip = nullptr, .Playing = false });

        const NodeID top = AddPlate(tree, panel, "top", PanelArtwork::TopSize, artwork.TopPlate, artwork.TopEdge, plates);
        gauge = AddFitted(tree, top, "gauge", {}, GaugeMargin);
        tree.Add<StrokeGauge>(gauge, StrokeGauge{ .Figure = artwork.Rising, .Cell = PanelArtwork::StrokeSize, .Pitch = StrokePitch, .Count = Style.Strokes, .SpentTint = Style.Spent });

        const NodeID bottom = AddPlate(tree, panel, "bottom", PanelArtwork::BottomSize, artwork.BottomPlate, artwork.BottomEdge, plates);
        row = AddFitted(tree, bottom, "medkits", {}, MedkitMargin);
        tree.Add<Stack>(row, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = MedkitSpacing });
        tree.Add<Animation>(row, Animation{ .Clip = nullptr, .Playing = false });
        for (unsigned i = 0; i < MedkitPlaces; ++i)
        {
            medkits[i] = screens::Box(tree, row, std::to_string(i), PanelArtwork::MedkitSize);
            tree.Add<Shape>(medkits[i], Shape{ .Figure = artwork.Medkit });
        }
        TintMedkits(tree);
    }

    void HealthPanel::Update(NodeTree& tree, const HUDState& state, float seconds)
    {
        if (!started)
        {
            started = true;
            lit = static_cast<unsigned>(std::ceil(state.Health * static_cast<float>(Style.Strokes)));
            shown = std::min(state.Medkits, MedkitPlaces);
            TintMedkits(tree);
        }
        UpdateBar(tree, state.Health, seconds);
        UpdateMedkits(tree, std::min(state.Medkits, MedkitPlaces));
    }

    void HealthPanel::UpdateBar(NodeTree& tree, float share, float seconds)
    {
        const float stroke = 1.f / static_cast<float>(std::max(Style.Strokes, 1u));
        const auto bar = [&]
        {
            return static_cast<float>(lit) * stroke;
        };
        // Health comes back one stroke at a time and goes at once.
        healWait = std::max(healWait - seconds, 0.f);
        if (healWait <= 0.f && share > bar() && lit < Style.Strokes)
        {
            ++lit;
            healWait = Style.HealStep;
        }
        while (lit > 0 && (bar() > share + stroke || share <= 0.f))
            --lit;

        const bool low = bar() <= Style.LowShare;
        pulse = low ? std::fmod(pulse + seconds, 2.f * Style.PulseHalf) : 0.f;
        const float scale = low && pulse < Style.PulseHalf ? Style.PulseScale : 1.f;
        Colour tint = Style.Healthy;
        if (low)
        {
            const float left = Style.LowShare > 0.f ? bar() / Style.LowShare : 0.f;
            for (std::size_t channel = 0; channel < tint.size(); ++channel)
                tint[channel] = std::lerp(Style.Dying[channel], Style.Weak[channel], left);
        }
        const StrokeGauge& strokes = *tree.GetComponent<StrokeGauge>(gauge);
        if (strokes.Lit != lit || strokes.LitTint != tint || strokes.LitScale != scale)
        {
            StrokeGauge& changed = *tree.Edit<StrokeGauge>(gauge);
            changed.Lit = lit;
            changed.LitTint = tint;
            changed.LitScale = scale;
        }
    }

    void HealthPanel::UpdateMedkits(NodeTree& tree, unsigned carried)
    {
        const Animation& movement = *tree.GetComponent<Animation>(row);
        if (spending && movement.Time >= use::Gone)
        {
            spending = false;
            --shown;
            TintMedkits(tree);
        }
        if (movement.Playing || carried == shown)
            return;
        if (carried > shown)
        {
            const std::string place = std::to_string(shown++);
            TintMedkits(tree);
            PlayMovement(tree, row, TakeClip(place));
            return;
        }
        static const std::shared_ptr<const AnimationClip> Use = UseClip(), Jolt = JoltClip();
        spending = true;
        PlayMovement(tree, row, Use);
        PlayMovement(tree, root, Jolt);
    }

    void HealthPanel::TintMedkits(NodeTree& tree)
    {
        for (unsigned i = 0; i < MedkitPlaces; ++i)
            tree.Edit<Shape>(medkits[i])->Tint = i < shown ? Style.Medkit : Style.NoMedkit;
    }
}
