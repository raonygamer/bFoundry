# Scenes and nodes

The runtime and mods share a stack of screens and overlays. Each screen owns a tree of nodes with layout, transforms, components and input focus. See [Scene](../include/foundry/ui/scene/Scene.hpp), [SceneManager](../include/foundry/ui/scene/SceneManager.hpp) and [NodeTree](../include/foundry/ui/scene/NodeTree.hpp).

## Help for an option

Give the row a caption key such as `example/detail` and register `example/detail/help` alongside it in the translation catalog. The native option scene shows that text above the prompts while the row has focus. Keep it to three short lines. The space stays fixed as the player moves between rows. Pages without help keep their full list height.

## A dismissible panel

Call `ShowPanel` on the title thread. This example adds a centred panel above the current screen. Confirm and Back close it. The component check makes a misspelled drawing method a compile error.

```cpp
#include <foundry/Runtime.hpp>
#include <foundry/ui/scene/Scene.hpp>
#include <foundry/ui/scene/SceneManager.hpp>

namespace example
{
    using namespace foundry::ui::scene;

    struct PanelFill
    {
        void Draw(Painter& painter, Point size) const
        {
            painter.Rectangle({ 0.f, 0.f, size.X, size.Y }, RGBA(10, 12, 10, 200));
        }
    };

    static_assert(DrawingComponent<PanelFill>);

    class Panel final : public Scene
    {
    public:
        Panel() = default;

    protected:
        void Enter() override
        {
            auto& tree = GetNodes();
            const NodeID panel = tree.Create(tree.GetRoot(), "panel");
            auto& layout = tree.EditLayout(panel);
            layout.Width = Length::Fixed(360.f);
            layout.Height = Length::Fixed(160.f);
            layout.Align = { 0.5f, 0.5f };
            tree.Add<PanelFill>(panel);
        }

        void Update(const FrameTime&, SceneInput& input) override
        {
            if (input.Pressed(MenuAction::Confirm) || input.Pressed(MenuAction::Back))
            {
                input.ConsumeAll();
                Close();
            }
        }
    };

    void ShowPanel()
    {
        foundry::GetRuntime().GetScenes().Push<Panel>();
    }
}
```

## Where it runs

Everything runs on the title's thread, once per frame, at the end of the game's frame: once the world, the HUD and the Apt menus are drawn, and before the display. This is 0x20F8BF, right after the scene's finish call at 0x20F8BA.

`ui::FrameEnd` owns the one hook at that site. Its handlers run by layer (`FrameEnd::Layer`), then in the order they were added: on `Frame`, first the controls visibility check, then the scene stack; on `Overlay`, over everything, the frame counter (`interface::FrameCounter`).

**Interface → Control Hints** shows mapped actions beside the player HUD by default. `interface::ControlSurface` puts a passive `ui::screens::ControlOverlay` on the overlay layer during play and removes it for menus or a hidden HUD. The scene retains the action labels, button artwork and rails across frames. Changing input devices, bindings or language refreshes the nodes. Trigger travel, resistance and actuation follow the live input sample.

Scenes draw through `interface::GameCanvas`, the game's own 2D drawing, as the runtime's other overlays do. So they draw in the interface pass at the display's resolution, in the game's fonts. Text in a font of the runtime's own (`text::NativeFont`, such as `Features::GetDeveloperFont()`, JetBrains Mono) is drawn natively instead: the canvas batches its glyphs and hands them to bRunner's `Presentation::DrawNative`, which draws them through bRunner's renderer into the same pass, after the game's draws before them and before those after them, so the layering holds. The canvas draws the native batch before each of the game's draws, before each clip changes, and as its pass ends, and flushes the game's batch as a native batch starts. Clips cut native text by a scissor, as their depth mask cuts the game's draws. Native glyphs are rasterized by FreeType at the pixel size they show at on the interface target, on whole pixels, into one image that grows from 512 to 2048 texels, white with the coverage in alpha; the font measures by its glyphs' advances, so its layout does not depend on the resolution.

The stack advances on the frames the game finishes through that call. Where the game runs a loop of its own that never reaches it, such as a blocking load, the scenes wait, and resume on the next finished frame with their delta clamped.

### Drawing cost

A scene records its drawing commands. `Painter` records rectangles, triangles, lines and text into a `DrawList` that the manager keeps and reuses, so a frame allocates nothing once the list has grown to its size. After every scene has drawn, the manager replays the list in one `GameCanvas` pass: one `Begin`, the batched draws, one `End`. This keeps the title thread's share small and fixed: a few thousand vertices into the game's 2D batch, which it flushes as it flushes its own HUD.

The recording is also the boundary between the scenes and what draws them. If the game's 2D drawing becomes the limit, through its batch size, its font, or its lack of clipping and images, the same list can be replayed by a bRunner renderer pass on the render thread instead, without changing the scene API. Only `DrawList`'s replay changes.

The painter's space is the game canvas's: 480 units high and `GetAspect() * 480` wide (640 on a 4:3 TV, about 853 on a widescreen one). The origin is the top left and y points down. A scene's nodes are laid out in the units of its canvas instead, which a canvas scaler sets (see "Canvas"). Where the game's 2D drawing is missing (`GameCanvas::IsAvailable()` is false), scenes still update but draw nothing.

All of the API is for the title's thread. A mod's hooks, its `Start` and its `Stop` already run there.

## Scenes

Subclass `Scene`. Override `Enter` and `Exit` for stack membership, `Pause` and `Resume` when another scene takes or returns the top of the layer, and `Update` for frame logic. The manager calls `Draw(Painter&, const FrameTime&)` after the node tree. Use `GetManager()` while attached and `Close()` to request removal.

`FrameTime` has `Delta`, the seconds since the last frame (clamped to a tenth of a second), and `Time`, the seconds since the stack started.

What a scene says about itself:

- `IsModal()` stops input at this scene. The scenes below get none, and the game gets none either (see "Input" below).
- `IsOpaque()` means the scene covers the whole screen, so the scenes below it are not drawn. They still update. A modal scene above consumes their input.
- `HidesMenus()` suppresses the game’s Apt menus while it is on the stack, as the runtime does by skipping `AptDisplay` at 0x121EC1. FMVs and the HUD are not part of that call, so they still show.
- `IsInteractive()` controls whether the scene receives input. A non-interactive scene updates with empty input and preserves its focus. The default is true.
- `GetLayer()` returns `SceneLayer::HUD`, `SceneLayer::Screen` or `SceneLayer::Overlay`, from the bottom up. A push goes to the top of its layer. A menu page opened while the [debug overlay](debug-overlay.md) is active stays underneath it.
- `WantsText()` requests text input. While the top scene that wants text has no modal scene over it, the window gathers typed characters (`DesktopWindow::SetTextEntry`, or `runner::Input::SetTextInput` without the controls), the keys press nothing of the controller's but pause, and `SceneInput::GetText()` gives the characters. A page's scene, which is not modal, can so take typing, as the virtual keyboard does.

### The stack

Use `foundry::GetRuntime().GetScenes()` on the title thread. `Push<T>(...)` constructs a scene and returns a reference. `Push` and `Replace` also take a `std::unique_ptr<Scene>`. Use `GetTop()`, `Contains`, `GetSize()` and `IsEmpty()` to inspect the stack, `Pop()` to remove the top, `Remove(scene)` to remove a specific scene, and `Clear()` to remove everything. A mod should remove only the scenes it owns.

The manager owns its scenes. A change takes effect at once, with `Enter`, `Exit`, `Pause` and `Resume` called as it happens. A change made during the stack's own frame pass (for example, a scene closing itself in `Update`) waits until the pass ends, so the pass never sees the stack change under it.

Each frame:

1. **Input.** Sample it once (below).
2. **Update.** Walk from the top down. Each scene updates with the input that the scenes above have left it. Below a modal scene, every scene still updates with the input fully consumed, so its animations keep running.
3. **Draw.** Walk up from the highest opaque scene (or from the bottom where none is opaque) to the top.

### Mods and hot reload

A scene's code lives in the library of the mod that made it. Mods reach the stack through `foundry::GetRuntime().GetScenes()`, and the frame-end hook through `foundry::GetRuntime().GetFrameEnd()`, through the runtime API. A mod that is `reloadable` removes its scenes in its `Stop`, as it destroys its `ModSettingsPage`. Its library is closed after `Stop`, and a scene left on the stack would call into code that is gone.

## Input

[SceneInput](../include/foundry/ui/scene/SceneInput.hpp) holds the frame’s input. Query `Pressed(action)` for an initial press or direction repeat and `Held(action)` for continuous input. Use `Consume(action)` to remove both states before the next scene runs.

- `GetPointer()` returns canvas coordinates or an empty optional outside the picture. `IsPointerMoved()`, `IsClicked()`, `IsPointerHeld()` and `GetWheel()` report motion, a new left click, button state and signed wheel steps. Use `ConsumePointer()` to claim these together.
- `IsKeyPressed(key)` and `IsKeyHeld(key)` take USB HID usages. `GetText()` returns a UTF-32 view valid for this frame. `ConsumeKeys()` consumes keys and text.
- `IsKeyboard()` reports keyboard and mouse use. `ConsumeAll()` clears all input for the next scene.

Menu actions come from:
- **the controller in use:** the pad and the left stick for direction, A for Confirm, B and Back for Back, and Start for Start;
- **the keyboard:** the arrow keys, Enter and Space for Confirm, and Escape and Backspace for Back.

A direction repeats while held: after 0.4 s, then every 0.08 s.

What a scene consumes is gone for the scenes below it. A modal scene consumes everything after its update.

While a modal scene is on the stack, it captures the input:
- **The game:** the console's ports read nothing (`input::ControllerPorts` blanks every port the title reads, the keyboard's included), so neither the Apt menus nor the game act on it.
- **The mouse:** the window is in menu mode, so the pointer shows and the view doesn't turn, and the menus' own pointer (`input::MenuPointer`) stands aside.

The capture lasts until the last button that was held is let go. Otherwise the press that closed a scene would reach the game once it was gone.

## Painter

[Painter](../include/foundry/ui/scene/Painter.hpp) records in canvas units. `GetWidth()` and `GetHeight()` give the extent. Draw shapes with `Rectangle`, `Outline`, `Line` and `Triangle`. Use `TexturedTriangle` for title textures, `Image` for artwork and `Glyph` for a button prompt. Use `Measure` with the same size and font as `Text`. `Capitals` gives the vertical band for centring text and controls.

Save and restore the current transform, opacity and tint when changing them. Each has a getter and setter, for example `GetTransform()` and `SetTransform(matrix)`. Colour transforms apply to subsequent drawing.

`TextFont` is a font of the game's, by the title-memory address of its `black::Font` (0, the default, for the one the game's 2D drawing has; a `GameFont` converts to it), or a `text::NativeFont` of the runtime's, which is drawn natively.

`Colour` is `std::array<float, 4>`, red, green, blue and alpha from 0 to 1, as `GameCanvas` takes it. `RGBA(r, g, b, a)` makes one from 0–255 values; `Faded(colour, opacity)` and `Tinted(colour, tint)` combine them.

One `Text` call draws at most 510 UTF-16 code units, the size of the canvas's scratch buffer in title memory. Longer text is cut.

`Fill` draws a `Path`: one or more closed outlines, one inside another being a hole. `Ellipse`, `Rounded` and `Stroke` make outlines of curves, soft corners and lines. The path keeps its triangles, and each drawing adds an edge that fades over one pixel after the transform, so a figure stays sharp at every resolution without a texture. A path made with a feather fades in over that distance instead, for glows and soft shadows. Make a path once and share it.

`TexturedTriangle` draws a texture the game has made, by the title-memory address of its Direct3D header, as the movies' bitmaps are. `Image` draws an image of the prompts' artwork (`PromptAtlas`, 1 plus its index), its ink centred in the box.

`PushClip` cuts what is drawn after it to a rectangle, through the transform, within the clips pushed before it, until `PopClip`; a rotated transform clips to the box around the rectangle. The canvas clips as Apt's masks do (`0xDA3A0`). It sets the 2D drawing's depth under the whole viewport to Apt's cleared depth, then draws the clips' part in common at Apt's first mask depth, with colour writes off (render states ZFUNC ALWAYS, ZWRITEENABLE, COLORWRITEENABLE 0, through the game's render state cache, and the batch's depth, `Batch2D::Depth`). What follows is drawn with ZFUNC LESSEQUAL, and so only where the mask was drawn. Each push and pop draws the part in common again; the last pop, or the pass's end, gives the render states and depth back as the pass found them.

Not in this version: images of a scene's own, which need texture loading.

## Nodes

Each scene owns its `NodeTree`. Access it with `GetNodes()`. The panel example creates a child under the root and attaches a drawing component. Keep the returned `NodeID` if later frames need to change the panel.

### Handles

A `NodeID` is an index and a generation. Destroying a node raises its index's generation, so a handle kept past it is no longer `IsAlive`, and is never taken for the node made in its place. Hold nodes across frames by their handles.

- `Create(parent, name)` makes a node as the parent's last child; `Destroy(node)` destroys it, its children and their components. The root (`GetRoot()`) covers the canvas and is never destroyed.
- `MoveBefore(node, sibling)` and `MoveAfter(node, sibling)` move a node among its siblings, which changes where it is laid out (in a `Stack`) and drawn; they refuse nodes that are not siblings.
- `Parent`, `FirstChild` and `NextSibling` walk the tree; `Find(from, "a/b")` finds a descendant by its names.

### Layout

Each node has a `Layout`: how it takes its slot from its parent.

| Field | Meaning |
|---|---|
| `Width`, `Height` | A `Length`: `Fixed(units)`, `Fill()` (what its parent has left for it, the default), `Fit()` (what its content measures) or `Fraction(share)` of its parent's content |
| `Minimum`, `Maximum` | Bounds on its size |
| `Margin` | Around its slot, within what its parent has for it |
| `Padding` | Inside its slot, around its children |
| `Align` | Where its slot sits in what its parent has for it, 0 to 1 on each axis |
| `Absolute` | Out of its parent's arrangement: a `Stack` leaves it out and places it over its content as a node without an arranging component would, and the parent does not measure it |

A node's content is its children's, or, with none, the size its components set (`SetContentSize`), as a text's or an image's. Without an arranging component, a node's children overlay each other, each placed by its own `Align`.

Layout runs only where something changed. `EditLayout` marks the node and the nodes above it; `Update` measures the marked nodes bottom-up, then arranges top-down, and a child is placed again only where its slot moved, and laid out again only where its size changed. A node's `Slot` is in its parent's units, from the parent slot's origin.

### Transform

Each node has a `Transform`, which moves it from its slot without laying anything out: `Translation`, `Scale` and `Rotation` around its `Pivot` (0 to 1 of its slot), `Opacity`, `Colour`, `Clip`, `Layer` and `Visible`. `Layer` orders a node's drawing among its siblings', its children with it: lower layers first, the tree's order within one, its place in the tree, and so its layout, unchanged. Siblings all on layer 0 draw in the tree's order without sorting. `Clip`, where set, cuts what the node and its children draw to a rectangle in its own units, from its slot's origin, within its parents' clips; where it is empty, neither is drawn. `Colour` is a colour transform, as Flash's: red, green and blue each by `Multiply`, plus `Add`; alpha is the opacity's. Children inherit it, opacity multiplying down and a parent's colour transform applying after its children's. A hidden node and its children are still laid out but not drawn. `EditTransform` marks the node; `Update` transforms the marked nodes and their children again. `World`, `Opacity`, `GetColourTransform` and `IsShown` give each node's as last transformed.

### Components

A component is any type, attached to a node with `Add<T>(node, arguments...)`, read with `GetComponent<T>`, changed with `Edit<T>` and taken off with `Remove<T>`. Each type is kept in one dense array (`GetComponents<T>()`), so code that runs over every component of a type walks one array.

Components expose operations through C++ concepts. A missing operation may silently opt a component out of a pass. Use a `static_assert` for each capability your component needs.

| Concept | Contract |
|---|---|
| `DrawingComponent<T>` | `void Draw(Painter&, Point) const` paints the node in local units. |
| `SizingComponent<T>` | A drawing component with `Point ContentSize(const NodeTree&) const` supplies the intrinsic size. |
| `ArrangingComponent<T>` | `Point Measure(const NodeTree&, NodeID) const` measures children and `void Arrange(NodeTree&, NodeID, Rect) const` positions them inside the content rectangle. |
| `SurfaceComponent<T>` | An arranger declaring `static constexpr bool FollowsSurface = true` requests layout again when display pixels or UI scale change. |

A node has at most one drawing component and one arranging component. `Edit` of a drawing component marks the drawing changed, of one that sizes its node or arranges its children the layout too. An arranger measures from its children's `Measured` sizes and gives each child its slot with `Place`, or with `Overlay` as a node without one does.

Mods add components of their own the same way: any type, `tree.Add<MyGlow>(node)`. The type's array and its code are then in the mod's library, so a mod whose library unloads, as a reloadable one does, calls `RemoveAll<T>()` in its `Stop` for each of its own types on a tree that outlives it.

Those that come with the runtime, in `include/foundry/ui/scene/components/`:

| Component | What it does |
|---|---|
| `Stack` | Lays its node's children out one after another, `Direction` vertical or horizontal, `Spacing` apart. Along it, each takes its fixed length, what it measures, its fraction of the stack's, or, where it fills, a share of what is left by its `Value` as a weight (1 where 0); where nothing fills, `Justify` places them together from the start (0) to the end (1). Across, each takes its slot by its own layout. It measures its children, so a stack can fit them |
| `ButtonSelector` | The front end's selector, as the movies' ButtonSelector draws it: a translucent `Box`, `BoxWidth` wide (where unset, the slot's), `BoxLeft` from the slot's left (where unset, centred) and as high as the slot, a bar at each end and a line running out from each to the slot's edge (the movie's run a little past their length as they open; these stop at the edge), in `Lines`, `BarWidth` and `LineThickness` thick; the bars stand as high as the box. `Frame` is how far its opening has played, 0 (nothing) to 9 (open), drawn between frames where it falls between them. `Movie` is whose keys it opens by: PRESS START's own clip, or the menus' (`Clip::Menu`), whose lines open each its own way, shown from frame 2, faint, as the game's pages show it (its frame 1, both lines whole and opaque, never shows) and whose `Scan`, 0 to 10, flashes a white box over the open box as the focus moves. Its keys are the movie's, taken as parts of the open selector, so any slot, larger or smaller, opens as the movie's does; the bars and lines keep their thickness |
| `Fill` | Fills its node's slot with `Tint` |
| `Shape` | A filled [Path](../include/foundry/ui/scene/Path.hpp) in `Tint`, with smooth edges at any size and angle. In node units from the slot's origin, or `Natural` to stretch it to the slot. Its node fits its `Natural` size, or the figure's own. Share one figure between nodes, as it is split into triangles when made |
| `RulerTicks` | A ruler's ticks down the slot: a `Long` one every `Spacing` and a `Short` one between, `Thickness` thick, from the slot's left edge or, `Leftward`, its right; `Offset` moves them down, by its remainder in `Spacing`, as a scrolling ruler's |
| `Text` | UTF-8 `Value`, `Size` high in its node's units, in `Tint` and `Font`, with an optional `Shadow`, placed in the slot by `Align`. Its node fits the text as measured in its font, measured again as it is edited and once the game has its font. One line, unless `WrapWidth` is set: then it wraps as the game lays out a movie's field, breaking at line feeds and between words, lines `Size` apart, each placed across the width by `Align.X`, and the lines whose top falls below `MaxHeight` are not drawn. With `Capitals`, one line whose node is as high as the font's capitals (its H, `CapitalBand`), which fill it, so that layout aligns by them, as beside a glyph centred on them |
| `Selectable` | Makes its node one the focus can be on, while shown and `Enabled`. `OnSelect` runs as Confirm or a click selects it, `OnFocus` and `OnBlur` as the focus takes and leaves it. `Up`, `Down`, `Left` and `Right` name the node the focus moves to that way, in place of the nearest. It draws nothing: what shows the focus is the scene's |
| `ButtonGlyph` | A button's glyph as the device in use shows it: the controller's own button (`Button`, by the console's controller's order), or `Key`'s, as `K:ENTER`, while the keyboard is used, its ink in a box of its `Natural` size centred in the slot. The manager resolves it through its `ButtonGlyphs` (the runtime's `MenuLegends`), and records the scenes again as the device in use changes, so it follows the device without its scene doing anything. Its node fits its `Natural` size |
| `Image` | Part (`UV`) of a texture the game has made, by its Direct3D header's address, or one of the prompts' artwork's images. `Stretch`ed over the slot, or at its `Natural` size's shape, `Contain`ed or, for a texture, `Cover`ing it around `Align`. Its node fits its `Natural` size |

### Animation

An `AnimationClip` is keyed tracks, plain data shared by everything that plays it: each track moves one field of a node's `Transform` (translation, scale, rotation, opacity, visibility, or its colour transform's multiply or add, on red, green and blue alike or on one) on the animation's own node or one under it by its names, through keys of a time, a value and the curve from the key before (linear, step, ease in, out or both). Rotation keys are interpolated as numbers, so a clip keeps them within half a turn of each other to turn the short way.

`Animation` is the component that plays one: its clip, its time (below 0, how long it waits to start), speed, whether it plays, whether it stops or loops at the end, and `Stretch`, which multiplies its translation tracks per axis, so that a clip made for one shape of space plays in another. `Animate(tree, seconds)` runs over the tree's animations after each scene's update, in real time, so motion is interpolated at the display's rate, and writes a node's transform only where a value changed: it transforms the tree again and lays nothing out.

### Blueprints

A `NodeBlueprint` is a kind of node: `Construct(tree, parent)` builds the node, its children and their components whole each time, as parent's last child, and gives its node. Blueprints build parts of each other, and a mod restyles a part by constructing its own in its place.

| Blueprint | Builds |
|---|---|
| `ButtonPromptBlueprint` | A footer's prompt: a `ButtonGlyph` centred in its `Slot`, then its label, a `Text` in its `label` child, `Gap` after the slot, its capitals centred on the glyph (`Capitals`), as the front end's footers had them: a 20 slot, 4 before the label, in a horizontal `Stack` that fits them. `select`, `confirm` and `Back` make the pad's up and down (or UP+DOWN), confirm (ENTER) and back (ESCAPE). A page lines prompts up in a stack of its own, and sets their labels |
| `RulerBlueprint` | A ruler of the front end's, which frame its pages at the sides, as its movie draws it, by `Type` (`RulerType`): `Line` ("ruler_ line 2", on the right) or `RollingBar` ("Rolling number& bar", on the left), or `PlainBar` (Core's "Ruler_Line1", the Rolling number& bar without its squares), each with its own pieces and tick scroll, keyed by frame, drawn between frames and looped. Its node is the movie's origin for it, which the page moves; its curtain, 1000 by 600, hangs out from it on its side. `Standing` mirrors it to the other side; `GetCurtainEdge()` gives where the curtain starts across, `GetRail()` its rail (its bar) and `GetRailEdge()` the rail's edge that faces the page, which a page lays it out by; `GetRailBack()` is the rail's edge on its curtain's side, `ContentInset` how far in from it what it frames on its curtain stands, and `GetContentEdge()` where that starts |

### Drawing

A scene's nodes are drawn once and kept. Each frame the manager calls the tree's `Update` with the canvas's size; only where that reports a change does it record the tree again into the scene's own `DrawList`, through each shown node's drawing component, with the node's world transform and opacity. It then appends that list to the frame's, and the scene's `Draw` adds what it draws each frame on top. A scene whose nodes do not change costs a copy of its list.

## Canvas

A `CanvasScaler` on a node starts a canvas: the node's children are laid out and drawn in canvas units, of which the node's slot holds a number that the scaler's mode sets. Each scene's root has one, MatchHeight at 1080 lines, so a scene's nodes are laid out as on a 1080p screen, whatever the window's size: a node 1920 by 1080 covers a 16:9 picture. A scene changes it through `GetNodes().Edit<CanvasScaler>(GetNodes().GetRoot())`, and any node can hold one to start a canvas of its own.

| Mode | The canvas |
|---|---|
| `MatchHeight` | `Reference`'s height (1080), its width following the slot's shape. Narrower than `MinimumAspect` (4:3), as wide as 1080 lines at 4:3 (1440), its height following |
| `MatchWidth` | `Reference`'s width (1920), its height following |
| `Expand` | `Reference` at least, grown across or down to the slot's shape: 2520 by 1080 on 21:9, 1920 by 1440 on 4:3 |
| `Fixed` | `Reference` exactly, centred in the slot and fitted to it, letterboxed; UI SCALE leaves it as it is |
| `Pixels` | One unit a pixel of the display |
| `Bounded` | One parent unit at 100%, multiplied by UI SCALE up to the largest scale that fits `Reference` on both axes. Children can use all remaining space in the slot. Use inside a frame with display-relative units to scale its contents independently. |
| `FitContent` | Like `Bounded`, with a minimum canvas large enough to fit each measured child and its margins. Use for a non-scrolling stack that must keep its footer visible. Absolute children do not contribute. |

The scaler does it through the tree's content spaces: a node's `ContentSpace` is its children's units, their origin in its own and how many of its units one of theirs is, which it never lets change its own slot. The canvas's size is the root's children's units across its slot.

A tree is updated with its `Surface`: its root's size in the painter's units, how many of the display's pixels one of those units is, and UI SCALE. The manager's (`SceneManager::GetSurface`) is the game canvas, the picture's height in the window over 480, as the picture is fitted to the window at the display's shape, and UI SCALE. `UnitPixels(node)` gives how many pixels one of a node's units is, for what draws text and images at the display's resolution. A window resized at the same shape changes the pixels alone, which lays nothing out; only scalers in `Pixels` mode, and components that declare `FollowsSurface`, are laid out again when the pixels or UI SCALE change.

A canvas scaler's `FollowsUIScale` says whether UI SCALE grows or shrinks its units. A canvas that fills a parent canvas has it on to follow UI SCALE and off to keep its units the display's size, as the loading screen's bullets do; one of a size of its own already follows its parent's units, and has it off.

**UI SCALE**, on DISPLAY beside RENDER SCALE, from 50% to 125% and 100% by default, shrinks or grows canvas units: at 80%, a canvas 1080 lines high is 1350 high, so that everything on it is smaller and more fits. It lays the canvases out again; it is never a scale of the drawing. Kept as `ui_percent` in the runtime's settings, and fed to the manager (`SceneManager::SetUIScale`).

## Focus and pointer

[HitTest](../include/foundry/ui/scene/Navigation.hpp) checks a canvas point against a live node's arranged slot, its transforms and every enclosing clip. It skips hidden and fully transparent targets. Use it for custom controls that manage their own selection. A front-end [PageScene](../include/foundry/ui/PageScene.hpp) can call SamplePointer in Update and TakePointer in FrontEndUpdate to handle each gesture once alongside game commands. Overlays receive input first. The original movie pointer defers to the native page while it is shown, except when BLACK is listening for the initial Start press.

The scene holds the focus, on at most one node with a `Selectable`: `GetFocused()`, and `Focus(node)`, which runs the one it leaves's `OnBlur` and the one it takes's `OnFocus`. After each scene's update, on what input it left for the scenes below (so that a scene's update can take a direction or Confirm for itself first), the stack lays the scene's tree out where it changed and moves the focus:

- **Back** goes to the scene's `Back()`, and is taken where it returns true; a scene returns false unless it overrides it.
- **Default focus.** Wherever nothing has the focus, on entry or later (the nodes were made after the push, or the one focused was destroyed, hidden or disabled), it goes to the first node that takes it in tree order.
- **Moving the pointer** focuses the top-most node that takes the focus under it, the one drawn last. A node is hit where it is drawn, through the inverse of its transform to the canvas, rotated and scaled ones too, and only within its own clip and those above it, so a row scrolled out of its view takes no clicks. Over one, the pointer is taken; over none, it is left for the scenes below.
- **A click** on one focuses and selects it.
- **Up, Down, Left and Right** move the focus to the node the focused one's `Selectable` names that way, or else to the nearest that takes it whose centre lies that way, a step sideways counting twice a step along. They are taken while a node has the focus, whether it moves or not.
- **Confirm** selects the focused node.

A scene with no `Selectable` takes nothing of this. The functions run on the title's thread, within the stack's frame, and may change the tree, the focus or the stack.

## Screens

The runtime's own screens stand in for the front end's movies, in `src/ui/screens/`:

- **Loading screen** (`LoadingScene`). In place of `loading_screen` in the loading screen's level (`_level5`), through the front end's page registry ([front-end-pages.md](front-end-pages.md)), which takes the scene off as the game loads another movie there, as the end of a change of the game's state does. Its bullets fly as the movie's: eight, each looping one of the movie's four 35-frame flights from its own frame, its glint in and out over it, the flights' keys and the bullet and glint images the movie's, from its texture page in Loading.bin. They are laid out on the movie's 480 lines, its 4:3 stage centred: the flights run past the stage's sides, as the movie's do, so on a 16:9 display they cross it from edge to edge as the movie's did there, unstretched; UI SCALE leaves them as they are. Under them, LOADING, the line and the squares are one group on the movie's 480 lines again, which UI SCALE sizes, placed as on the movie's stage: centred across, as far down. LOADING is the game's `FE_LOADING` string in the language shown, in the game's first font, as the movie's `$FE_LOADING` field in the original heading font, and pulses to half and back over 40 frames; the line is the movie's 530.2 by 2; the four squares, a horizontal `Stack`, light one after another two frames apart and dim through the movie's trail, over a 25-frame run. Each is drawn at Apt's half intensity, as the bullets are. Where the texture is not loaded, the movie shows as before.
- **PRESS START** (`PressStartScene`). Its behaviour, the logo, PRESS START and the legal text, so far; see [front-end-pages.md](front-end-pages.md).
- **Menu pages** (`MenuPageScene`): the rulers, the page, its heading, rows, selector and prompts, which the title menu (`TitleMenuScene`), the options (`OptionsMenuScene`) and the confirmation (`ConfirmScene`) are built on; see [front-end-pages.md](front-end-pages.md).
- **Debug overlay** (F7 with `--cheats`) shows the front end's films and pages, in the developer font; see [debug-overlay.md](debug-overlay.md).
