#pragma once

#include <foundry/GPointer.hpp>
#include <foundry/black/Black.hpp>

#include <bjit/Memory.hpp>
#include <foundry/Padding.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's display and its HUD (USA default.xbe), as far as the interface uses them.
namespace foundry::interface::layout
{
    // The display: the TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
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
        Padding<0xD5B0 - 0xD4C8> UnknownD4C8;
        // The screen's fade, from 0 for black to 1 for shown, which the front end's
        // transitions set (0x15A8A0) and the gamma ramp is built from with Brightness
        // (0x176393).
        float Fade;
        // The picture setup's brightness, from 0 to 1, which the gamma ramp is built from.
        float Brightness;

        static Display* current() noexcept
        {
            return black::Display::current->get();
        }
    };

    static_assert(offsetof(Display, Wide) == 0x0C && offsetof(Display, Width) == 0xD428 && offsetof(Display, Height) == 0xD42C && offsetof(Display, Aspect) == 0xD4C4 && offsetof(Display, Brightness) == 0xD5B4);

    // A D3DGAMMARAMP: what each level of red, green and blue is shown as.
    struct GammaRamp
    {
        std::array<std::uint8_t, 256> Red;
        std::array<std::uint8_t, 256> Green;
        std::array<std::uint8_t, 256> Blue;
    };

    // The viewport the game draws into, in pixels of its 640 by 480 frame.
    struct Viewport
    {
        std::uint32_t X, Y, Width, Height;

        static const Viewport& current() noexcept
        {
            return *black::Display::viewport;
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

    // Where one of the player HUD's anchors sits, X from 0 at the left to 1 at the right.
    struct HUDAnchor
    {
        float X, Y;
    };

    // One of the player HUD's components: the frame it places, and the anchor it places it
    // by, an index into black::PlayerHUD::anchors.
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
        Padding<0x40> Unknown0;
        Padding<0x60> List;
        GPointer<Component> Components;

        static PlayerHUD* fromList(bjit::Address list) noexcept
        {
            return bjit::toPointer<PlayerHUD>(list - static_cast<bjit::Address>(offsetof(PlayerHUD, List)));
        }

        static HUDAnchor anchor(std::uint32_t index) noexcept
        {
            return black::PlayerHUD::anchors[index];
        }
    };

    static_assert(offsetof(PlayerHUD, List) == 0x40 && offsetof(PlayerHUD, Components) == 0xA0);
}
