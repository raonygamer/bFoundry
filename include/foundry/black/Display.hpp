#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Camera.hpp>

#include <foundry/Padding.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

// BLACK's display and its HUD (USA default.xbe).
namespace black
{
    using foundry::Padding;

    struct GammaRamp;
    struct Viewport;

    // A list of what the display draws in a frame.
    struct DrawList
    {
        Padding<0x18> Unknown0;

        // Draws the list in ESI (0x176F60). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<DrawList>>)>::Resolved Draw;
    };

    static_assert(sizeof(DrawList) == 0x18);

    // The display: the TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
        std::uint32_t ViewportWidth;
        Padding<0x0C - 0x04> Unknown4;
        // Nonzero for a widescreen TV: the view setup then draws at 16:9.
        std::uint8_t Wide;
        Padding<0xCA6C - 0x0D> UnknownD;
        // The world's lists, then the weapon in the player's hand's.
        std::array<DrawList, 5> SceneLists;
        DrawList Viewmodel;
        Padding<0xD428 - 0xCAFC> UnknownCAFC;
        // The frame's size in pixels.
        std::int32_t Width;
        std::int32_t Height;
        Padding<0xD450 - 0xD430> UnknownD430;
        // The camera the world is drawn through.
        GameCamera Camera;
        Padding<0xD4C4 - 0xD450 - sizeof(GameCamera)> UnknownD4BC;
        // The width over the height the views are drawn at: 4:3, or 16:9 when Wide.
        float Aspect;
        Padding<0xD5B0 - 0xD4C8> UnknownD4C8;
        // The screen's fade, from 0 for black to 1 for shown, which the front end's
        // transitions set (0x15A8A0) and the gamma ramp is built from with Brightness
        // (0x176393).
        float Fade;
        // The picture setup's brightness, from 0 to 1, which the gamma ramp is built from.
        float Brightness;

        // Read by the view setup at 0x15A960.
        FOUNDRY_API static GPointer<GPointer<Display>>::Resolved Current;
        // The gamma ramp the game's picture is shown through, which 0x176360 builds from the
        // display's brightness, colour gains and fade.
        FOUNDRY_API static GPointer<const GammaRamp>::Resolved ActiveGammaRamp;
        // The viewport the game draws into, in pixels of its 640 by 480 frame: 0xEE0 into
        // the device's state at 0x279B50.
        FOUNDRY_API static GPointer<Viewport>::Resolved ActiveViewport;
        // How far the Flash stage reaches past each side of 640 at the display's aspect:
        // 106.67 = 320 × (16:9 ÷ 4:3 − 1) for a widescreen TV, which the view setup reads.
        FOUNDRY_API static GPointer<float>::Resolved StageInset;

        static Display* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(Display, Wide) == 0x0C && offsetof(Display, SceneLists) == 0xCA6C && offsetof(Display, Viewmodel) == 0xCAE4 && offsetof(Display, Camera) == 0xD450 && offsetof(Display, Width) == 0xD428 && offsetof(Display, Height) == 0xD42C && offsetof(Display, Aspect) == 0xD4C4 && offsetof(Display, Brightness) == 0xD5B4);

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
    };

    // A HUD frame: the rectangle a HUD item draws in.
    struct HUDFrame
    {
        Padding<0x0C> Unknown0;
        float Height;
    };

    static_assert(offsetof(HUDFrame, Height) == 0x0C);

    // A HUD item, as the items' draw at 0x21260 calls it: its frame, and its own draw.
    struct HUDItem
    {
        Padding<0x40> Unknown0;
        GPointer<HUDFrame> Bounds;
        // Its own draw; its signature is not known yet.
        GPointer<void> Draw;
    };

    static_assert(offsetof(HUDItem, Bounds) == 0x40 && offsetof(HUDItem, Draw) == 0x44);

    // Where one of the player HUD's anchors sits, X from 0 at the left to 1 at the right.
    struct HUDAnchor
    {
        float X, Y;
    };

    // One of the player HUD's components: the frame it places, and the anchor it places it
    // by, an index into PlayerHUD::anchors.
    struct HUDComponent
    {
        Padding<0x04> Unknown0;
        GPointer<HUDFrame> Bounds;
        GPointer<HUDComponent> Next;
        Padding<0x10 - 0x0C> UnknownC;
        std::uint32_t Anchor;
    };

    static_assert(offsetof(HUDComponent, Next) == 0x08 && offsetof(HUDComponent, Anchor) == 0x10);

    // A HUD's list of items.
    struct HUDList
    {
        Padding<0x60> Unknown0;

        // Draws a HUD's items, the list in ECX.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved Draw;
    };

    static_assert(sizeof(HUDList) == 0x60);

    // The player's HUD, whose list of items HUDList::draw draws.
    struct PlayerHUD
    {
        Padding<0x40> Unknown0;
        HUDList List;
        GPointer<HUDComponent> Components;

        // Where each anchor its components are placed by sits.
        FOUNDRY_API static GPointer<HUDAnchor>::Resolved Anchors;
        // The height of a frame placed at the middle anchors.
        FOUNDRY_API static GPointer<float>::Resolved MiddleHeight;

        static PlayerHUD* FromList(bjit::guest::Address list) noexcept
        {
            return bjit::guest::ToPointer<PlayerHUD>(list - static_cast<bjit::guest::Address>(offsetof(PlayerHUD, List)));
        }

        static HUDAnchor Anchor(std::uint32_t index) noexcept
        {
            return Anchors[index];
        }
    };

    static_assert(offsetof(PlayerHUD, List) == 0x40 && offsetof(PlayerHUD, Components) == 0xA0);

}
