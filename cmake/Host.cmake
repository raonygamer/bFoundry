foreach(submodule Vulkan-Headers SPIRV-Headers SDL)
    if(NOT EXISTS "${PROJECT_SOURCE_DIR}/vendor/${submodule}/include")
        message(FATAL_ERROR "Missing vendor/${submodule}. Run: git submodule update --init")
    endif()
endforeach()

# SDL3, shared, with the subsystems bFoundry uses: the window and its events, audio, game
# controllers, and the system's file dialogs.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
foreach(subsystem GPU RENDER CAMERA SENSOR POWER TRAY HAPTIC)
    set(SDL_${subsystem} OFF CACHE BOOL "" FORCE)
endforeach()
add_subdirectory(vendor/SDL EXCLUDE_FROM_ALL SYSTEM)

# The runtime owns the platform and the XDK replacements. Other mods link to the
# same library as the loader selected and can use the host's public interfaces.
target_sources(bFoundry PRIVATE
    src/host/InputControl.cpp
    src/host/Options.cpp
    src/host/PresentationControl.cpp
    src/host/Run.cpp
    src/host/SoundControl.cpp
    src/host/apu/ADPCM.cpp
    src/host/apu/Mixer.cpp
    src/host/apu/Placement.cpp
    src/host/apu/Reverb.cpp
    src/host/apu/VoiceFilter.cpp
    src/host/d3d/Device.cpp
    src/host/d3d/Direct3D.cpp
    src/host/d3d/PushBuffer.cpp
    src/host/d3d/VerticalBlank.cpp
    src/host/dsound/Buffers.cpp
    src/host/dsound/DirectSound.cpp
    src/host/dsound/Streams.cpp
    src/host/game/Address.cpp
    src/host/game/Revision.cpp
    src/host/support/ContentHash.cpp
    src/host/nv2a/GPU.cpp
    src/host/nv2a/GPUDraw.cpp
    src/host/nv2a/GPUNative.cpp
    src/host/nv2a/GPUThread.cpp
    src/host/nv2a/IndexBounds.cpp
    src/host/nv2a/Kelvin.cpp
    src/host/support/MemoryWatch.cpp
    src/host/nv2a/MethodDecoder.cpp
    src/host/nv2a/PrimitiveAssembly.cpp
    src/host/nv2a/ShaderCache.cpp
    src/host/nv2a/TextureCache.cpp
    src/host/texture/TextureFormat.cpp
    src/host/texture/Shape.cpp
    src/host/nv2a/VertexCache.cpp
    src/host/platform/AudioInput.cpp
    src/host/platform/AudioOutput.cpp
    src/host/platform/Clipboard.cpp
    src/host/platform/Gamepads.cpp
    src/host/platform/Paths.cpp
    src/host/platform/SDLSession.cpp
    src/host/platform/Window.cpp
    src/host/render/DirectOutput.cpp
    src/host/render/FrameSurface.cpp
    src/host/render/Renderer.cpp
    src/host/render/RendererFactory.cpp
    src/host/render/null/NullRenderer.cpp
    src/host/render/vulkan/Pass.cpp
    src/host/render/vulkan/Presentation.cpp
    src/host/render/vulkan/VulkanDraw.cpp
    src/host/render/vulkan/VulkanLoader.cpp
    src/host/render/vulkan/VulkanPipelines.cpp
    src/host/render/vulkan/VulkanRenderer.cpp
    src/host/render/vulkan/VulkanResources.cpp
    src/host/shader/nv2a/DisplayShaders.cpp
    src/host/shader/nv2a/FragmentShaderTranslator.cpp
    src/host/shader/nv2a/GeneralShaders.cpp
    src/host/shader/nv2a/NativeShaders.cpp
    src/host/shader/nv2a/SurfaceShaders.cpp
    src/host/shader/nv2a/VertexShaderTranslator.cpp
    src/host/shader/spirv/SPIRVBuilder.cpp
    src/host/shader/spirv/ShaderWriter.cpp
    src/host/support/ByteArena.cpp
    src/host/xinput/XInput.cpp

    src/host/platform/${FOUNDRY_PLATFORM}/VulkanLibrary.cpp
    src/host/platform/${BJIT_HOST_ARCHITECTURE}/CPUFeatures.cpp
    src/host/support/${BJIT_HOST_ARCHITECTURE}/ContentHash.cpp
    src/host/nv2a/${BJIT_HOST_ARCHITECTURE}/IndexBounds.cpp
)
if(ANDROID)
    target_sources(bFoundry PRIVATE
        src/host/platform/android/BluetoothTriggers.cpp
        src/host/platform/android/Environment.cpp
        src/host/platform/android/Paths.cpp
        src/host/platform/android/Waydroid.cpp
    )
else()
    target_sources(bFoundry PRIVATE src/host/platform/GamePicker.cpp src/host/platform/${FOUNDRY_PLATFORM}/Paths.cpp)
endif()
target_include_directories(bFoundry SYSTEM PUBLIC vendor/Vulkan-Headers/include vendor/SPIRV-Headers/include)
target_link_libraries(bFoundry PUBLIC SDL3::Headers PRIVATE SDL3::SDL3-shared)
set_target_properties(SDL3-shared PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sdl"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sdl")
if(NOT ANDROID)
    # Keep the SDL ABI with the runtime, including when it supersedes the bundled copy.
    if(WIN32)
        set(sdl_filename "$<TARGET_FILE_NAME:SDL3-shared>")
    else()
        set(sdl_filename "$<TARGET_SONAME_FILE_NAME:SDL3-shared>")
        set_target_properties(bFoundry PROPERTIES BUILD_WITH_INSTALL_RPATH ON INSTALL_RPATH "$ORIGIN")
    endif()
    add_custom_command(TARGET bFoundry POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3-shared>" "$<TARGET_FILE_DIR:bFoundry>/${sdl_filename}"
        VERBATIM)
endif()
if(NOT MSVC)
    # Vulkan structures are filled by name, leaving the rest zero, as they are meant to be.
    set_source_files_properties(src/host/render/vulkan/VulkanDraw.cpp src/host/render/vulkan/VulkanPipelines.cpp src/host/render/vulkan/VulkanRenderer.cpp src/host/render/vulkan/VulkanResources.cpp PROPERTIES COMPILE_OPTIONS -Wno-missing-field-initializers)
endif()
