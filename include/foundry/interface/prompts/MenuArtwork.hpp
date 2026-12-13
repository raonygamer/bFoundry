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

    /// The prompts' artwork beside the menus' clips: an image placed at a clip shows left of it, or of the
    /// caption it holds, as tall as its line, as long as the clip shows, and as faded as it is. Drawn within the
    /// front end's movies' pass. On the title's thread.
    class FOUNDRY_API MenuArtwork
    {
    public:
        /// Binds menu icon capture to the artwork and measurement services.
        ///
        /// @param promptAtlas Atlas borrowed during placement.
        /// @param clipGeometry Clip measurement service borrowed during capture.
        MenuArtwork(const PromptAtlas& promptAtlas, ui::ClipGeometry& clipGeometry) noexcept :
            atlas(promptAtlas),
            geometry(clipGeometry)
        {
        }

        /// Removes registered clip anchors without discarding already captured sprites.
        void Clear() noexcept
        {
            anchors.clear();
        }

        /// Looks up artwork with a generic fallback for keyboard keys.
        ///
        /// @param name Atlas key, prefixed with K: for keyboard prompts.
        /// @return One plus the atlas index, or zero if neither requested nor fallback artwork exists.
        std::uint32_t Image(std::string_view name) const noexcept;

        /// Records an image next to the clip's caption or bounds for future capture.
        ///
        /// @param clip Live instance in the current menu.
        /// @param name Artwork key passed to Image.
        /// @return False for a missing clip, empty name or unavailable image.
        bool Place(GPointer<apt::CIH> clip, std::string_view name);

        /// Replaces the pending sprite list with icons for visible matching clips in the current frame.
        ///
        /// @note Footer clips outside Main need the full-screen scene's opacity applied explicitly.
        /// @param root Current menu movie, or null to clear pending sprites.
        /// @param most Upper bound on opacity, nonpositive to hide all icons.
        void Capture(GPointer<apt::CIH> root, float most);

        /// Draws the captured icons and consumes the list.
        ///
        /// @param canvas Canvas inside the front end's active movie pass.
        void Draw(GameCanvas& canvas);

    private:
        /// Identity and caption of a clip decorated by Place.
        struct Anchor
        {
            GPointer<apt::CIH> Clip;   ///< Instance matched against the current display list.
            GPointer<apt::CIH> Parent; ///< Parent captured when placing the icon.
            GPointer<apt::CIH> Field;  ///< First nested text field, if present.
            bjit::guest::Address Data; ///< Instance data used to detect reuse of the clip address.
            std::uint32_t Image;       ///< Atlas index plus one assigned at placement.
        };

        /// Snapshot of one visible icon for the movie pass.
        struct Sprite
        {
            std::uint32_t Image; ///< Atlas index plus one passed to the canvas.
            float X,             ///< Left edge in canvas units.
                Y,               ///< Upper edge in canvas units.
                Size,            ///< Square side length in canvas units.
                Opacity;         ///< Combined opacity after the scene fade.
        };

        /// Captures matching descendants, applying ancestor opacity and preferring the first line's capital
        /// height for centring.
        ///
        /// @param parent Live display list owner to descend from.
        /// @param inset Horizontal stage inset for the display aspect.
        /// @param most Maximum opacity allowed by the enclosing scene.
        void Collect(GPointer<apt::CIH> parent, float inset, float most);

        const PromptAtlas& atlas;    ///< Shared source of keycaps and controller artwork.
        ui::ClipGeometry& geometry;  ///< Measures fallback clip bounds in stage units.
        std::vector<Anchor> anchors; ///< Placements kept until the next Clear.
        std::vector<Sprite> frame;   ///< Screen positions and opacity pending Draw.
    };
}
