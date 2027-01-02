#pragma once

#include <foundry/black/Black.hpp>
#include <foundry/black/Camera.hpp>
#include <foundry/black/DrawMesh.hpp>
#include <foundry/black/ScreenTint.hpp>

#include <foundry/Padding.hpp>

#include <bjit/guest/Memory.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

/// @file
/// BLACK's display and its HUD (USA default.xbe).

namespace black
{
    using foundry::Padding;

    struct GammaRamp;
    struct Viewport;

    /// One entry in a display list. The list initializer at 0x15A625 advances by five words.
    /// @note USA 0x15A820 stores the mesh, transform, material and trailing arguments, passed
    ///       unchanged to 0x172EB0 by both 0x176FAF and 0x176FE9.
    struct DrawEntry
    {
        GPointer<const DrawMesh> Mesh;           ///< Geometry and indexed strips.
        GPointer<const DrawTransform> Transform; ///< Object transform.
        GPointer<const DrawMaterial> Material;   ///< Selects the setup routine.
        GPointer<const void> Parameters;         ///< Per-strip parameters when present.
        GPointer<const DrawLighting> Auxiliary;  ///< Final argument of the material entry routine.
    };

    /// One sort key and index. The parallel array advances by eight bytes at 0x15A631.
    struct DrawOrder
    {
        std::uint16_t Key;   ///< Secondary key read at USA 0x156D94.
        std::int16_t Depth;  ///< Descending tie breaker for translucent geometry at USA 0x156DC0.
        std::int16_t Index;  ///< Signed entry index at USA 0x176F90.
        std::uint8_t Kind;   ///< Primary key at USA 0x156D88.
        Padding<1> Unknown7; ///< Unmapped tail.
    };

    /// A list of what the display draws in a frame.
    ///
    /// @note The USA list initializer at 0x15A5F0 lays out entries, optional ordering, count and capacity.
    ///       Its first list starts at display + 0x14 + 0xCA58, the next at display + 0x14 + 0xCA70.
    struct DrawList
    {
        GPointer<DrawEntry> Entries; ///< Storage for the records submitted this frame.
        GPointer<DrawOrder> Order;   ///< Parallel sort array, null for unsorted lists.
        std::uint32_t Count;         ///< Entries in use.
        std::uint32_t Capacity;      ///< Maximum safe element count for both arrays.
        std::uint32_t Index;         ///< List number, zero through six at USA 0x15A71A through 0x15A80F.
        Padding<4> Unknown14;        ///< Comparator for ordered entries.

        /// Submits the list for drawing.
        ///
        /// @note Draws the list in ESI (0x176F60). Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<DrawList>>)>::Resolved Draw;
    };

    static_assert(sizeof(DrawEntry) == 20 && offsetof(DrawEntry, Transform) == 4 && offsetof(DrawEntry, Material) == 8 && offsetof(DrawEntry, Parameters) == 12 && offsetof(DrawEntry, Auxiliary) == 16);
    static_assert(sizeof(DrawOrder) == 8 && offsetof(DrawOrder, Index) == 4 && offsetof(DrawOrder, Kind) == 6);
    static_assert(sizeof(DrawList) == 0x18 && offsetof(DrawList, Order) == 4 && offsetof(DrawList, Count) == 8 && offsetof(DrawList, Capacity) == 12 && offsetof(DrawList, Index) == 16);

    /// The display: the TV's shape, and the views and the 2D stage set up for it.
    struct Display
    {
        std::uint32_t ViewportWidth;   ///< Horizontal extent of the active viewport in pixels.
        std::uint32_t ViewportHeight;  ///< Height paired with ViewportWidth at USA 0x173CD7.
        Padding<0x0C - 0x08> Unknown8; ///< Unmapped bytes before Wide.
        /// Nonzero for a widescreen TV: the view setup then draws at 16:9.
        std::uint8_t Wide;
        Padding<0xCA6C - 0x0D> UnknownD; ///< Unmapped bytes before SceneLists.
        /// The world's lists, then the weapon in the player's hand's.
        std::array<DrawList, 5> SceneLists;
        DrawList Viewmodel; ///< Separate list drawn for the item in the player's hands.
        /// @note The USA world pass calls Draw at 0x1EEAB6 with Display + 0xCAFC after submitting the grass.
        DrawList LateWorld;
        Padding<0xCF00 - 0xCB14> UnknownCB14;                       ///< Unmapped bytes before View.
        CameraState View;                                           ///< Active projection and culling data shared with the scene.
        Padding<0xD300 - 0xCF00 - sizeof(CameraState)> UnknownD134; ///< Unmapped bytes before the colour layers.
        ScreenTint Tint;                                            ///< USA 0x1EEB3D passes display + 0xD300 to the final colour pass.
        Padding<0xD428 - 0xD300 - sizeof(ScreenTint)> UnknownD390;  ///< Unmapped bytes before Width.
        /// The frame's size in pixels.
        std::int32_t Width;
        std::int32_t Height;                  ///< Vertical extent of the frame in pixels.
        Padding<0xD450 - 0xD430> UnknownD430; ///< Unmapped bytes before Camera.
        /// The camera the world is drawn through.
        GameCamera Camera;
        Padding<0xD4C4 - 0xD450 - sizeof(GameCamera)> UnknownD4BC; ///< Unmapped bytes before Aspect.
        /// The width over the height the views are drawn at: 4:3, or 16:9 when Wide.
        float Aspect;
        Padding<0xD590 - 0xD4C8> UnknownD4C8;        ///< Before the selected camera.
        GPointer<const ParticleView> ParticleCamera; ///< Selected by USA 0x1705E0 through 0x1705FC.
        Padding<0xD5A0 - 0xD594> UnknownD594;        ///< Before the colour gains.
        /// Red, green and blue multipliers used at 0x17638D, 0x1763C4 and 0x1763FB.
        std::array<float, 3> GammaGains;
        Padding<4> UnknownD5AC; ///< Fourth lane of the vector store, unused by the ramp.
        /// Fraction of the picture visible, from black at zero to fully shown at one.
        ///
        /// @note The screen's fade, from 0 for black to 1 for shown, which the front end's transitions set
        ///       (0x15A8A0) and the gamma ramp is built from with Brightness (0x176393).
        float Fade;
        /// The picture setup's brightness, from 0 to 1, which the gamma ramp is built from.
        float Brightness;

        /// Starts the active view and sets its display response.
        /// @note USA 0x1762B0 receives the display in ECX and the view index in EAX at 0x1EE842.
        ///       It moves ECX into ESI, calls SelectCamera and ends with a plain ret at 0x1764A0.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ECX, GPointer<Display>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved BeginFrame;
        /// Updates the camera, projection and scene lighting shared with the simulation.
        /// @note USA 0x170580 selects one of three cameras at ESI + 0xD3B0 by EAX. Plain ret.
        FOUNDRY_API static GFunction<void(InRegister<bjit::guest::Register::ESI, GPointer<Display>>, InRegister<bjit::guest::Register::EAX, std::uint32_t>)>::Resolved SelectCamera;

        /// Camera-dependent lighting multipliers written by USA 0x170594 and read at 0x16EDF0.
        FOUNDRY_API static GPointer<const std::array<float, 4>>::Resolved LightingGain;

        /// Address of the active display pointer.
        ///
        /// @note Read by the view setup at 0x15A960.
        FOUNDRY_API static GPointer<GPointer<Display>>::Resolved Current;
        /// Colour correction applied to the game picture.
        ///
        /// @note The gamma ramp the game's picture is shown through, which 0x176360 builds from the display's
        ///       brightness, colour gains and fade.
        FOUNDRY_API static GPointer<const GammaRamp>::Resolved ActiveGammaRamp;
        /// Current drawing area within the 640 by 480 frame.
        ///
        /// @note The viewport the game draws into, in pixels of its 640 by 480 frame: 0xEE0 into the device's
        ///       state at 0x279B50.
        FOUNDRY_API static GPointer<Viewport>::Resolved ActiveViewport;
        /// How far the Flash stage reaches past each side of 640 at the display's aspect: 106.67 = 320 × (16:9 ÷
        /// 4:3 − 1) for a widescreen TV, which the view setup reads.
        FOUNDRY_API static GPointer<float>::Resolved StageInset;

        /// Reads the resolved display cell.
        ///
        /// @return The borrowed display object, or null until created.
        static Display* Get() noexcept
        {
            return Current->Get();
        }
    };

    static_assert(offsetof(Display, Tint) == 0xD300);
    static_assert(offsetof(Display, ViewportHeight) == 4 && offsetof(Display, Wide) == 0x0C && offsetof(Display, SceneLists) == 0xCA6C && offsetof(Display, Viewmodel) == 0xCAE4 && offsetof(Display, LateWorld) == 0xCAFC);
    static_assert(offsetof(Display, View) == 0xCF00 && offsetof(Display, ParticleCamera) == 0xD590);
    static_assert(offsetof(Display, Camera) == 0xD450 && offsetof(Display, Width) == 0xD428 && offsetof(Display, Height) == 0xD42C && offsetof(Display, Aspect) == 0xD4C4);
    static_assert(offsetof(Display, GammaGains) == 0xD5A0 && offsetof(Display, Fade) == 0xD5B0 && offsetof(Display, Brightness) == 0xD5B4);

    /// A D3DGAMMARAMP: what each level of red, green and blue is shown as.
    struct GammaRamp
    {
        std::array<std::uint8_t, 256> Red;   ///< Output intensity for each input red level.
        std::array<std::uint8_t, 256> Green; ///< Output intensity for each input green level.
        std::array<std::uint8_t, 256> Blue;  ///< Output intensity for each input blue level.
    };

    static_assert(sizeof(GammaRamp) == 0x300);

    /// The viewport the game draws into, in pixels of its 640 by 480 frame.
    struct Viewport
    {
        std::uint32_t X, ///< Left edge in frame pixels.
            Y,           ///< Top edge in frame pixels.
            Width,       ///< Horizontal extent in pixels.
            Height;      ///< Vertical extent in pixels.
    };

    /// The place, size and colour a HUD component gives its items.
    ///
    /// @note The items' draw (0x21260) multiplies an item's position by the scale, adds the position and multiplies its
    ///       colour by the frame's.
    struct HUDFrame
    {
        std::array<float, 2> Position; ///< Origin of the items in pixels.
        std::array<float, 2> Scale;    ///< Size of an item's pixel on each axis.
        /// White while the HUD's mode shows the component and transparent otherwise (0x12F854).
        std::array<float, 4> Colour;
    };

    static_assert(offsetof(HUDFrame, Scale) == 0x08 && offsetof(HUDFrame, Colour) == 0x10 && sizeof(HUDFrame) == 0x20);

    /// The rectangle a HUD item draws, in its frame's pixels.
    struct HUDRectangle
    {
        float X,    ///< Left edge.
            Y,      ///< Top edge.
            Width,  ///< Horizontal extent.
            Height; ///< Vertical extent.
    };

    static_assert(sizeof(HUDRectangle) == 0x10);

    /// Drawing callback and frame of one HUD element.
    ///
    /// @note A HUD item, as the items' draw at 0x21260 calls it: its frame, and its own draw. 0xC3520 takes one for a
    ///       list, and gives a component the address of its rectangle rather than its own.
    struct HUDItem
    {
        GPointer<HUDItem> Next;         ///< Item drawn after it.
        GPointer<HUDItem> Previous;     ///< Item drawn before it.
        HUDRectangle Rectangle;         ///< Where it draws.
        Padding<0x40 - 0x18> Unknown18; ///< Unmapped bytes before Bounds.
        GPointer<HUDFrame> Bounds;      ///< Frame the draw callback uses.
        /// Its own draw; its signature is not known yet.
        GPointer<void> Draw;
    };

    static_assert(offsetof(HUDItem, Rectangle) == 0x08 && offsetof(HUDItem, Bounds) == 0x40 && offsetof(HUDItem, Draw) == 0x44);

    /// Where one of the player HUD's anchors sits, X from 0 at the left to 1 at the right.
    struct HUDAnchor
    {
        float X, ///< Horizontal position from the left edge, normalized to the viewport.
            Y;   ///< Vertical position of the reference point.
    };

    /// One of the player HUD's components: the frame it places, and the anchor it places it by, an index into
    /// PlayerHUD::Anchors.
    struct HUDComponent
    {
        GPointer<const void> Methods; ///< Its virtual table: Reticle::Table for the reticle.
        GPointer<HUDFrame> Bounds;    ///< Frame positioned by this component.
        GPointer<HUDComponent> Next;  ///< Following component in the player's list.
        std::uint32_t Modes;          ///< Kinds of mode that show it, one a bit (0x12F83C).
        std::uint32_t Anchor;         ///< Index into PlayerHUD::Anchors.
        std::uint16_t Layer;          ///< First of its own layers in the HUD's list, given at 0x12AB10.
        std::int8_t Player;           ///< Which of the world's players it is for.
        Padding<1> Unknown17;         ///< Unmapped byte to the end of HUDComponent.
    };

    static_assert(offsetof(HUDComponent, Next) == 0x08 && offsetof(HUDComponent, Modes) == 0x0C && offsetof(HUDComponent, Anchor) == 0x10);
    static_assert(offsetof(HUDComponent, Layer) == 0x14 && sizeof(HUDComponent) == 0x18);

    /// The player's reticle: the HUD component drawing the dot at the middle of the screen.
    ///
    /// @note Made with the player's HUD (0x1308FE). Its update (0x139BF0) takes both items as the player first has a
    ///       weapon (0x139C9C), and each frame sizes them around the middle, 8 by 8 pixels (0x2ADC98) by the weapon's
    ///       own scale, and blends from the first to the second by the fraction at +0x2C.
    struct Reticle
    {
        HUDComponent Component; ///< What every component of the HUD starts with.
        /// The rectangles of the items that draw it, null before the player has a weapon.
        std::array<GPointer<const HUDRectangle>, 2> Rectangles;
        Padding<0x30 - 0x20> Unknown20; ///< Unmapped bytes to the end of Reticle.

        /// The virtual table of the reticle, which no other component has.
        FOUNDRY_API static GPointer<const void>::Resolved Table;

        /// Tells its items from the HUD's others.
        ///
        /// @param item An item of the HUD's list.
        /// @return Whether the reticle draws through it.
        bool Draws(const HUDItem& item) const noexcept
        {
            const auto rectangle = GPointer<const HUDRectangle>::Of(&item.Rectangle);
            return Rectangles[0] == rectangle || Rectangles[1] == rectangle;
        }
    };

    static_assert(offsetof(Reticle, Rectangles) == 0x18 && sizeof(Reticle) == 0x30);

    /// Items a HUD's list draws together, in the layers' order (0xDA4E0).
    struct HUDLayer
    {
        static constexpr std::uint32_t Skipped = 1; ///< Bit of Flags that leaves the layer undrawn.

        std::uint32_t Flags;     ///< Skipped or zero. The HUD's setup clears it (0xCFA8B).
        GPointer<void> Pool;     ///< Where its items come from.
        GPointer<HUDItem> First; ///< First item drawn.
        GPointer<HUDFrame> Clip; ///< What its items are clipped to, or null (0x21100).
    };

    static_assert(offsetof(HUDLayer, First) == 0x08 && sizeof(HUDLayer) == 0x10);

    /// A HUD's list of items.
    struct HUDList
    {
        Padding<0x2C> Unknown0;         ///< Unmapped bytes before Layers.
        GPointer<HUDLayer> Layers;      ///< Layers from the bottom up (0xDA4C9).
        Padding<0x60 - 0x30> Unknown30; ///< Unmapped bytes to the end of HUDList.

        /// Draws a HUD's items, the list in ECX.
        FOUNDRY_API static GFunction<void(std::uint32_t)>::Resolved Draw;
    };

    static_assert(offsetof(HUDList, Layers) == 0x2C && sizeof(HUDList) == 0x60);

    struct HealthPanel;
    struct WeaponPanel;

    /// The player's HUD, whose list of items HUDList::Draw draws.
    struct PlayerHUD
    {
        GPointer<HealthPanel> Health;      ///< The bar and medkits at the top left (0x130859).
        GPointer<WeaponPanel> Weapon;      ///< The magazine and reserves at the top right (0x13088D).
        Padding<0x40 - 0x08> Unknown8;     ///< Unmapped bytes before List.
        HUDList List;                      ///< Items submitted to HUDList::Draw.
        GPointer<HUDComponent> Components; ///< First component used to match a frame to its anchor.

        /// Where each anchor its components are placed by sits.
        FOUNDRY_API static GPointer<HUDAnchor>::Resolved Anchors;
        /// The height of a frame placed at the middle anchors.
        FOUNDRY_API static GPointer<float>::Resolved MiddleHeight;

        /// Recovers the player HUD containing a list.
        ///
        /// @param list Guest address of a live PlayerHUD::List.
        /// @return The enclosing HUD in title memory.
        static PlayerHUD* FromList(bjit::guest::Address list) noexcept
        {
            return bjit::guest::ToPointer<PlayerHUD>(list - static_cast<bjit::guest::Address>(offsetof(PlayerHUD, List)));
        }

        /// Draws the health and weapon panels or leaves them out. Their updates run either way, as they also raise the
        /// prompts to reload and fill variables of the front end.
        ///
        /// @param shown Whether the list draws them from now on.
        /// @note The HUD's setup (0x13B9F0) shows them again.
        FOUNDRY_API void SetPanelsShown(bool shown) noexcept;

        /// Tells whether this is a time to show the panels, in play and not through a scope or in a cinematic.
        ///
        /// @return Whether the HUD's mode shows them, whatever SetPanelsShown was given.
        FOUNDRY_API bool ShowsPanels() const noexcept;

        /// Finds the reticle among its components.
        ///
        /// @return The reticle in title memory, or null for a HUD without one.
        const Reticle* GetReticle() const noexcept
        {
            GPointer<HUDComponent> component = Components;
            while (component && component->Methods != Reticle::Table.GetPointer())
            {
                component = component->Next;
            }
            return component.As<const Reticle>().Get();
        }

        /// Reads the normalized reference point for one HUD position.
        ///
        /// @param index Valid index in the resolved Anchors table.
        /// @return A copy of the selected coordinates.
        static HUDAnchor Anchor(std::uint32_t index) noexcept
        {
            return Anchors[index];
        }
    };

    static_assert(offsetof(PlayerHUD, Health) == 0x00 && offsetof(PlayerHUD, Weapon) == 0x04);
    static_assert(offsetof(PlayerHUD, List) == 0x40 && offsetof(PlayerHUD, Components) == 0xA0);

}
