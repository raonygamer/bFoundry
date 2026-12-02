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

## Font assets

Runtime obtains its Big and Small typefaces from the game’s original bitmap atlases. Mods can register additional TTF or OTF faces through the public font service.

## Retail text

**Options → Text → Font Reconstruction** switches the game’s Big and Small text live. Off restores the original bitmap materials and letter spacing together on the next game frame. On uses the prepared reconstructed materials. The preference defaults to On and persists across launches. Mods can use the font service in either mode.

**AA Strength** controls smoothing on the edges of reconstructed letters. At 100% the filter covers one output pixel. Lower values give harder edges, 0% selects a hard edge, and 200% covers two pixels. The control steps by 25%. **Glyph Spacing** switches between the reconstructed ink-based spacing (On by default) and the game’s original spacing. Both settings apply live. Switching reconstruction off dims and locks both controls and preserves their values for the next time it is enabled.

On the supported US image, Runtime reads the two game font objects, their glyph metadata and their BC2 materials. It reconstructs outlines from glyph coverage on a worker and opens the generated faces with DirectWrite. For reconstructed letters, Runtime reads the ink bounds from the generated TrueType face and sets the horizontal bearing and advance to leave one original atlas texel between neighboring letters at every output density. Baselines, texture coordinates, spaces, punctuation and artwork retain their original metrics. Native symbols and controller artwork use the original pixels. An unavailable face or glyph retains its original bitmap.

The reconstruction fits stroke edges and gaps to the coverage of neighboring texels. It tests straight-sided outlines by rasterizing them back onto the source grid and checking the coverage and contour topology. Acute corners can extend past a short bevel when both adjacent strokes and the recorded ink support the intersection. Detached accents and their base letters can be fitted independently. For rounded strokes, the fitter tests tangent curves and short flat terminals against the grayscale source. It also fits symmetric bowls against the inner and outer contours independently. For mixed outlines, adjacent segments can become one straight edge or quadratic curve when the result preserves the measured ink and contour topology.

The game keeps its original draw order, transforms, colors and clipping. DirectWrite supplies the quadratic outlines of the generated faces. The material evaluates their coverage inside each output pixel at the size requested by the draw. The font service uses DirectWrite glyph runs for mod-authored text. After both game font objects load, mods can retrieve the faces with `find(blackout::BigFont)` and `find(blackout::SmallFont)`. A lookup returns zero until its face becomes available.

Runtime generates both TrueType faces in memory from the installed game. Window resizing and menu animation reuse the same outlines. The generated fonts live for the duration of the session.

Runtime includes bcdec and Potrace and ships their licenses with the module.
