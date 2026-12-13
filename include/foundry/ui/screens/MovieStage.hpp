#pragma once

#include <foundry/Export.hpp>

#include <foundry/GPointer.hpp>
#include <foundry/ui/scene/Geometry.hpp>
#include <foundry/ui/scene/Node.hpp>
#include <foundry/ui/scene/blueprints/RulerBlueprint.hpp>

#include <bjit/guest/Memory.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace black
{
    struct FrontEnd;
}

namespace foundry::ui::scene
{
    class NodeTree;
}

// What the screens in place of the front end's movies share of the movies: their stage and
// frame rate, Apt's colours and text fields, and the game's lookups of their strings and
// textures.
namespace foundry::ui::screens
{
    // A movie's stage, in whose units its screen is laid out, and its frame rate.
    inline constexpr scene::Point Stage = { 640.f, 480.f };
    inline constexpr float FrameSeconds = 1.f / 30.f;

    // Apt draws the movies' colours at half intensity, which the game's gamma ramp brings
    // back up; the runtime draws through the same ramp.
    inline constexpr scene::Colour Shaded = { 0.5f, 0.5f, 0.5f, 1.f };

    // A movie's colour, ARGB, at Apt's half intensity.
    constexpr scene::Colour ShadedFromARGB(std::uint32_t argb) noexcept
    {
        return scene::Tinted(scene::RGBA(argb >> 16 & 0xFF, argb >> 8 & 0xFF, argb & 0xFF, argb >> 24), Shaded);
    }

    // Where Apt sets a text field's text: its bounds' top left, which the movies' fields
    // have 2 above and left of their origin, plus 2 across and 6 down (0x118764).
    inline constexpr scene::Point FieldInset = { 2.f, 6.f };

    // Where a box of size sits in parent at its top left corner, as a layout aligns it.
    constexpr scene::Point Alignment(scene::Point corner, scene::Point size, scene::Point parent) noexcept
    {
        return { corner.X / (parent.X - size.X), corner.Y / (parent.Y - size.Y) };
    }

    // Whether a page let go with its movie's Main at frame (from 0) of its frames plays out:
    // the front end (0x1245AB) reads Main's frame as it calls Release and, where that is more
    // than 10 frames short of its last, takes the page as gone at once.
    inline bool PlaysOut(float frame, std::uint32_t frames) noexcept
    {
        return std::floor(frame) + 1.f + 10.f >= static_cast<float>(frames);
    }

    // The key a movie's frame shows of keys, in frame order, each with its Frame: the last at
    // or before frame, held until the next; the first before it.
    template <typename Key, std::size_t Extent>
    const Key& HeldKey(std::span<const Key, Extent> keys, std::uint32_t frame) noexcept
    {
        const Key* held = &keys.front();
        for (const Key& next : keys)
        {
            if (next.Frame > frame)
            {
                break;
            }
            held = &next;
        }
        return *held;
    }

    // A native's parameters, each "0", as a movie's TriggerGamecode sets them, where the
    // front end keeps them: none while a call of a page's script waits on them.
    FOUNDRY_API GPointer<const char> NativeParameters(black::FrontEnd& frontEnd);

    // A ruler of the front end's, as the pages draw them: in ffb7c2b0 at half intensity.
    FOUNDRY_API scene::RulerBlueprint Ruler(scene::RulerType type);

    // A node of a fixed size in parent.
    FOUNDRY_API scene::NodeID Box(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point size);

    // A node of a fixed size placed at its top left corner in parent, of parentSize, as the
    // movie places it on its stage.
    FOUNDRY_API scene::NodeID Placed(scene::NodeTree& tree, scene::NodeID parent, std::string_view name, scene::Point corner, scene::Point size, scene::Point parentSize = Stage);

    // A string of the game's shown in a node's Text, as a movie's "$" shows it: asked of the
    // game's lookup again each frame, as what it gives changes with the language and the
    // device in use (i18n::GameText), which keeps a string at one address while it does
    // not change. None where the game has none.
    class FOUNDRY_API GameStringText
    {
    public:
        GameStringText() = default;
        GameStringText(scene::NodeID textNode, std::string_view name) noexcept;
        // By its ID, where its name is not known.
        GameStringText(scene::NodeID textNode, std::uint32_t stringID) noexcept;

        // Sets the node's text where the game's string changed.
        void Refresh(scene::NodeTree& tree);

    private:
        scene::NodeID node;
        std::uint32_t id = 0;
        bjit::guest::Address shown = 0;
        bool read = false;
    };

    // The Direct3D header of a texture page of the movie named, in title memory, as the
    // front end loaded it (black::FrontEnd::FindMovie), or 0 where it has not.
    FOUNDRY_API bjit::guest::Address TexturePage(GPointer<const char> movie, std::uint32_t page);
    // The same, by a name no string of the game's holds, as the front end's shared "common":
    // the lookup is given a copy of the name, made once in the game's heap and kept.
    FOUNDRY_API bjit::guest::Address TexturePage(std::string_view movie, std::uint32_t page);
}
