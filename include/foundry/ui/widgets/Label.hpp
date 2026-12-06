#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/widgets/Component.hpp>

#include <optional>
#include <string>
#include <utility>

namespace foundry::ui::widgets
{
    // Text in the game's font, aligned within the widget and centred down it.
    class FOUNDRY_API Label : public Component
    {
    public:
        explicit Label(std::string text = {}, float size = 20.f, scene::Colour colour = { 1.f, 1.f, 1.f, 1.f }) :
            Text(std::move(text)),
            Size(size),
            Colour(colour)
        {
        }

        // UTF-8.
        std::string Text;
        float Size;
        scene::Colour Colour;
        std::optional<scene::Colour> FocusedColour;
        scene::TextAlign Align = scene::TextAlign::Left;
        bool Shadow = false;

    protected:
        void draw(scene::Painter& painter) override;
    };
}
