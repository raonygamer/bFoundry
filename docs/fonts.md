# Fonts

Blackout TrueType provides font registration, text layout, measurement and drawing through the Blackout service `text.fonts.1`. It uses DirectWrite to shape Unicode text and Direct3D 12 to draw cached glyphs at presentation resolution.

## Using the service

Declare a dependency on `blackout-runtime` in your mod manifest and include `<blackout/Fonts.hpp>` and `<blackout/ServiceRef.hpp>`. Acquire the service and attach your module once. Keep the service lease while using it.

```cpp
blackout::ServiceRef<blackout::Fonts> fonts(api, blackout::FontsService);
if (!fonts)
    return false;
auto client = fonts->attach(api);
auto font = fonts->registerAsset(client, "mission", "assets/fonts/mission.ttf");
if (!font)
    return false;

blackout::TextLayoutOptions options;
options.Font = font;
options.Size = 22;
options.Width = 360;
options.Wrap = true;
auto title = fonts->layout(client, "Mission objectives", options);
```

Keep the layout while its text and layout options apply. Call `measure` for advance, baseline, line count and ink bounds. Submit it once per frame where it should appear.

```cpp
blackout::TextPaint paint;
paint.ReferenceWidth = 640;
paint.ReferenceHeight = 480;
paint.X = 32;
paint.Y = 40;
paint.RGBA = 0xffdedede;
fonts->draw(title, paint);
```

A positive reference extent maps logical coordinates into the game viewport, including its letterbox offset. Zero reference dimensions select physical output pixels. The layout transform maps a point to `(XX*x + YX*y + X, XY*x + YY*y + Y)`. The optional axis-aligned clip uses the selected coordinate space. The low byte of the colour is red and the high byte is opacity. Drawing retains the layout until presentation, so a caller can release its handle after submitting. Call `releaseLayout` and `removeFont` when finished. The runtime also retires a module's registrations on unload.

File, package asset and in-memory font registration use the same font library. Asset paths resolve under the registering module's directory. Scoped lookups use `module-id:font-name`. Face and glyph metrics are available independently of drawing.

## Retail fonts

**Options → Interface → Text → Scalable Fonts** reconstructs the two menu faces from the running US game's bitmap atlases. A worker decodes the bitmap, fits glyph outlines and builds a TrueType face. It reuses validated `Big.ttf` and `Small.ttf` files under `data/mods/blackout-runtime/fonts/` on subsequent launches. A changed bitmap, metrics, or reconstruction revision invalidates the corresponding face. Controller symbols and artwork retain their original pixels. Turn the option off to use the original bitmap text.

**AA Strength** controls the edge filter from 0% to 200% in 25% steps. The default is 150%. At 100%, each pixel integrates the outline across one output pixel. At 0%, each pixel samples its center.

**Sharpness Strength** adjusts the contrast of partially covered glyph edges after AA. It ranges from 0% (the default) to 100% in 25% steps. Changes take effect while the menu is open.

**Glyph Spacing** defaults to On and measures the visible edges across the height of each letter to set its side bearings. Turning it off restores the authored spacing.

Mods can look up the selected scalable faces through `blackout::BigFont` and `blackout::SmallFont`. Locally registered TTF and OTF faces remain available through the public font service.
