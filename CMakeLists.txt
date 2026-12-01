set(BLACKOUT_TRUETYPE_FONT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts" CACHE PATH "Licensed font inputs for the Blackout Big and Small faces")
set(fonts)
foreach(name itc-machine-lt-bold.ttf eurostile-lt-bold.ttf)
    if(EXISTS "${BLACKOUT_TRUETYPE_FONT_DIR}/${name}")
        list(APPEND fonts "${BLACKOUT_TRUETYPE_FONT_DIR}/${name}")
    endif()
endforeach()
blackout_add_package(blackout-truetype
    src/Mod.cpp
    src/layout/GlyphPlacement.cpp
    src/render/GlyphRasterizer.cpp
    src/render/GlyphAtlas.cpp
    src/render/TextRenderer.cpp
    src/render/TextPipeline.cpp
    src/fonts/FontEngine.cpp
    src/fonts/FontLibrary.cpp
    src/layout/FontFallback.cpp
    src/layout/TextLayout.cpp
    RUNTIME_FILES ${fonts})
target_compile_definitions(blackout-truetype-module PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(blackout-truetype-module PRIVATE dwrite d3d12 d3dcompiler user32)
