#include <foundry/ui/parts/Selector.hpp>

#include <foundry/ui/widgets/Animation.hpp>
#include <foundry/ui/widgets/Shapes.hpp>
#include <foundry/ui/widgets/Widget.hpp>
#include <foundry/ui/widgets/WidgetScene.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace foundry::ui::parts
{
    namespace
    {
        using widgets::Animation;
        using widgets::Property;
        using widgets::Widget;

        constexpr float Frame = 1.f / 30.f;
        // How the selector opens, as the movies' does over its frames 1, 3, 5, 7 and 9: how
        // far each tick is from the middle, by half the bar's width; each tick's height, the
        // bar's width and height, by theirs open; how far the right rail reaches past its
        // end, by its reach; and how opaque the lines and the bar are.
        using Steps = std::array<float, 5>;
        constexpr Steps TickSpread = { 0.072f, 0.478f, 0.768f, 0.942f, 1.f };
        constexpr Steps TickHeight = { 0.302f, 0.6f, 0.83f, 0.96f, 1.f };
        constexpr Steps BarWidth = { 0.1f, 0.409f, 0.662f, 0.859f, 1.f };
        constexpr Steps BarHeight = { 0.115f, 0.42f, 0.67f, 0.862f, 1.f };
        constexpr Steps RightRail = { 1.435f, 1.248f, 1.111f, 1.029f, 1.f };
        constexpr Steps LineOpacity = { 0.f, 0.43f, 0.75f, 0.94f, 1.f };
        constexpr Steps BarOpacity = { 0.f, 0.34f, 0.62f, 0.84f, 1.f };
        // From frame 1 to frame 9.
        constexpr float AppearSeconds = 8 * Frame;
        // Scan's flash, at the movie's frames 4 to 11.
        constexpr std::array<Animation::Key, 9> ScanKeys = { {
            { 0.f, 0.f, widgets::Easing::Linear },
            { 4 * Frame, 0.f, widgets::Easing::Linear },
            { 5 * Frame, 0.35f, widgets::Easing::Linear },
            { 6 * Frame, 0.67f, widgets::Easing::Linear },
            { 7 * Frame, 1.f, widgets::Easing::Linear },
            { 8 * Frame, 0.75f, widgets::Easing::Linear },
            { 9 * Frame, 0.5f, widgets::Easing::Linear },
            { 10 * Frame, 0.25f, widgets::Easing::Linear },
            { 11 * Frame, 0.f, widgets::Easing::Linear },
        } };

        constexpr std::string_view BarName = "bar";
        constexpr std::string_view LeftRailName = "leftRail";
        constexpr std::string_view RightRailName = "rightRail";
        constexpr std::string_view LeftTickName = "leftTick";
        constexpr std::string_view RightTickName = "rightTick";
        constexpr std::string_view ScanName = "scan";

        // steps at open, from 0 to 1, between its own.
        float step(const Steps& steps, float open) noexcept
        {
            const float at = std::clamp(open, 0.f, 1.f) * static_cast<float>(steps.size() - 1);
            const auto index = std::min(static_cast<std::size_t>(at), steps.size() - 2);
            const float between = at - static_cast<float>(index);
            return steps[index] + (steps[index + 1] - steps[index]) * between;
        }

        void place(Widget* part, float x, float width, float height, float opacity)
        {
            if (part)
            {
                part->at({ x, 0.f }).size({ width, height });
                part->Opacity = opacity;
            }
        }

        void add(Widget& root, std::string_view name, scene::Point pivot, scene::Colour colour)
        {
            Widget& made = root.addChild(std::string(name));
            made.Pivot = pivot;
            made.addComponent<widgets::Fill>(colour);
        }
    }

    void SelectorShape::layout()
    {
        Widget& root = widget();
        const SelectorMeasures& measures = Measures;
        const float left = -measures.Inset;
        float width = measures.Width;
        float reach = measures.RightReach;
        // Where the root was last laid out on the canvas, in its own units.
        const scene::Affine& world = root.world();
        if (measures.FitToEdge && world.A > 0.f)
        {
            const float edge = (scene().root().Size.X - world.X) / world.A;
            width = std::max(width, edge - measures.LeftReach - left);
            reach = std::max(reach, edge - (left + width));
        }
        m_Right = left + width;
        const float middle = left + width * 0.5f;
        const float spread = width * 0.5f * step(TickSpread, Open);
        const float leftTick = middle - spread;
        const float rightTick = middle + spread;
        const float lines = step(LineOpacity, Open);
        const float thickness = measures.LineThickness;
        place(root.find(BarName), middle, width * step(BarWidth, Open), measures.Height * step(BarHeight, Open), step(BarOpacity, Open));
        place(root.find(LeftTickName), leftTick, thickness, measures.Height * step(TickHeight, Open), lines);
        place(root.find(RightTickName), rightTick, thickness, measures.Height * step(TickHeight, Open), lines);
        // The rails go out from the ticks: the left one to where it ends, the right one from
        // past its end.
        place(root.find(LeftRailName), leftTick, leftTick - (left - measures.LeftReach), thickness, lines);
        place(root.find(RightRailName), rightTick, left + width + reach * step(RightRail, Open) - rightTick, thickness, lines);
        if (Widget* const flash = root.find(ScanName))
        {
            flash->at({ middle, 0.f }).size({ width, measures.Height });
        }
    }

    std::shared_ptr<Widget> Selector::construct(widgets::WidgetScene& scene) const
    {
        std::shared_ptr<Widget> root = scene.create("selector");
        add(*root, BarName, { 0.5f, 0.5f }, Bar);
        add(*root, LeftRailName, { 1.f, 0.5f }, Line);
        add(*root, RightRailName, { 0.f, 0.5f }, Line);
        add(*root, LeftTickName, { 0.5f, 0.5f }, Line);
        add(*root, RightTickName, { 0.5f, 0.5f }, Line);
        add(*root, ScanName, { 0.5f, 0.5f }, Flash);
        root->find(ScanName)->Opacity = 0.f;
        root->addComponent<SelectorShape>(Measures);

        const auto open = [](Widget& widget, float value)
        {
            if (SelectorShape* const shape = widget.component<SelectorShape>())
            {
                shape->Open = value;
            }
        };
        Animation& appear = root->addComponent<Animation>(std::string(Appear));
        appear.track({}, Property::Opacity, { { 0.f, 1.f, widgets::Easing::Linear } });
        appear.track({}, open, { { 0.f, 0.f, widgets::Easing::Linear }, { AppearSeconds, 1.f, widgets::Easing::Linear } });
        root->addComponent<Animation>(std::string(Scan)).track(std::string(ScanName), Property::Opacity, { ScanKeys.begin(), ScanKeys.end() });
        root->addComponent<Animation>(std::string(Disappear)).track({}, Property::Opacity, { { 0.f, 0.f, widgets::Easing::Linear } });
        return root;
    }
}
