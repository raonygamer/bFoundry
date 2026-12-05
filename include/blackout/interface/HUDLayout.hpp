#pragma once

#include <blackout/game/Address.hpp>

#include <bjit/Memory.hpp>
#include <blackout/GPointer.hpp>
#include <blackout/Padding.hpp>

#include <cstddef>
#include <cstdint>

// BLACK's display and its HUD (USA default.xbe), as far as the interface uses them.
namespace blackout::interface::layout
{
    // The display: the TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
        // The display, which the view setup at 0x15A960 reads.
        static constexpr game::Address Current = { 0x002D67F4 };

        std::uint32_t ViewportWidth;
        Padding<0x0C - 0x04> Unknown4;
        // Nonzero for a widescreen TV: the view setup then draws at 16:9.
        std::uint8_t Wide;
        Padding<0xD428 - 0x0D> UnknownD;
        // The frame's size in pixels.
        std::int32_t Width;
        std::int32_t Height;
        Padding<0xD4C4 - 0xD430> UnknownD430;
        // The width over the height the views are drawn at: 4:3, or 16:9 when Wide.
        float Aspect;
        Padding<0xD5B4 - 0xD4C8> UnknownD4C8;
        // The picture setup's brightness, from 0 to 1, which the gamma ramp is built from.
        float Brightness;

        static Display* current() noexcept
        {
            const auto display = bjit::load<bjit::Address>(Current);
            return display != 0 ? bjit::toPointer<Display>(display) : nullptr;
        }
    };

    static_assert(offsetof(Display, Wide) == 0x0C && offsetof(Display, Width) == 0xD428 && offsetof(Display, Height) == 0xD42C && offsetof(Display, Aspect) == 0xD4C4 && offsetof(Display, Brightness) == 0xD5B4);

    // The viewport the game draws into, in pixels of its 640 by 480 frame.
    struct Viewport
    {
        static constexpr game::Address Current = { 0x00279B50 + 0x0EE0 };

        std::uint32_t X, Y, Width, Height;

        static const Viewport& current() noexcept
        {
            return *bjit::toPointer<const Viewport>(Current);
        }
    };

    // A HUD frame: the rectangle a HUD item draws in.
    struct Frame
    {
        Padding<0x0C> Unknown0;
        float Height;
    };

    static_assert(offsetof(Frame, Height) == 0x0C);

    // A HUD item, as the items' draw at 0x21260 calls it: its frame, and its own draw.
    struct Item
    {
        Padding<0x40> Unknown0;
        GPointer<Frame> Bounds;
        bjit::Address Draw;
    };

    static_assert(offsetof(Item, Bounds) == 0x40 && offsetof(Item, Draw) == 0x44);

    // One of the player HUD's components: the frame it places, and the anchor it places it
    // by, an index into PlayerHUD::Anchors.
    struct Component
    {
        Padding<0x04> Unknown0;
        GPointer<Frame> Bounds;
        GPointer<Component> Next;
        Padding<0x10 - 0x0C> UnknownC;
        std::uint32_t Anchor;
    };

    static_assert(offsetof(Component, Next) == 0x08 && offsetof(Component, Anchor) == 0x10);

    // The player's HUD, whose list of items HUDList::draw draws.
    struct PlayerHUD
    {
        // Where each anchor sits, X from 0 at the left to 1 at the right.
        struct Anchor
        {
            float X, Y;
        };

        static constexpr game::Address Anchors = { 0x002AD968 };
        // The height of a frame placed at the middle anchors.
        static constexpr game::Address MiddleHeight = { 0x002AD9BC };

        Padding<0x40> Unknown0;
        Padding<0x60> List;
        GPointer<Component> Components;

        static PlayerHUD* fromList(bjit::Address list) noexcept
        {
            return bjit::toPointer<PlayerHUD>(list - static_cast<bjit::Address>(offsetof(PlayerHUD, List)));
        }

        static Anchor anchor(std::uint32_t index) noexcept
        {
            return bjit::load<Anchor>(Anchors + index * sizeof(Anchor));
        }
    };

    static_assert(offsetof(PlayerHUD, List) == 0x40 && offsetof(PlayerHUD, Components) == 0xA0);
}
