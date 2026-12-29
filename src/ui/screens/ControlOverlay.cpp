#include <foundry/ui/screens/ControlOverlay.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/i18n/Captions.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/ui/scene/CanvasScaler.hpp>
#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Image.hpp>
#include <foundry/ui/scene/components/Text.hpp>
#include <foundry/ui/screens/MovieStage.hpp>

#include <algorithm>
#include <array>
#include <string>

namespace foundry::ui::screens
{
    namespace
    {
        using namespace scene;

        /// What the game's actions do, by GamepadLayout's order.
        constexpr std::array<std::string_view, input::GamepadLayout::Count> Labels = {
            "RELOAD",
            "MELEE",
            "INTERACT",
            "SUPPRESSOR",
            "BLACK BUTTON",
            "NEXT TRACK",
            "GRENADE",
            "FIRE",
            "FIRE MODE",
            "HEALTH PACK",
            "PREVIOUS WEAPON",
            "SWITCH WEAPON",
            "PAUSE",
            "OBJECTIVES",
            "CROUCH",
            "AIM",
        };
        constexpr std::array<int, 7> Actions = { 15, 7, 0, 2, 6, 11, 14 }; ///< Aim and fire first, stance last.
        constexpr int LeftTrigger = 6;                                     ///< First of the two adjacent physical trigger slots.
        constexpr float Step = 27.f;                                       ///< Distance between action centres in design pixels.
        constexpr float Inset = 10.f;                                      ///< Space on either side of the list.
        constexpr float Icon = 21.f;                                       ///< Keycap or button extent.
        constexpr float Size = 17.f;                                       ///< Action text height.
        constexpr auto Brass = ShadedFromARGB(0xFFEAC77F);                 ///< Fire points and panel rule.
        constexpr auto Ivory = ShadedFromARGB(0xFFF0EFE5);                 ///< Main text and trigger travel.

        /// Translated action and the key or pad button assigned to it.
        struct Hint
        {
            std::string Label;       ///< Caption in the selected language.
            std::string Key;         ///< Fallback when a button has no icon.
            std::uint32_t Image = 0; ///< Atlas handle, zero to show the key name.
        };

        /// Draws a live profile above the recorded travel rail in its local space.
        /// @param painter Recorder transformed to the rail.
        /// @param gauge Current travel, actuation and motor response.
        /// @param width Rail width in design pixels.
        void Track(Painter& painter, const input::TriggerGauge& gauge, float width)
        {
            const auto force = gauge.Kickback ? ShadedFromARGB(0xFFF07553) : ShadedFromARGB(0xB9D7B274);
            const auto state = gauge.Pressed ? Brass : Ivory;
            const float zone = width / static_cast<float>(gauge.Resistance.size());
            for (unsigned i = 0; i < gauge.Resistance.size(); ++i)
            {
                const float strength = gauge.Resistance[i] * 6.f;
                if (strength > 0)
                    painter.Rectangle({ zone * static_cast<float>(i), -strength, zone - 1.f, strength }, force);
            }
            if (gauge.Travel > 0)
                painter.Rectangle({ 0, 0, gauge.Travel * width, 3 }, state);
            if (gauge.Actuation >= 0)
            {
                const float at = width * gauge.Actuation;
                painter.Rectangle({ at - 1, -5, 2, 9 }, state);
            }
        }
    }

    ControlOverlay::ControlOverlay(input::Controls& input, const interface::PromptAtlas& images, const i18n::Captions* translations) :
        controls(input),
        atlas(images),
        captions(translations)
    {
        SetLayer(scene::SceneLayer::Overlay);
        SetModal(false);
        SetInteractive(false);
    }

    void ControlOverlay::Update(const scene::FrameTime&, scene::SceneInput&)
    {
        const bool keyboard = controls.GetDevice().IsKeyboardActive();
        const Bindings current = {
            .Keyboard = keyboard,
            .Revision = keyboard ? controls.GetMapping().GetRevision() : controls.GetBindings().GetRevision(),
            .Language = GetRuntime().GetTexts().GetRevision(),
            .Family = keyboard ? foundry::host::ControllerFamily::Generic : controls.GetArtwork().GetFamily(),
            .Layout = keyboard ? input::GamepadLayout() : controls.GetBindings().GetLayout(),
            .Metrics = GetNodes().GetSurface().Text,
        };
        if (!previous || current.Keyboard != previous->Keyboard || current.Revision != previous->Revision || current.Language != previous->Language || current.Family != previous->Family || current.Layout.Keys != previous->Layout.Keys || current.Metrics != previous->Metrics)
        {
            Build(current);
            previous = current;
        }
    }

    void ControlOverlay::Build(const Bindings& bindings)
    {
        using namespace scene;
        auto& tree = GetNodes();
        if (panel)
            tree.Destroy(panel);
        panel = {};
        tracks = {};
        const auto hint = [&](int action)
        {
            Hint row;
            if (action < 0)
                return row;
            if (bindings.Keyboard)
            {
                row.Key = controls.GetMapping().ButtonKey(action);
                if (row.Key.empty())
                    return row;
                row.Image = atlas.Find("K:" + row.Key);
            }
            else
            {
                const auto mask = controls.GetBindings().GetButtons(action);
                if (!mask)
                    return row;
                row.Key = interface::ControllerArtwork::Combination(bindings.Family, mask);
                if (std::has_single_bit(mask))
                    row.Image = atlas.Find(interface::ControllerArtwork::Resolve(bindings.Family, std::countr_zero(mask)).Icon);
            }
            const auto label = Labels[static_cast<unsigned>(action)];
            row.Label = captions ? captions->Render(label, true) : std::string(label);
            return row;
        };

        std::array<Hint, Actions.size()> rows;
        unsigned count = 0;
        const int left = bindings.Layout.Action(LeftTrigger);
        const int right = bindings.Layout.Action(LeftTrigger + 1);
        const bool gauges = !bindings.Keyboard && left >= 0 && right >= 0 &&
                            controls.GetBindings().GetButtons(left) == input::ButtonBit(LeftTrigger) &&
                            controls.GetBindings().GetButtons(right) == input::ButtonBit(LeftTrigger + 1);
        for (const int action : Actions)
        {
            if (gauges && (action == left || action == right))
                continue;
            auto row = hint(action);
            if (!row.Label.empty())
                rows[count++] = std::move(row);
        }
        if (!count && !gauges)
            return;
        const auto measure = [&](std::string_view value, float size)
        {
            return bindings.Metrics ? bindings.Metrics->Width(value, size, {}) : 0.f;
        };
        float keyWidth = Icon;
        float labelWidth = 0;
        for (unsigned i = 0; i < count; ++i)
        {
            labelWidth = std::max(labelWidth, measure(rows[i].Label, Size));
            if (!rows[i].Image)
                keyWidth = std::max(keyWidth, measure(rows[i].Key, Size - 2));
        }
        keyWidth = std::min(68.f, keyWidth);
        const float width = std::clamp(keyWidth + 9.f + labelWidth + 2 * Inset, gauges ? 246.f : 160.f, 310.f);
        const float body = Step * static_cast<float>(count);
        const Point extent = { width, body + (gauges ? 59.f : 12.f) };
        panel = Box(tree, tree.GetRoot(), "control hints", extent);
        auto& layout = tree.EditLayout(panel);
        layout.Align = { .048f, .72f };
        tree.Add<Fill>(panel, Fill{ .Tint = ShadedFromARGB(0x930C0F0F) });
        const auto place = [&](std::string_view name, float x, float y, float w, float h)
        {
            const auto node = Box(tree, panel, name, { w, h });
            tree.EditLayout(node).Margin = { x, y, 0, 0 };
            return node;
        };
        tree.Add<Fill>(place("rule", 0, 0, 2, extent.Y), Fill{ .Tint = Brass });

        const auto add = [&](Hint& row, float x, float y, float span, float slot)
        {
            const auto text = [&](std::string value, float at, float room, float size, bool key)
            {
                const float actual = measure(value, size);
                if (actual > room)
                    size *= room / actual;
                const auto node = place(key ? "key" : "action", at, y, room, Step);
                tree.Add<Text>(node, Text{ .Value = std::move(value), .Size = size, .Tint = key ? Brass : Ivory, .Align = { key ? .5f : 0.f, .5f }, .Shadow = true, .Capitals = true });
            };
            if (row.Image)
            {
                const auto node = place("button", x + (slot - Icon) * .5f, y + (Step - Icon) * .5f, Icon, Icon);
                tree.Add<Image>(node, Image{ .Kind = Image::Source::Prompt, .ID = row.Image });
            }
            else
                text(std::move(row.Key), x, slot, Size - 2, true);
            text(std::move(row.Label), x + slot + 8, span - slot - 8, Size, false);
        };
        for (unsigned i = 0; i < count; ++i)
            add(rows[i], Inset, 6 + Step * static_cast<float>(i), width - 2 * Inset, keyWidth);
        if (gauges)
        {
            const float span = (width - 4 * Inset) * .5f;
            tree.Add<Fill>(place("divider", Inset, body + 8, width - 2 * Inset, 1), Fill{ .Tint = ShadedFromARGB(0x889E988B) });
            for (unsigned side = 0; side < tracks.size(); ++side)
            {
                const float x = Inset + static_cast<float>(side) * (span + 2 * Inset);
                auto row = hint(side ? right : left);
                add(row, x, body + 12, span, Icon);
                tracks[side] = place("travel", x, body + 46, span, 3);
                tree.Add<Fill>(tracks[side], Fill{ .Tint = ShadedFromARGB(0xC3727469) });
            }
        }
    }

    void ControlOverlay::Draw(scene::Painter& painter, const scene::FrameTime&)
    {
        if (!tracks.front())
            return;
        const auto gauges = controls.GetTriggers().GetGauges();
        const auto& tree = GetNodes();
        for (unsigned side = 0; side < tracks.size(); ++side)
        {
            painter.SetTransform(tree.World(tracks[side]));
            Track(painter, gauges[side], tree.Slot(tracks[side]).Width);
        }
        painter.SetTransform({});
    }
}
