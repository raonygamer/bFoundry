#pragma once
#include <cstdint>

struct X86Context;

namespace blackout
{
    // Identifiers belong to the presentation atlas. Zero is an unavailable image.
    struct SpriteAtlas
    {
        std::uint32_t (*Find)(const char*);

        std::uint32_t find(const char* name) const
        {
            return Find(name);
        }
    };

    inline constexpr char SpriteAtlasService[] = "graphics.sprite.atlas.1";

    // Borrowed, NUL-terminated UTF-8 for artwork supported by the inline text renderer.
    struct SpriteFont
    {
        const char* (*Find)(const char* name);

        const char* find(const char* name) const
        {
            return Find(name);
        }
    };

    inline constexpr char SpriteFontService[] = "graphics.sprite.font.1";

    struct ViewSprite
    {
        std::uint32_t Image;
        float X, Y, Width, Height, Opacity;
    };

    // Capture on the guest thread while interpolated transforms are applied.
    // Bounds are Flash stage units. Emitted rectangles are fractions of the presentation viewport.
    struct MovieSpriteFrame
    {
        X86Context& CPU;
        std::uint32_t Root;
        float Aspect;
        bool (*StageBounds)(X86Context&, std::uint32_t, float*, bool);
        void (*Submit)(const ViewSprite&);

        bool stageBounds(std::uint32_t clip, float (&box)[4]) const
        {
            return StageBounds(CPU, clip, box, false);
        }

        void submit(const ViewSprite& sprite) const
        {
            Submit(sprite);
        }
    };

    struct MovieSprites
    {
        bool (*IsAnchor)(std::uint32_t);
        bool (*Visible)();
        void (*Collect)(const MovieSpriteFrame&);

        bool isAnchor(std::uint32_t clip) const
        {
            return IsAnchor && IsAnchor(clip);
        }

        bool visible() const
        {
            return Visible();
        }

        void collect(const MovieSpriteFrame& frame) const
        {
            Collect(frame);
        }
    };

    inline constexpr char MovieSpritesService[] = "ui.movie.sprites.1";
}
