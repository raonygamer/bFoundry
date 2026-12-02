set(sources
    TrueType.cpp
    settings/TextSettings.cpp
    layout/GlyphPlacement.cpp
    render/GlyphRasterizer.cpp
    render/GlyphAtlas.cpp
    render/TextRenderer.cpp
    render/TextPipeline.cpp
    fonts/FontEngine.cpp
    fonts/FontLibrary.cpp
    layout/FontFallback.cpp
    layout/TextLayout.cpp
    reconstruction/CoverageField.cpp
    reconstruction/EdgeFit.cpp
    reconstruction/GlyphGeometry.cpp
    reconstruction/GlyphRegions.cpp
    reconstruction/PolygonCoverage.cpp
    reconstruction/ContourGeometry.cpp
    reconstruction/PolygonFit.cpp
    reconstruction/RoundedContour.cpp
    reconstruction/RoundedFit.cpp
    reconstruction/BowlFit.cpp
    reconstruction/BorderFit.cpp
    reconstruction/BitmapFace.cpp
    reconstruction/Outline.cpp
    reconstruction/FontTable.cpp
    reconstruction/FontCache.cpp
    reconstruction/ScalableFont.cpp
    retail/GlyphBatch.cpp
    retail/GlyphCurves.cpp
    retail/LetterSpacing.cpp
    retail/FontSource.cpp
    retail/FontAtlas.cpp
    retail/FontBinding.cpp
)
list(TRANSFORM sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
target_sources(blackout-runtime-module PRIVATE ${sources})
set_source_files_properties(${sources} TARGET_DIRECTORY blackout-runtime-module
    PROPERTIES COMPILE_DEFINITIONS "NOMINMAX;WIN32_LEAN_AND_MEAN")
