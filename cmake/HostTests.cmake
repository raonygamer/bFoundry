# One set of native tests in the shared CLI, regardless of the top-level project.
brunner_add_test(foundry-host tests/host/platform/ControllerTouchTest.cpp
    SOURCES
        tests/host/CameraFilterTest.cpp
        tests/host/CameraTest.cpp
        tests/host/ContentHashTest.cpp
        tests/host/CompositionTest.cpp
        tests/host/FilterGraphTest.cpp
        tests/host/FilterStackTest.cpp
        tests/host/FrameGraphTest.cpp
        tests/host/FrustumTest.cpp
        tests/host/TextureShapeTest.cpp
        tests/host/FrameSurfaceTest.cpp
        tests/host/InterfaceBatchTest.cpp
        tests/host/MaterialStateTest.cpp
        tests/host/SceneGlowTest.cpp
        tests/host/SceneScheduleTest.cpp
        tests/host/GroundCoverTest.cpp
        tests/host/MeshCacheTest.cpp
        tests/host/MeshRendererTest.cpp
        tests/host/MixerTest.cpp
        tests/host/PresentationTest.cpp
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
    INCLUDES tests/host
    LIBRARIES bFoundry::SDK SDL3::SDL3-shared
)

set_source_files_properties(tests/host/MeshRendererTest.cpp PROPERTIES
    COMPILE_DEFINITIONS "FOUNDRY_TEST_SHADERS=\"${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders\""
)
