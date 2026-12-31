#include <foundry/ui/hud/WeaponPanel.hpp>

#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/hud/PanelArtwork.hpp>
#include <foundry/ui/hud/PanelParts.hpp>
#include <foundry/ui/hud/StrokeGauge.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Shape.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <format>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace foundry::ui::hud
{
    using namespace scene;

    namespace
    {
        constexpr Edges GaugeMargin = { 10.f, 12.f, 0.f, 0.f };              ///< Space between the upper plate and its strokes.
        constexpr float DigitGap = 1.4f;                                     ///< Space the font keeps after a digit, which no number needs at its end.
        constexpr Edges RoundsMargin = { 0.f, 12.5f, 2.4f - DigitGap, 0.f }; ///< Space between the upper plate and its number.
        constexpr Edges CountsMargin = { 0.f, 5.f, 2.4f, 0.f };              ///< Space between the lower plate and the counts.
        constexpr float CountSpacing = 3.f;                                  ///< Space between the parts of the lower row.
        constexpr Point CartridgeSize = { 10.5f, 12.f };                     ///< Extent of the cartridge there, without the blank edge of its cell.
        constexpr float DigitSize = 16.f;                                    ///< Size of the numbers' font (0x213A30).
        constexpr float StrokePitch = 5.f;                                   ///< Distance between the starts of two strokes.
        constexpr float GlowSpacing = -6.f;                                  ///< Overlap of the glows behind the reserve.
        constexpr float Radians = std::numbers::pi_v<float> / 180.f;         ///< Of one degree.

        /// The panel as a magazine or a weapon is changed (keys at 0x562750).
        ///
        /// @return Clip for the panel: the upper plate slides out, everything tips and comes back.
        std::shared_ptr<const AnimationClip> ShakeClip()
        {
            constexpr float Slide = 95.f, Tilt = 7.f * Radians;
            constexpr float Out = 0.233f, Tipped = 0.333f, Level = 0.5f, Home = 0.667f;
            return Movement({
                AnimationTrack{ "top", AnimatedProperty::TranslationX, { { 0.f, 0.f }, { Out, Slide }, { Level, Slide }, { Home, 0.f } } },
                AnimationTrack{ "", AnimatedProperty::Rotation, { { Out, 0.f }, { Tipped, Tilt }, { Level, 0.f } } },
            });
        }

        /// A count shrinking from a larger size over its glows (0x12AFD0).
        ///
        /// @return Clip for the parent of the digits and of "glows", whose children light one after another.
        std::shared_ptr<const AnimationClip> GainClip()
        {
            constexpr float Length = 0.5f, Large = 28.f / 16.f, Wide = 4.f, Bright = 0.5f;
            std::vector<AnimationTrack> tracks = { { "digits", AnimatedProperty::Scale, { { 0.f, Large }, { Length, 1.f } } } };

            /// When a glow lights and when it is gone.
            struct Span
            {
                const char* Glow; ///< Path of its node.
                float From, To;   ///< Seconds from the start.
            };

            for (const auto& [glow, from, to] : { Span{ "glows/row/0", 0.f, 0.355f }, Span{ "glows/row/1", 0.035f, 0.43f }, Span{ "glows/row/2", 0.18f, Length } })
            {
                tracks.push_back({ glow, AnimatedProperty::Scale, { { from, Wide }, { to, 1.f } } });
                tracks.push_back({ glow, AnimatedProperty::Opacity, { { 0.f, 0.f }, { from, Bright, Curve::Step }, { to, 0.f } } });
            }
            return Movement(std::move(tracks));
        }

        /// A stroke flying off the gauge and spinning (0x134BF0).
        ///
        /// @param step Distance it moves in a sixtieth of a second, up being negative.
        /// @param spin Which way it turns, one or minus one.
        /// @return Clip for the stroke, which is gone at its end.
        std::shared_ptr<const AnimationClip> ThrowClip(Point step, float spin)
        {
            // It ends 67 pixels up, at 60 updates a second, turning 20 degrees in each.
            const float updates = 67.f / -step.Y, length = updates / 60.f;
            return Movement({
                AnimationTrack{ "", AnimatedProperty::TranslationX, { { 0.f, 0.f }, { length, step.X * updates } } },
                AnimationTrack{ "", AnimatedProperty::TranslationY, { { 0.f, 0.f }, { length, step.Y * updates } } },
                AnimationTrack{ "", AnimatedProperty::Rotation, { { 0.f, 0.f }, { length, spin * 20.f * Radians * updates } } },
                AnimationTrack{ "", AnimatedProperty::Visible, { { 0.f, 1.f }, { length, 0.f, Curve::Step } } },
            });
        }

        /// Sets a number in the font of the title's HUD, "Eurostile LT Std".
        ///
        /// @param digits Its text.
        /// @param tint Its colour.
        /// @return The text, measured by its digits' ink.
        Text Number(std::string digits, Colour tint)
        {
            return { .Value = std::move(digits), .Size = DigitSize, .Tint = tint, .Font = GetMenuFont().GetAddress(), .Capitals = true };
        }

        /// Adds a count with its glows, which reach past the digits without taking space in the row.
        ///
        /// @param tree Tree of the HUD's scene.
        /// @param parent Row receiving it.
        /// @param name Local name to copy.
        /// @param glows Glows behind it.
        /// @param digits Text it starts with.
        /// @param style Colours.
        /// @return The node playing the flash, with the children "glows" and "digits".
        NodeID AddCount(NodeTree& tree, NodeID parent, std::string_view name, unsigned glows, std::string digits, const WeaponPanel::Design& style)
        {
            const NodeID node = AddFitted(tree, parent, name, { 0.f, 0.5f });
            tree.Add<Animation>(node, Animation{ .Clip = nullptr, .Playing = false });
            const NodeID middle = screens::Box(tree, node, "glows", {});
            tree.EditLayout(middle).Align = { 0.5f, 0.5f };
            const NodeID row = AddFitted(tree, middle, "row", { 0.5f, 0.5f });
            tree.Add<Stack>(row, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = GlowSpacing });
            for (unsigned i = 0; i < glows; ++i)
            {
                const NodeID glow = screens::Box(tree, row, std::to_string(i), PanelArtwork::GlowSize);
                tree.Add<Shape>(glow, Shape{ .Figure = PanelArtwork::Get().Glow, .Tint = style.Glow });
                tree.EditTransform(glow).Opacity = 0.f;
            }
            tree.Add<Text>(AddFitted(tree, node, "digits", { 0.5f, 0.5f }, { 0.f, 0.f, -DigitGap, 0.f }), Number(std::move(digits), style.Digits));
            return node;
        }
    }

    WeaponPanel::Design::Design() noexcept :
        Plate({ 0.f, 0.f, 0.f, 0.7f }),
        Edge(Faded(screens::Shaded, 0.68f)),
        Loaded(Tinted({ 1.f, 1.f, 0.7f, 1.f }, screens::Shaded)),
        Spent(Faded(Loaded, 0.2f)),
        Digits(Tinted({ 0.8f, 0.8f, 0.8f, 1.f }, screens::Shaded)),
        Grenade(screens::Shaded),
        Glow(screens::Shaded)
    {
    }

    void WeaponPanel::Construct(NodeTree& tree, NodeID panel)
    {
        const PanelArtwork& artwork = PanelArtwork::Get();
        const PlateStyle plates = { .Fill = Style.Plate, .Edge = Style.Edge, .Mirrored = true };
        root = panel;
        tree.Add<Stack>(panel, Stack{ .Direction = Stack::Axis::Vertical });
        // The panel tips around a point beyond the picture's edge, beside the lower plate (0x12CF50).
        tree.EditTransform(panel).Pivot = { 1.49f, 0.83f };
        tree.Add<Animation>(panel, Animation{ .Clip = nullptr, .Playing = false });

        const NodeID top = AddPlate(tree, panel, "top", PanelArtwork::TopSize, artwork.TopPlate, artwork.TopEdge, plates);
        gauge = AddFitted(tree, top, "gauge", {}, GaugeMargin);
        tree.Add<StrokeGauge>(gauge, StrokeGauge{ .Figure = artwork.Falling, .Cell = PanelArtwork::StrokeSize, .Pitch = StrokePitch, .LitTint = Style.Loaded, .SpentTint = Style.Spent });
        // Each waits over the first stroke.
        for (unsigned i = 0; i < ThrownStrokes; ++i)
        {
            thrown[i] = AddFitted(tree, top, "thrown", {}, GaugeMargin);
            tree.Add<Shape>(thrown[i], Shape{ .Figure = artwork.Falling, .Tint = Style.Loaded, .Natural = PanelArtwork::StrokeSize });
            tree.Add<Animation>(thrown[i], Animation{ .Clip = nullptr, .Playing = false });
            tree.EditTransform(thrown[i]).Visible = false;
        }
        rounds = AddFitted(tree, top, "rounds", { 1.f, 0.f }, RoundsMargin);
        tree.Add<Text>(rounds, Number({}, Style.Digits));

        const NodeID bottom = AddPlate(tree, panel, "bottom", PanelArtwork::BottomSize, artwork.BottomPlate, artwork.BottomEdge, plates);
        tree.EditLayout(bottom).Align.X = 1.f;
        const NodeID counts = AddFitted(tree, bottom, "counts", { 1.f, 0.f }, CountsMargin);
        tree.Add<Stack>(counts, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = CountSpacing });
        const auto icon = [&](std::string_view name, const std::shared_ptr<const Path>& figure, Point size, Colour tint)
        {
            const NodeID node = AddFitted(tree, counts, name);
            tree.Add<Shape>(node, Shape{ .Figure = figure, .Tint = tint, .Natural = size });
        };
        icon("grenade", artwork.Grenade, PanelArtwork::GrenadeSize, Style.Grenade);
        grenades.Flash = AddCount(tree, counts, "grenades", 1, "0", Style);
        icon("cartridge", artwork.Falling, CartridgeSize, Style.Loaded);
        reserve.Flash = AddCount(tree, counts, "reserve", 3, "000", Style);
        grenades.Digits = tree.Find(grenades.Flash, "digits");
        reserve.Digits = tree.Find(reserve.Flash, "digits");
    }

    void WeaponPanel::Update(NodeTree& tree, const HUDState& state, float seconds)
    {
        UpdateMagazine(tree, state, seconds);
        const unsigned carried = state.Unlimited ? MostShown : std::min(state.Reserve, MostShown);
        // Another weapon's reserve is not a gain.
        ShowCount(tree, reserve, carried, std::format("{:03}", carried), started && state.AmmoKind == before.AmmoKind);
        ShowCount(tree, grenades, state.Grenades, state.Grenades < 10 ? std::to_string(state.Grenades) : "*", started);
        before = state;
        started = true;
    }

    void WeaponPanel::UpdateMagazine(NodeTree& tree, const HUDState& state, float seconds)
    {
        throwWait = std::max(throwWait - seconds, 0.f);
        if (!started)
        {
            ShowRounds(tree, state.Rounds, state.MagazineSize);
            return;
        }
        const bool changed = state.Weapon != before.Weapon;
        if (changed || (state.Reloading && !before.Reloading))
        {
            static const std::shared_ptr<const AnimationClip> Shake = ShakeClip();
            swapping = true;
            swapTime = 0.f;
            drainFrom = before.Rounds;
            drainMagazine = before.MagazineSize;
            PlayMovement(tree, root, Shake);
        }
        else if (state.Rounds < before.Rounds && !state.Loading)
        {
            // A shot shows at once, whatever was still moving.
            swapping = false;
            if (throwWait <= 0.f)
            {
                ThrowStroke(tree);
                throwWait = state.MagazineSize > Style.Strokes ? Style.EjectWait : 0.f;
            }
        }
        if (!swapping)
        {
            ShowRounds(tree, state.Rounds, state.MagazineSize);
            return;
        }
        swapTime += seconds;
        const float phase = Style.SwapHalf > 0.f ? swapTime / Style.SwapHalf : 2.f;
        if (phase < 1.f)
        {
            ShowRounds(tree, static_cast<unsigned>(static_cast<float>(drainFrom) * (1.f - phase)), drainMagazine);
            return;
        }
        // The title moves the rounds only once the magazine is in, so show those on their way until then.
        const unsigned target = state.Reloading ? std::min(state.Rounds + state.Reserve, state.MagazineSize) : state.Rounds;
        ShowRounds(tree, static_cast<unsigned>(static_cast<float>(target) * std::min(phase - 1.f, 1.f)), state.MagazineSize);
        swapping = phase < 2.f || state.Reloading;
    }

    void WeaponPanel::ShowRounds(NodeTree& tree, unsigned count, unsigned magazine)
    {
        const unsigned strokes = std::min(magazine, Style.Strokes);
        const float share = magazine > 0 ? static_cast<float>(strokes) / static_cast<float>(magazine) : 0.f;
        const unsigned lit = std::min(static_cast<unsigned>(static_cast<float>(count) * share + 0.5f), strokes);
        if (const StrokeGauge& shown = *tree.GetComponent<StrokeGauge>(gauge); shown.Count != strokes || shown.Lit != lit)
        {
            StrokeGauge& edited = *tree.Edit<StrokeGauge>(gauge);
            edited.Count = strokes;
            edited.Lit = lit;
        }
        std::string digits = std::format("{:03}", std::min(count, MostShown));
        if (tree.GetComponent<Text>(rounds)->Value != digits)
            tree.Edit<Text>(rounds)->Value = std::move(digits);
    }

    void WeaponPanel::ThrowStroke(NodeTree& tree)
    {
        using Clip = std::shared_ptr<const AnimationClip>;
        static const std::array<Clip, 6> Throws = {
            ThrowClip({ -5.f, -5.f }, 1.f), ThrowClip({ -5.f, -5.f }, -1.f),
            ThrowClip({ -4.5f, -6.5f }, 1.f), ThrowClip({ -4.5f, -6.5f }, -1.f),
            ThrowClip({ -6.5f, -4.5f }, 1.f), ThrowClip({ -6.5f, -4.5f }, -1.f)
        };
        PlayMovement(tree, thrown[nextThrown], Throws[random() % Throws.size()]);
        nextThrown = (nextThrown + 1) % ThrownStrokes;
    }

    void WeaponPanel::ShowCount(NodeTree& tree, Count& count, unsigned value, std::string digits, bool flash)
    {
        if (tree.GetComponent<Text>(count.Digits)->Value != digits)
            tree.Edit<Text>(count.Digits)->Value = std::move(digits);
        if (flash && value > count.Shown)
        {
            static const std::shared_ptr<const AnimationClip> Gain = GainClip();
            PlayMovement(tree, count.Flash, Gain);
        }
        count.Shown = value;
    }
}
