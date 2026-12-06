#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/widgets/Component.hpp>
#include <foundry/ui/widgets/NodeTemplate.hpp>

#include <string_view>

namespace foundry::ui::parts
{
    // A Selector's measures, in its units.
    struct SelectorMeasures
    {
        // The bar's width at least, and its height.
        float Width = 250.f;
        float Height = 26.f;
        // How far left of the root's origin the bar starts.
        float Inset = 5.f;
        // How far the rails reach out from the ticks; the right one at least as far as the
        // canvas's edge.
        float LeftReach = 45.f;
        float RightReach = 400.f;
        float LineThickness = 2.f;
        // Whether the bar reaches out so that the right rail is as long as the left one up
        // to the canvas's right edge, as the menus fit theirs to a widescreen display.
        bool FitToEdge = true;
    };

    // Lays out a Selector's parts each frame, by its measures and by how far open it is.
    class FOUNDRY_API SelectorShape : public widgets::Component
    {
    public:
        explicit SelectorShape(SelectorMeasures measures) noexcept :
            Measures(measures)
        {
        }

        SelectorMeasures Measures;
        // From closed, a sliver in the middle, to open, 0 to 1.
        float Open = 1.f;

        // Where the bar ends on the right, its right tick, as last laid out, in its units.
        float right() const noexcept
        {
            return m_Right;
        }

    protected:
        void layout() override;

    private:
        float m_Right = 0.f;
    };

    // The menus' selector: a dark bar behind the row it is on, a tick at each end, and a rail
    // from each tick outwards, the right one to the canvas's edge, as the movies'
    // Button_Selector_Animation draws it. Its root sits on the row's origin; its units are
    // the row's. Its shape is its root's SelectorShape. It plays Appear, which opens it out
    // from the middle; Scan, a flash across the bar as the selection moves; and Disappear.
    // Times are the movies' at 30 frames a second. Colours are drawn at half, as the game's
    // menus are (see docs/native-menus.md).
    class FOUNDRY_API Selector : public widgets::NodeTemplate
    {
    public:
        static constexpr std::string_view Appear = "appear";
        static constexpr std::string_view Scan = "scan";
        static constexpr std::string_view Disappear = "disappear";

        SelectorMeasures Measures;
        scene::Colour Bar = { 0.f, 0.f, 0.f, 0.5f };
        scene::Colour Line = { 0.5f, 0.5f, 0.5f, 1.f };
        scene::Colour Flash = { 0.5f, 0.5f, 0.5f, 1.f };

        std::shared_ptr<widgets::Widget> construct(widgets::WidgetScene& scene) const override;
    };
}
