#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/scene/Painter.hpp>
#include <foundry/ui/widgets/Component.hpp>
#include <foundry/ui/widgets/NodeTemplate.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace foundry::ui::parts
{
    // A prompt's caption, drawn from its widget's origin as the movies' Control_Prompt clips
    // draw theirs, in the game's font.
    class FOUNDRY_API PromptCaption : public widgets::Component
    {
    public:
        // UTF-8.
        std::string Caption;
        float Size = 15.f;
        // 0 for the menus' (ui::menuFont).
        scene::GameFont Font = 0;
        // Where the text's top left is, from the origin.
        scene::Point TextAt = { 18.f, -5.4f };
        // White, as drawn: at half intensity, as the movies' (docs/native-menus.md).
        scene::Colour Colour = { 0.5f, 0.5f, 0.5f, 1.f };

    protected:
        void draw(scene::Painter& painter) override;
    };

    // A prompt's glyph: the prompts' artwork's image (PromptAtlas), filling Size square about
    // its widget's origin; nothing where Image is 0.
    class FOUNDRY_API PromptGlyph : public widgets::Component
    {
    public:
        // 1 plus the image's index.
        std::uint32_t Image = 0;
        float Size = 20.f;
        // Its white as is, as the prompts' artwork is drawn over the movies.
        scene::Colour Colour = { 1.f, 1.f, 1.f, 1.f };

    protected:
        void draw(scene::Painter& painter) override;
    };

    // A button's prompt, as the movies' footers show them: the button's glyph, centred on the
    // root's origin, and its caption right of it. Its "glyph" widget holds the glyph, whose
    // image its owner sets as the player's controller or keyboard changes. It plays Flash,
    // the glyph growing and settling as the movies' prompts do as their button is pressed.
    // Times are the movies' at 30 frames a second.
    class FOUNDRY_API Prompt : public widgets::NodeTemplate
    {
    public:
        static constexpr std::string_view Flash = "flash";
        static constexpr std::string_view GlyphName = "glyph";

        std::string Caption;
        std::uint32_t Image = 0;

        std::shared_ptr<widgets::Widget> construct(widgets::WidgetScene& scene) const override;
    };
}
