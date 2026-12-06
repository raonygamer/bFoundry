#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>

#include <optional>

namespace foundry::ui::widgets
{
    // Fills the widget's rectangle.
    class FOUNDRY_API Fill : public Component
    {
    public:
        explicit Fill(scene::Colour colour = { 0.f, 0.f, 0.f, 0.75f }) noexcept :
            Colour(colour)
        {
        }

        scene::Colour Colour;
        // While the widget has the focus, where set.
        std::optional<scene::Colour> FocusedColour;

    protected:
        void draw(scene::Painter& painter) override;
    };

    // Draws the widget's border, Thickness inside its rectangle.
    class FOUNDRY_API Outline : public Component
    {
    public:
        explicit Outline(scene::Colour colour = { 1.f, 1.f, 1.f, 1.f }, float thickness = 2.f) noexcept :
            Colour(colour),
            Thickness(thickness)
        {
        }

        scene::Colour Colour;
        std::optional<scene::Colour> FocusedColour;
        float Thickness;

    protected:
        void draw(scene::Painter& painter) override;
    };
}
