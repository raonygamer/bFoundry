#pragma once
#include <cstddef>
#include <cstdint>

// The contract between the renderer and whoever replaces its textures. Mods use <blackout/Textures.hpp>.
namespace blackout
{
    // One mip level. Block compressed formats count rows of 4x4 blocks.
    struct TextureLevel
    {
        const std::uint8_t* Data;
        std::uint32_t Pitch, Rows;
    };

    // Level 0 first, each level half the size of the one before. Format is a DXGI_FORMAT value.
    struct TextureImage
    {
        std::uint32_t Format, Width, Height, LevelCount;
        const TextureLevel* Levels;
    };

    // A 2D texture the game is about to draw. The pointers are valid during the call.
    struct GuestTexture
    {
        std::uint32_t Format; // Xbox D3DFORMAT
        std::uint32_t Width, Height, Levels;
        const std::uint8_t* Data; // level 0 as the game stores it
        std::size_t Size;
        const std::uint32_t* Palette; // the 256 colours of a paletted texture, otherwise null
    };

    // The renderer decodes the original when asked, as BGRA8 or the block format it uploads.
    struct TextureOriginal
    {
        using Receiver = void (*)(void* receiver, const TextureImage& image);
        void* Context;
        bool (*Read)(void* context, void* receiver, Receiver receive);

        bool read(void* receiver, Receiver receive) const
        {
            return Read(Context, receiver, receive);
        }
    };

    enum class TextureResolution
    {
        Original, // draw what the game has, and don't ask again until the revision, the arrivals or the texture change
        Pending,  // ask again on a later frame
        Replaced  // the result holds the image until it is released
    };

    struct ResolvedTexture
    {
        TextureImage Image;
        void* Lease;
    };

    // Called by the render thread alone. Resolve and Revision must not wait for files or image work.
    struct TextureReplacements
    {
        // 0 when nothing replaces or records textures. A new value means every texture is asked again.
        std::uint64_t (*Revision)();
        // A new value means replacements were added: textures drawn as the original are asked again, the rest keep theirs.
        std::uint64_t (*Arrivals)();
        // key is 0 on the first call for some contents and keeps what was written until they change
        TextureResolution (*Resolve)(const GuestTexture& texture, const TextureOriginal& original, std::uint64_t* key, ResolvedTexture* result);
        void (*Release)(void* lease);

        std::uint64_t revision() const
        {
            return Revision();
        }

        std::uint64_t arrivals() const
        {
            return Arrivals();
        }

        TextureResolution resolve(const GuestTexture& texture, const TextureOriginal& original, std::uint64_t& key, ResolvedTexture& result) const
        {
            return Resolve(texture, original, &key, &result);
        }

        void release(void* lease) const
        {
            Release(lease);
        }
    };

    inline constexpr char TextureReplacementService[] = "graphics.texture-replacements.2";
}
