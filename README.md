# Blackout TrueType

Blackout TrueType provides font registration, text layout, measurement and drawing through the Blackout service `text.fonts.1`. It uses DirectWrite to shape Unicode text and Direct3D 12 to draw cached glyphs at presentation resolution.

## Using the service

Declare a dependency on `blackout-truetype` in your mod manifest and include `<blackout/Fonts.hpp>` and `<blackout/ServiceRef.hpp>`. Acquire the service and attach your module once. Keep the service lease while using it.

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

## Building and font assets

Build the `blackout-truetype` package target with the Blackout host build. Set the CMake cache path `BLACKOUT_TRUETYPE_FONT_DIR` to the directory containing your licensed `itc-machine-lt-bold.ttf` and `eurostile-lt-bold.ttf` files to register the Big and Small faces. The package build includes supplied font files in the local archive. The source repository contains no licensed font binaries. Third-party mods can register their own font assets independently.

The public rendering service is functional. Integration with the original retail font draw path is in progress.
