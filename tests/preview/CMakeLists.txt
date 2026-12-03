set(source "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
add_executable(blackout-preview-test
    PreviewRenderTest.cpp
    "${source}/preview/level/PreviewScene.cpp"
    "${source}/preview/render/PreviewRenderer.cpp"
    "${source}/preview/render/Resources.cpp"
    "${source}/preview/render/SceneResources.cpp"
    "${source}/preview/render/ViewTargets.cpp"
    "${source}/textures/DiscTexture.cpp"
    "${source}/textures/Image.cpp")
target_include_directories(blackout-preview-test PRIVATE "${source}")
target_include_directories(blackout-preview-test SYSTEM PRIVATE "${blackout_bcdec_SOURCE_DIR}")
target_compile_definitions(blackout-preview-test PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(blackout-preview-test PRIVATE Blackout::SDK d3d12 dxgi d3dcompiler)
