# Tools run on the build host even when the runtime targets Android.
find_program(FOUNDRY_GLSLANG NAMES glslangValidator glslang HINTS "$ENV{VULKAN_SDK}/Bin" NO_CMAKE_FIND_ROOT_PATH REQUIRED)
find_program(FOUNDRY_SPIRV_VAL spirv-val HINTS "$ENV{VULKAN_SDK}/Bin" NO_CMAKE_FIND_ROOT_PATH REQUIRED)

set(FOUNDRY_SHADER_DIR "${FOUNDRY_PACKAGE_DIR}/assets/shaders")
set(shader_source "${PROJECT_SOURCE_DIR}/assets/shaders")
if(FOUNDRY_SHADER_DIR STREQUAL shader_source)
    message(FATAL_ERROR "The runtime package must be separate from the source directory")
endif()
file(GLOB shader_sources CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${shader_source}/*.vert" "${shader_source}/*.frag" "${shader_source}/*.comp" "${shader_source}/*.spv")
if(NOT shader_sources)
    message(FATAL_ERROR "Missing GLSL sources in ${shader_source}")
endif()
set(shader_modules)
foreach(source IN LISTS shader_sources)
    cmake_path(GET source STEM LAST_ONLY name)
    get_filename_component(stage "${source}" LAST_EXT)
    if(stage STREQUAL ".spv")
        message(FATAL_ERROR "Compiled shader in the GLSL source directory: ${source}")
    endif()
    # A change to the velocity guard can add or remove an output.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(STRINGS "${source}" velocity REGEX "^#ifdef FOUNDRY_VELOCITY" LIMIT_COUNT 1)
    set(variants base)
    if(velocity)
        list(APPEND variants velocity)
    endif()
    foreach(variant IN LISTS variants)
        set(module "${name}${stage}.spv")
        set(defines)
        if(variant STREQUAL "velocity")
            set(module "${name}Velocity${stage}.spv")
            set(defines -DFOUNDRY_VELOCITY=1)
        endif()
        set(output "${FOUNDRY_SHADER_DIR}/${module}")
        if(output IN_LIST shader_modules)
            message(FATAL_ERROR "Duplicate shader output: ${output}")
        endif()
        set(depfile "${CMAKE_CURRENT_BINARY_DIR}/shaders/${module}.d")
        add_custom_command(OUTPUT "${output}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${FOUNDRY_SHADER_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/shaders"
            COMMAND "${FOUNDRY_GLSLANG}" -V "-I${PROJECT_SOURCE_DIR}/include" ${defines}
                --depfile "${depfile}" "${source}" -o "${output}"
            COMMAND "${FOUNDRY_SPIRV_VAL}" "${output}"
            DEPENDS "${source}" "${FOUNDRY_GLSLANG}" "${FOUNDRY_SPIRV_VAL}"
            DEPFILE "${depfile}"
            COMMENT "Compiling ${module}"
            VERBATIM)
        list(APPEND shader_modules "${output}")
    endforeach()
endforeach()

# A renamed stage or a removed variant must not survive in the next archive.
set(shader_manifest "${CMAKE_CURRENT_BINARY_DIR}/shaders/modules.txt")
file(GLOB staged_modules LIST_DIRECTORIES false "${FOUNDRY_SHADER_DIR}/*.spv")
foreach(staged IN LISTS staged_modules)
    if(NOT staged IN_LIST shader_modules)
        file(REMOVE "${staged}")
    endif()
endforeach()
list(JOIN shader_modules "\n" module_list)
file(CONFIGURE OUTPUT "${shader_manifest}" CONTENT "@module_list@\n" @ONLY)
add_custom_target(bFoundryShaders DEPENDS ${shader_modules})
add_dependencies(bFoundry bFoundryShaders)
# The archive is a post-link step. Shader-only edits must refresh it too.
set_property(TARGET bFoundry APPEND PROPERTY LINK_DEPENDS "${shader_modules}" "${shader_manifest}" "${CMAKE_CURRENT_LIST_FILE}")
