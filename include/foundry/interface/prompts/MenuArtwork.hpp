#pragma once

#include <foundry/Export.hpp>

#include <foundry/apt/AptCharacter.hpp>

#include <foundry/GPointer.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

namespace foundry::ui
{
    class ClipGeometry;
}

namespace foundry::interface
{
    class GameCanvas;
    class PromptAtlas;

    // The prompts' artwork beside the menus' clips: an image placed at a clip shows left of
    // it, or of the caption it holds, as tall as its line, as long as the clip shows, and as
    // faded as it is. Drawn within the front end's movies' pass. On the title's thread.
    class FOUNDRY_API MenuArtwork
    {
    public:
        MenuArtwork(const PromptAtlas& atlas, ui::ClipGeometry& geometry) noexcept :
            m_Atlas(atlas),
            m_Geometry(geometry)
        {
        }

        void clear() noexcept
        {
            m_Anchors.clear();
        }

        // The image named name, or the atlas's key for a key it has no keycap of, as 1 plus
        // its index: 0 where there is no such image.
        std::uint32_t image(std::string_view name) const noexcept;

        // Shows the image named name at clip, or the atlas's key for a key it has no keycap
        // of: false where there is no such image.
        bool place(GPointer<apt::CIH> clip, std::string_view name);

        // Lays the images out as the menus' movie, root, shows the clips now, none more
        // opaque than most: a full-screen scene's fade, which the footers outside the page's
        // Main clip do not follow on their own.
        void capture(GPointer<apt::CIH> root, float most);

        // Draws them, within the movies' pass.
        void draw(GameCanvas& canvas);

    private:
        struct Anchor
        {
            GPointer<apt::CIH> Clip;
            GPointer<apt::CIH> Parent;
            GPointer<apt::CIH> Field;
            bjit::guest::Address Data;
            std::uint32_t Image;
        };

        struct Sprite
        {
            std::uint32_t Image;
            float X, Y, Size, Opacity;
        };

        void collect(GPointer<apt::CIH> parent, float inset, float most);

        const PromptAtlas& m_Atlas;
        ui::ClipGeometry& m_Geometry;
        std::vector<Anchor> m_Anchors;
        std::vector<Sprite> m_Frame;
    };
}
