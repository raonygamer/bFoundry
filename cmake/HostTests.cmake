# One set of native tests in the shared CLI, regardless of the top-level project.
brunner_add_test(foundry-host tests/host/platform/ControllerTouchTest.cpp
    SOURCES
        tests/host/CameraFilterTest.cpp
        tests/host/CameraTest.cpp
        tests/host/ContentHashTest.cpp
        tests/host/CompositionTest.cpp
        tests/host/TextureProviderTest.cpp
        tests/host/TextureShapeTest.cpp
        tests/host/DrawFrameTest.cpp
        tests/host/FrameSurfaceTest.cpp
        tests/host/InterfaceBatchTest.cpp
        tests/host/MaterialStateTest.cpp
        tests/host/SceneGlowTest.cpp
        tests/host/GroundCoverTest.cpp
        tests/host/IndexBoundsTest.cpp
        tests/host/VertexPackingTest.cpp
        tests/host/MethodDecoderTest.cpp
        tests/host/MixerTest.cpp
        tests/host/PresentationTest.cpp
        tests/host/SurfaceConversionTest.cpp
        tests/host/RendererTest.cpp
        tests/host/SceneTest.cpp
        tests/host/SkinningTest.cpp
        tests/host/ContactShadowsTest.cpp
        tests/host/DecalBatchTest.cpp
        tests/host/SkyDomeTest.cpp
        tests/host/SparkTrailsTest.cpp
        tests/host/CasingBatchTest.cpp
        tests/host/MuzzleSpriteTest.cpp
        tests/host/TracerBatchTest.cpp
        tests/host/GlassBatchTest.cpp
        tests/host/ParticleBatchTest.cpp
        tests/host/SPIRVBuilderTest.cpp
        tests/host/SPIRVValidation.cpp
        tests/host/NV2ADrawTest.cpp
        tests/host/GPUThreadTest.cpp
        tests/host/ShaderTranslatorTest.cpp
    INCLUDES tests/host
    LIBRARIES bFoundry::SDK SDL3::SDL3-shared
)

# Generated modules are checked with the SPIR-V validator where one is installed, except in
# builds for another system, which cannot run the build machine's.
if(NOT CMAKE_CROSSCOMPILING)
    find_program(BRUNNER_SPIRV_VAL NAMES spirv-val)
endif()
if(BRUNNER_SPIRV_VAL)
    target_compile_definitions(tests-foundry-host PRIVATE RUNNER_SPIRV_VAL="${BRUNNER_SPIRV_VAL}")
endif()
