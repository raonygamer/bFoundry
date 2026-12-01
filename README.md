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

Build the `blackout-truetype` package target with the Blackout host build. Set the CMake cache path `BLACKOUT_TRUETYPE_FONT_DIR` to the directory containing your licensed `itc-machine-lt-bold.ttf` and `eurostile-lt-bold.ttf` files to register the Big and Small faces. For each redistributable face, place its license beside the TTF with the same basename and the suffix `.license.txt`. The package includes the pair under `assets/fonts/`. For personal use, locally installed faces can be placed directly in that directory. The source repository contains no licensed font binaries. Third-party mods can register their own font assets independently.

## Retail text

On the supported US image the module uses the game’s original font objects to recover authored glyph extents, capitals and shared cells. It builds the two font materials from the registered Big and Small outlines. Replacement letters use one original atlas texel of spacing between their visible edges. The game measures, wraps and draws with the same adjusted advances. Word spaces, punctuation, digits and button art retain their authored metrics. Xbox button art and uncovered symbols keep their original pixels. Custom input prompt textures retain their own binding.

Material construction runs on a worker. The game draws the original material until the replacement is ready. The physical game viewport determines raster density. Menus and the in-level HUD retain display resolution when the world renders at a lower resolution. A missing face leaves that family on its original material. The revision-specific binding uses Blackout Symbols. The public font service can also run independently of that binding.

The module uses bcdec to read artwork from the game’s BC2 font atlases. Its license is included in the package.

## License

Blackout project code in this repository is licensed under the GNU General Public License version 3 (GPL-3.0-only). Third-party code and assets retain their respective licenses. [License](LICENSE)
