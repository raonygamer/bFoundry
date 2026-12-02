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

Runtime loads the optional `assets/fonts/Big.ttf` and `assets/fonts/Small.ttf` from its own directory. Each file is a subset of a source typeface, with its character map selected from the corresponding game bitmap table. A missing or unreadable face leaves its game font on the original bitmap. Place the files under `assets/fonts/` in a Runtime checkout before configuring a local build to include them in its package. Additional TTF and OTF faces can still be registered independently through the public font service.

The US game supplies the glyph cells, glyph codes, bearings, advances and baseline for its two native text materials. The material samples outlines from the loaded TrueType face at the display resolution. Controller symbols, artwork and unmapped glyphs retain the game’s original bitmap pixels. Mods can look up available faces by `blackout::BigFont` and `blackout::SmallFont`.

**Options → Text → Scalable Fonts** switches the game between TrueType and bitmap text live. **AA Strength** sets the sampling width from 0% (hard edges) to 200% (two output pixels) in 25% steps. The default is 100%. **Glyph Spacing** switches between ink-based spacing and the game's authored spacing. It defaults to On. Both controls are disabled when scalable fonts are off and retain their values across launches.
