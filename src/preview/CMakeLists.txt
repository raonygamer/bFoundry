set(sources
    Preview.cpp
    level/PreviewScene.cpp
    render/PreviewPasses.cpp
    render/PreviewRenderer.cpp
    render/Resources.cpp
    render/SceneResources.cpp
    render/TextureUpload.cpp
    render/ViewTargets.cpp
    window/PreviewWindow.cpp
    window/SceneLoader.cpp
)
list(TRANSFORM sources PREPEND "${CMAKE_CURRENT_SOURCE_DIR}/")
target_sources(blackout-runtime-module PRIVATE ${sources})
set_source_files_properties(${sources} TARGET_DIRECTORY blackout-runtime-module
    PROPERTIES COMPILE_DEFINITIONS "NOMINMAX;WIN32_LEAN_AND_MEAN")
