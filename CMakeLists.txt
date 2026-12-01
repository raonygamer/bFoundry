include(FetchContent)
FetchContent_Declare(blackout_bcdec
    URL https://codeload.github.com/iOrange/bcdec/tar.gz/80859ed3b7afb1c527a2a99d70c61457bea72d0c
    URL_HASH SHA256=c54b589fd1db768994c8bb4bbe9dbd658fb9401ce56cb7a1c544cb1ca2c0a033
    SOURCE_SUBDIR header-only)
FetchContent_MakeAvailable(blackout_bcdec)
configure_file("${blackout_bcdec_SOURCE_DIR}/LICENSE" "${CMAKE_CURRENT_BINARY_DIR}/bcdec-LICENSE.txt" COPYONLY)
set(BLACKOUT_TRUETYPE_FONT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts" CACHE PATH "Licensed font inputs for the Blackout Big and Small faces")
set(font_assets)
set(font_root "${CMAKE_CURRENT_BINARY_DIR}/assets")
foreach(name itc-machine-lt-bold eurostile-lt-bold)
    set(font "${BLACKOUT_TRUETYPE_FONT_DIR}/${name}.ttf")
    set(license "${BLACKOUT_TRUETYPE_FONT_DIR}/${name}.license.txt")
    if(EXISTS "${font}" AND EXISTS "${license}")
        foreach(file "${name}.ttf" "${name}.license.txt")
            configure_file("${BLACKOUT_TRUETYPE_FONT_DIR}/${file}" "${font_root}/fonts/${file}" COPYONLY)
            list(APPEND font_assets "fonts/${file}")
        endforeach()
    elseif(EXISTS "${font}")
        message(STATUS "Omitting ${name} from the distributable archive until its redistribution license is supplied")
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
    src/retail/FontAtlas.cpp
    src/retail/FontBinding.cpp
    ASSET_ROOT "${font_root}"
    ASSETS ${font_assets}
    RUNTIME_FILES "${CMAKE_CURRENT_BINARY_DIR}/bcdec-LICENSE.txt")
target_include_directories(blackout-truetype-module SYSTEM PRIVATE "${blackout_bcdec_SOURCE_DIR}")
target_compile_definitions(blackout-truetype-module PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(blackout-truetype-module PRIVATE dwrite d3d12 d3dcompiler user32)
