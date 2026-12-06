# Scenes and widgets

A native interface layer for the runtime and for mods. It runs alongside the game's Apt movies and can hide them. Two layers:

- **Scenes** (`foundry::ui::scene`): a stack of full-screen or overlay screens. Each has a lifecycle, per-frame update and draw, and a say in where input goes.
- **Widgets** (`foundry::ui::widgets`): `WidgetScene`, a scene that holds a tree of widgets. Each widget has a transform and attachable components that give it its look and behaviour.

Both layers are public: mods subclass `Scene`, `WidgetScene` and `Component`, and reach the stack as `foundry::runtime().scenes()`.

## Where it runs

Everything runs on the title's thread, once per frame, at the end of the game's frame: once the world, the HUD and the Apt menus are drawn, and before the display. This is 0x20F8BF, right after the scene's finish call at 0x20F8BA.

`ui::FrameEnd` owns the one hook at that site. Its handlers run in the order they were added: first the controls drawn beside the HUD (`interface::ControlSurface`), then the scene stack.

Scenes draw through `interface::GameCanvas`, the game's own 2D drawing, as the runtime's other overlays do. So they draw in the interface pass at the display's resolution, in the game's font.

The stack advances on the frames the game finishes through that call. Where the game runs a loop of its own that never reaches it, such as a blocking load, the scenes wait, and resume on the next finished frame with their delta clamped.

### Drawing cost

A scene does not call the game's drawing directly. `Painter` records rectangles, triangles, lines and text into a `DrawList` that the manager keeps and reuses, so a frame allocates nothing once the list has grown to its size. After every scene has drawn, the manager replays the list in one `GameCanvas` pass: one `begin`, the batched draws, one `end`. This keeps the title thread's share small and fixed: a few thousand vertices into the game's 2D batch, which it flushes as it flushes its own HUD.

The recording is also the boundary between the scenes and what draws them. If the game's 2D drawing becomes the limit, through its batch size, its font, or its lack of clipping and images, the same list can be replayed by a bRunner renderer pass on the render thread instead, without changing the scene API. Only `DrawList`'s replay changes.

Their space is the canvas's: 480 units high and `aspect() * 480` wide (640 on a 4:3 TV, about 853 on a widescreen one). The origin is the top left and y points down. Where the game's 2D drawing is missing (`GameCanvas::available()` is false), scenes still update but draw nothing.

All of the API is for the title's thread. A mod's hooks, its `Start` and its `Stop` already run there.

## Scenes

```cpp
class Scene
{
public:
    virtual ~Scene();

    SceneManager* manager() const noexcept;  // while on the stack
    void close();                            // takes this scene off the stack

    bool modal() const noexcept;       // default true
    bool opaque() const noexcept;      // default false
    bool hidesMenus() const noexcept;  // default false
    bool wantsText() const noexcept;   // default false
    void setModal(bool);
    void setOpaque(bool);
    void setHidesMenus(bool);
    void setWantsText(bool);

protected:
    virtual void enter() {}    // pushed
    virtual void exit() {}     // taken off; destroyed after
    virtual void pause() {}    // another scene went on top of it
    virtual void resume() {}   // it is the top again
    virtual void update(const FrameTime& time, SceneInput& input) {}
    virtual void draw(Painter& painter, const FrameTime& time) {}
};
```

`FrameTime` has `Delta`, the seconds since the last frame (clamped to a tenth of a second), and `Time`, the seconds since the stack started.

What a scene says about itself:

- **modal:** input stops at it. The scenes below get none, and the game gets none either (see "Input" below).
- **opaque:** it covers the whole screen, so the scenes below it are not drawn. They still update, unless a modal scene above has taken the input.
- **hidesMenus:** the game's Apt menus are not drawn while it is on the stack, as the runtime does by skipping `AptDisplay` at 0x121EC1. FMVs and the HUD are not part of that call, so they still show.
- **wantsText:** while the top scene that wants text has no modal scene over it, the window gathers typed characters (`DesktopWindow::setTextEntry`, or `runner::Input::setTextInput` without the controls), the keys press nothing of the controller's but pause, and `SceneInput::text()` gives the characters. A page's scene, which is not modal, can so take typing, as the virtual keyboard does.

### The stack

```cpp
class SceneManager
{
public:
    Scene& push(std::unique_ptr<Scene> scene);
    template <std::derived_from<Scene> T, typename... Args>
    T& push(Args&&... arguments);         // makes and pushes a T
    void pop();                           // takes the top off
    bool remove(const Scene& scene);      // takes that one off, wherever it is
    Scene& replace(std::unique_ptr<Scene> scene);  // pops, then pushes
    void clear();

    Scene* top() const noexcept;
    std::size_t size() const noexcept;
    bool empty() const noexcept;
    float width() const noexcept;         // the canvas's width, aspect() * 480
    bool capturesInput() const noexcept;  // a modal scene is on the stack
    bool hidesMenus() const noexcept;
};
```

The manager owns its scenes. A change takes effect at once, with `enter`, `exit`, `pause` and `resume` called as it happens. A change made during the stack's own frame pass (for example, a scene closing itself in `update`) waits until the pass ends, so the pass never sees the stack change under it.

Each frame:

1. **Input.** Sample it once (below).
2. **Update.** Walk from the top down. Each scene updates with the input that the scenes above have left it. Below a modal scene, every scene still updates with the input fully consumed, so its animations keep running.
3. **Draw.** Walk up from the highest opaque scene (or from the bottom where none is opaque) to the top.

### Mods and hot reload

A scene's code lives in the library of the mod that made it. Mods reach the stack through `runtime().scenes()`, and the frame-end hook through `runtime().frameEnd()`, from mod ABI 11. A mod that is `reloadable` removes its scenes in its `Stop`, as it destroys its `ModSettingsPage`. Its library is closed after `Stop`, and a scene left on the stack would call into code that is gone.

## Input

`SceneInput` is one frame's input, resolved once for the whole stack:

```cpp
enum class MenuAction : std::uint8_t { Up, Down, Left, Right, Confirm, Back, Start, Count };

class SceneInput
{
public:
    bool pressed(MenuAction) const;   // went down this frame, or repeats while held
    bool held(MenuAction) const;

    std::optional<Point> pointer() const;  // in canvas units; none outside the picture
    bool pointerMoved() const;
    bool clicked() const;             // the left button went down
    bool pointerHeld() const;
    std::int32_t wheel() const;       // notches, away from the user positive

    bool keyPressed(input::KeyCode) const;  // DesktopKeys' codes
    bool keyHeld(input::KeyCode) const;
    std::u32string_view text() const;       // typed this frame, while a scene wants text

    bool keyboard() const;            // the keyboard and mouse are what the player uses

    void consume(MenuAction);
    void consumePointer();
    void consumeKeys();               // the keys and the text
    void consumeAll();
};
```

Menu actions come from:
- **the controller in use:** the pad and the left stick for direction, A for Confirm, B and Back for Back, and Start for Start;
- **the keyboard:** the arrow keys, Enter and Space for Confirm, and Escape and Backspace for Back.

A direction repeats while held: after 0.4 s, then every 0.08 s.

What a scene consumes is gone for the scenes below it. A modal scene consumes everything after its update.

While a modal scene is on the stack, it captures the input:
- **The game:** the console's ports read nothing (`input::ControllerPorts` blanks every port the title reads, the keyboard's included), so neither the Apt menus nor the game act on it.
- **The mouse:** the window is in menu mode, so the pointer shows and the view doesn't turn, and the menus' own pointer (`input::MenuPointer`) stands aside.

The capture lasts until the last button that was held is let go. Otherwise the press that closed a scene would reach the game once it was gone.

Tried in game with a controller: directions and Confirm move and select, Start and A do not reach the title screen under a modal scene, and Start reaches it once the scene has closed. The keyboard and the mouse are not tried yet.

## Painter

`Painter` draws through the canvas, in canvas units, through a current transform and opacity:

```cpp
class Painter
{
public:
    float width() const noexcept;
    float height() const noexcept;    // 480

    void rectangle(const Rect&, Colour);
    void outline(const Rect&, Colour, float thickness);
    void line(Point from, Point to, Colour, float thickness);
    void triangle(Point a, Point b, Point c, Colour);
    void texturedTriangle(std::uint32_t texture, const std::array<Point, 3>& corners, const std::array<Point, 3>& uv, Colour);
    void image(std::uint32_t image, const Rect& box, Colour);   // the prompts' artwork
    float measure(std::string_view text, float size, GameFont font = 0) const;
    void text(std::string_view text, Point at, float size, Colour, TextAlign = TextAlign::Left, bool shadow = false, GameFont font = 0);

    const Affine& transform() const noexcept;
    void setTransform(const Affine&);
    float opacity() const noexcept;
    void setOpacity(float);
    Colour tint() const noexcept;
    void setTint(Colour);
};
```

Shapes follow the whole transform, rotation included: a rotated rectangle is drawn as two triangles. Text is placed through the transform and scaled with it, but drawn upright, because the game's text drawing does not rotate.

Every colour is multiplied by the tint, and its alpha by the opacity.

`Colour` is `std::array<float, 4>`, red, green, blue and alpha from 0 to 1, as `GameCanvas` takes it. `rgba(r, g, b, a)` makes one from 0–255 values; `faded(colour, opacity)` and `tinted(colour, tint)` combine them.

One `text` call draws at most 510 UTF-16 code units, the size of the canvas's scratch buffer in title memory. Longer text is cut.

`texturedTriangle` draws a texture the game has made, by the title-memory address of its Direct3D header, as the movies' bitmaps are. `image` draws an image of the prompts' artwork (`PromptAtlas`, 1 plus its index), its ink centred in the box.

Not in this version: clipping, and images of a scene's own. Clipping needs a scissor in the 2D pass; images of its own need texture loading.

## Widgets

`WidgetScene` is a `Scene` that holds a tree of `Widget`s. Each widget has a transform, and components that draw it and give it its behaviour.

```cpp
auto& menu = foundry::runtime().scenes().push<widgets::WidgetScene>();
menu.setHidesMenus(true);
widgets::Widget& panel = menu.root().addChild("panel").place({ 0.5f, 0.5f }, { 360.f, 240.f });
panel.addComponent<widgets::Fill>(scene::rgba(10, 12, 10, 200));
auto& list = panel.addComponent<widgets::StackLayout>();
list.Spacing = 8.f;
for (std::string_view name : { "RESUME", "OPTIONS", "QUIT" })
{
    widgets::Widget& row = panel.addChild(std::string(name)).size({ 320.f, 36.f });
    row.addComponent<widgets::Label>(std::string(name), 24.f);
    row.addComponent<widgets::Selectable>().OnSelect = [&menu](widgets::Widget&) { menu.close(); };
}
```

A `WidgetScene` can be used as it is, as above, or subclassed. It calls `build(root)` once, on its first `enter`, and `step(time, input)` each frame before its widgets update. Its `update` and `draw` are `final`, because it runs its widgets through them.

### Widget

A widget is a node. It is owned by its parent; the scene's root (`root()`) is owned by the scene and always covers the whole canvas.

| Member | Meaning |
|---|---|
| `Position` | Offset from the anchor point, in the parent's units |
| `Size` | Width and height |
| `Anchor` | The point of the parent's rectangle that `Position` starts from, 0 to 1 on each axis. Default top left. |
| `Pivot` | The point of the widget's own rectangle that sits on that position, and that it scales and rotates around. 0 to 1; default top left. |
| `Scale`, `Rotation` | Scale, and rotation in radians |
| `Opacity`, `Tint` | Multiplied down the tree |
| `Visible` | Hidden widgets and their children are not drawn, hit or focused. Their components still update, so a tween can fade one back in. |
| `Order` | Draw order among siblings, lowest first. Equal values keep their insertion order. |

The fields are plain public members. Each frame the scene lays out and transforms the whole tree in one pass, so changing a field needs no call to make it take effect. At a few hundred widgets, that pass costs little.

Building helpers return the widget, so calls chain:
- `place(anchor, size)` sets `Anchor` and `Pivot` to the same point and the size. For example, `place({ 0.5f, 0.5f }, …)` centres the widget.
- `at(position)` sets the position and `size(size)` the size.

Tree and lookup:
- `addChild(name)` makes a child and returns it; `find("a/b")` finds a descendant by path.
- `destroy()` takes the widget and its children away once the scene's update ends.
- `ref()` gives a `WidgetRef`, a weak handle that goes empty once the widget is destroyed. Hold widgets across frames through these.
- `focused()` says whether the scene's focus is on this widget.

### Components

```cpp
class Component
{
public:
    virtual ~Component();
    Widget& widget() const noexcept;
    WidgetScene& scene() const noexcept;
    bool Enabled = true;

protected:
    virtual void attached() {}
    virtual void detached() {}
    virtual void layout() {}   // set the children's positions and sizes
    virtual void update(const scene::FrameTime&, scene::SceneInput&) {}
    virtual void draw(scene::Painter&) {}   // in the widget's own space: (0, 0) to Size
};
```

- `addComponent<T>(arguments...)` makes and attaches a component and returns it.
- `component<T>()` finds the first of a type.
- `removeComponent(component)` detaches it once the update ends.

The scene keeps every component in one flat list, in the order they were attached, and updates them by walking that list rather than the tree. Layout and drawing follow the tree, because their order matters.

Components that come with it:

| Component | What it does |
|---|---|
| `Fill` | Fills the widget's rectangle with `Colour`, or with `FocusedColour` (if set) while the widget has the focus |
| `Outline` | Draws a border of `Thickness`, with the same two colours |
| `Label` | Draws `Text` at `Size`, aligned within the widget (`Align`, centred vertically), in `Colour` or `FocusedColour`, with an optional `Shadow` |
| `Selectable` | Makes the widget focusable and pressable. Has `OnSelect`, `OnFocus` and `OnBlur`. Its explicit neighbours, `Up`, `Down`, `Left` and `Right` (each a `WidgetRef`), override the spatial search |
| `StackLayout` | Lays the visible children out along `Direction` (`Axis::Vertical` or `Horizontal`), with `Spacing` and `Padding`, aligned across the axis by `Align` (`Start`, `Centre`, `End` or `Stretch`). With `Fit`, it also sets the widget's size to its content |
| `Animation` | Plays keyframed tracks, by name (above) |
| `Tween` | Moves the widget's `Target` property to `To` over `Seconds`, along `Curve`, after `Delay`, then calls `OnDone` and removes itself. `widget.animate(property, to, seconds, easing)` makes one |
| `Behaviour` | Runs a function each update: `widget.addComponent<Behaviour>([](Widget&, const FrameTime&, SceneInput&) { … })` |

### Animations

`Animation` (`widgets/Animation.hpp`) plays keyframes on the properties of its widget and of the widgets under it, by path, as a movie's timeline moves its clips. A widget can hold several, found by name (`widget.animation("appear")`).
- `track(path, property, keys)` moves a property; `track(path, apply, keys)` gives the value to a function instead, as a component's own field.
- Each key has its `Time` in seconds, its `Value` and the `Curve` from the key before. Before its first key a track holds that key's value, and after its last that one's.
- `play()` starts from the beginning and sets the first frame at once; `stop()` holds where it is; `seek(seconds)` sets a frame, playing or not. `Speed`, `Loops` and `OnDone` control the rest.

### Templates

A `NodeTemplate` (`widgets/NodeTemplate.hpp`) is a kind of widget tree: `construct(scene)` builds a new one each time, its root with the children, components and animations under it, of which other templates may build parts. The tree is outside the scene until a widget takes it:
- `scene.create(name)` makes a widget that is not in the tree yet, for `construct` to build on.
- `widget.adopt(tree)` makes it a child; `widget.add(template)` constructs and adopts at once, and returns the root.
- A detached tree's components wait to be registered with the scene until it joins, so that they update only once it is in.

The runtime's menus are built of such parts ([native-menus.md](native-menus.md#parts)), which mods may use and subclass.

A widget with `Inline` false is not drawn with its parent's children; whoever owns it draws it with `drawTree(painter)`. `MovieClip::standIn(path, widget)` does so where the movie's clip at that path would be drawn, between the movie's own depths, and places the widget on the clip each frame.

`MovieClip` also:
- plays the clips inside a clip of one frame, as Flash does: the virtual keyboard's keys and cursor are in `Main.Keyboard`, which has one;
- names an unnamed clip by its depth in a path, as `Main.#51`, and finds a clip by the name another movie exports it by (`findImported`, or every copy with `findImports`);
- pins a widget on a clip (`pin`), placed on it each frame but drawn with its own parent;
- tells what a clip's first text field shows (`shownText`), and has its text fields show what a function gives (`setText`), those already made included;
- gives a clip's transform and its bounds as posed now, in the stage's units (`transform`, `bounds`);
- draws a clip moved, and its translucent sheets darkened, over its pose (`adjust`).

### Focus and pointer

The scene holds the focus, on at most one visible `Selectable`.
- **Up, Down, Left and Right** move it to that neighbour if the `Selectable` names one. Otherwise they move it to the nearest selectable widget whose centre lies in that direction, with sideways distance weighted twice as much as distance along the direction.
- **Confirm** runs the focused widget's `OnSelect`.
- **Back** runs the scene's `OnBack` if it has one, and otherwise closes the scene.
- **Default focus:** whenever nothing has the focus, on entry or later (the widgets were built after the push, or the focused one was destroyed or hidden), it goes to the first shown selectable widget in tree order.

With the mouse:
- **Moving the pointer** focuses the top-most selectable widget under it. Hit testing goes through the inverse of each widget's transform, so rotated and scaled widgets are hit where they are drawn.
- **A click** on a widget selects it.

## Standing in for Apt pages

A scene can do what one of the front end's Apt pages does, so that a native screen can replace a page without the game noticing. Three parts, all from mod ABI 12:

- **`ui::PageScripts`** (`runtime().pageScripts()`): what a page's ActionScript does to the game, through the game's own tables ([apt.md](apt.md)).
  - `call(native, { parameters })` calls a native such as `ToggleVibration` or `StartGame`, as a script does with `FEFunctionName`, `FEFunctionParam1` to 3 and `FEFunctionTrigger`. Calls are queued, and the front end runs one each update. The queue belongs to the runtime, so a scene can call and close at once. `registered(native)` says whether a page group has registered a native under that name.
  - `variable(name)` and `setVariable(name, value)` read and write the extern variables the scripts use, such as `FEDifficulty`, `FESFXVolume` or `FETargetPage`. A value is an `int32_t`, a `float` or text, and a write is converted to the variable's type as the game's setter converts it.
  - `page()` is the page shown, by its movie's name; `open(page)` asks for another, as a script does with `FETargetPage` and `FEChangePage`.
- **`widgets::AptScene`**: a `WidgetScene` that is modal and hides the Apt menus, with the page scripts as `scripts()`.
- **`ui::PageScenes`** (`runtime().pageScenes()`): `replace(page, factory)` shows the scene the factory makes each time the front end shows that page, pushed in the front end's update before the page's first frame is drawn. The game is handed the page's sounds as Apt's load hands them, as its natives play them by number. The game's calls of the page's script functions (`AptCallFunction`, as `FmvHasFinished`) go to a `PageScene` shown at the page's level as `PageScene::called`. It is taken off when the front end shows another page or goes. `remove(page)` gives the page back to its movie; a reloadable mod removes its pages in `Stop`.

```cpp
runtime().pageScenes().replace("blacktitlemenu", []
{
    auto menu = std::make_unique<widgets::AptScene>();
    widgets::AptScene& self = *menu;
    widgets::Widget& options = menu->root().addChild("options").place({ 0.5f, 0.5f }, { 320.f, 40.f });
    options.addComponent<widgets::Label>("OPTIONS", 24.f);
    options.addComponent<widgets::Selectable>().OnSelect = [&self](widgets::Widget&)
    {
        self.scripts().open("OptionsMenuXbox");
    };
    return menu;
});
```

The front end loads the empty movie in the page's place ([native-menus.md](native-menus.md#taking-a-movie-over)). Its page groups go by the page's name, so the natives and variables they register are there for the scene. Where the scene closes on its own while the page stays, the level shows nothing until the next page.

Limits:
- The front end exists only outside missions. In a mission, `available()` is false and every call does nothing. The pause, failed and complete screens use other objects.
- A script of the hidden movie that calls a native in the same frame can replace the scene's call. Without input, the movies seldom do.
- Names and text values are at most 31 ASCII characters. Parameters are UTF-8 and cut to 31 bytes at a character's start, as the game decodes them.
- Page names are the movies' own, as the game spells them: `blacktitlemenu` for the title menu, `OptionsMenuXbox`, `PressStart` and so on. [apt-movies.md](apt-movies.md) lists the movies.
- The front end can switch to a page while a film still covers the screen, as the title menu's does under the intro credits. The frame end does not run while that film plays, so the scene neither updates nor draws until it ends.

Tried in game: the title menu replaced by an `AptScene`, `ToggleVibration` called through it and `FEVibration` read back, and `open("OptionsMenuXbox")` taking the scene off and Back bringing it back.

## Not now

Clipping, images, scrolling lists, text entry widgets and building native pages for the whole front end (from the inventory in [apt-movies.md](apt-movies.md), on `PageScenes`) come once the base is used. The base already has what they need: input text, focus, layout and components.
