# foundry_add_mod(<target> ID <id> UUID <uuid> NAME <name> AUTHOR <author>
#                  DESCRIPTION <text> MANIFEST <mod.json.in>
#                  [VERSION <x.y.z>] [PACKAGE_DIR <dir>] [LIBRARY <name>])
#
# Makes <target>, a shared library, a mod's. Its library is named after the mod's id in
# PascalCase, as each system names libraries: libMyMod.so on Linux and MyMod.dll on Windows
# for my-mod; or after LIBRARY, where given: libbFoundry.so for bFoundry. It is built into
# the mod's package, PACKAGE_DIR, by default <id> in foundry_mods_dir's folder. VERSION is the
# project's unless given.
#
# The package's mod.json is made from MANIFEST, in which CMake replaces @MOD_ID@, @MOD_UUID@,
# @MOD_NAME@, @MOD_AUTHOR@, @MOD_DESCRIPTION@ and @MOD_VERSION@; @MOD_API_VERSION@, the mod
# ABI it builds against (ModABIVersion in foundry/Mod.hpp); and @MOD_EXECUTABLES@, the
# "executables" object naming each system's library. The required snake_case "namespace"
# in the manifest supplies FOUNDRY_MOD_NAMESPACE to the compiled library.
# The template provides the remaining fields, including dependencies.
#
# The mod's code gets the same as definitions: FOUNDRY_MOD_ID, FOUNDRY_MOD_UUID,
# FOUNDRY_MOD_NAME, FOUNDRY_MOD_AUTHOR, FOUNDRY_MOD_DESCRIPTION, FOUNDRY_MOD_VERSION and
# FOUNDRY_MOD_LIBRARY as strings, and FOUNDRY_MOD_VERSION_MAJOR, _MINOR and _PATCH as
# numbers and FOUNDRY_MOD_API_VERSION as a three-component string.
#
# Multiple targets can share a package without overwriting libraries from other platforms.

# A service-only project can include this file directly without configuring bRunner.
if(NOT TARGET bFoundry::ModSDK)
    add_library(bFoundryModSDK INTERFACE)
    add_library(bFoundry::ModSDK ALIAS bFoundryModSDK)
    add_library(bFoundry::SDK ALIAS bFoundryModSDK)
    target_compile_features(bFoundryModSDK INTERFACE cxx_std_23)
    target_include_directories(bFoundryModSDK INTERFACE "${CMAKE_CURRENT_LIST_DIR}/../sdk/include")
endif()

set(FOUNDRY_MOD_HEADER "${CMAKE_CURRENT_LIST_DIR}/../sdk/include/foundry/Mod.hpp")
file(STRINGS "${FOUNDRY_MOD_HEADER}" FOUNDRY_MOD_ABI_LINE REGEX "ModABIVersion = ")
if(FOUNDRY_MOD_ABI_LINE MATCHES "ModABIVersion = [{] ([0-9]+), ([0-9]+), ([0-9]+) [}]")
    set(FOUNDRY_MOD_API_VERSION "${CMAKE_MATCH_1}.${CMAKE_MATCH_2}.${CMAKE_MATCH_3}")
else()
    unset(FOUNDRY_MOD_API_VERSION)
endif()
if(NOT FOUNDRY_MOD_API_VERSION)
    message(FATAL_ERROR "No ModABIVersion in ${FOUNDRY_MOD_HEADER}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FOUNDRY_MOD_HEADER}")

# The mods folder packages are built into: RUNNER_MODS_DIR from the environment, the one
# bRunner loads mods from where it is set, else mods beside the executables, or in the build.
function(foundry_mods_dir out)
    if(DEFINED ENV{RUNNER_MODS_DIR} AND NOT "$ENV{RUNNER_MODS_DIR}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{RUNNER_MODS_DIR}" mods)
    elseif(CMAKE_RUNTIME_OUTPUT_DIRECTORY)
        set(mods "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/mods")
    else()
        set(mods "${CMAKE_BINARY_DIR}/mods")
    endif()
    set(${out} "${mods}" PARENT_SCOPE)
endfunction()

function(foundry_add_mod target)
    cmake_parse_arguments(PARSE_ARGV 1 MOD "" "ID;UUID;NAME;AUTHOR;DESCRIPTION;VERSION;MANIFEST;PACKAGE_DIR;LIBRARY" "")
    foreach(field IN ITEMS ID UUID NAME AUTHOR DESCRIPTION MANIFEST)
        if(NOT DEFINED MOD_${field} OR MOD_${field} STREQUAL "")
            message(FATAL_ERROR "foundry_add_mod(${target}) needs ${field}")
        endif()
    endforeach()
    if(NOT MOD_VERSION)
        set(MOD_VERSION "${PROJECT_VERSION}")
    endif()
    if(NOT MOD_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
        message(FATAL_ERROR "${MOD_VERSION} is no mod version: major.minor.patch")
    endif()
    set(major "${CMAKE_MATCH_1}")
    set(minor "${CMAKE_MATCH_2}")
    set(patch "${CMAKE_MATCH_3}")
    string(TOLOWER "${MOD_UUID}" MOD_UUID)
    if(NOT MOD_UUID MATCHES "^[0-9a-f]+(-[0-9a-f]+)+$")
        message(FATAL_ERROR "${MOD_UUID} is no UUID")
    endif()
    if(NOT MOD_ID MATCHES "^[a-z][a-z0-9]*(-[a-z0-9]+)*$")
        message(FATAL_ERROR "${MOD_ID} is no mod ID: lowercase letters, digits and single hyphens, from a letter")
    endif()
    if(NOT MOD_PACKAGE_DIR)
        foundry_mods_dir(mods)
        set(MOD_PACKAGE_DIR "${mods}/${MOD_ID}")
    endif()

    # The id in PascalCase: each word after a special character, and the first, capitalised.
    string(REGEX REPLACE "[^a-zA-Z0-9]+" ";" words "${MOD_ID}")
    set(stem "")
    foreach(word IN LISTS words)
        string(SUBSTRING "${word}" 0 1 first)
        string(SUBSTRING "${word}" 1 -1 rest)
        string(TOUPPER "${first}" first)
        string(APPEND stem "${first}${rest}")
    endforeach()
    if(MOD_LIBRARY)
        set(stem "${MOD_LIBRARY}")
    endif()
    set(linux "lib${stem}.so")
    set(windows "${stem}.dll")
    if(WIN32)
        set(library "${windows}")
        set(prefix "")
    else()
        set(library "${linux}")
        set(prefix "lib")
    endif()
    if(ANDROID)
        set(libdir lib/android/aarch64)
    elseif(WIN32)
        set(libdir lib/windows/amd64)
    elseif(BJIT_HOST_ARCHITECTURE STREQUAL "aarch64" OR (NOT BJIT_HOST_ARCHITECTURE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)$"))
        set(libdir lib/linux/aarch64)
    else()
        set(libdir lib/linux/amd64)
    endif()
    set_target_properties(${target} PROPERTIES
        OUTPUT_NAME "${stem}"
        PREFIX "${prefix}"
        LIBRARY_OUTPUT_DIRECTORY "$<1:${MOD_PACKAGE_DIR}/${libdir}>"
        RUNTIME_OUTPUT_DIRECTORY "$<1:${MOD_PACKAGE_DIR}/${libdir}>"
    )
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # Mods load outside the runner's library directory. Keep only SDK libraries
        # the mod uses, since a separately linked runner may not load the rest.
        target_link_options(${target} PRIVATE "LINKER:--as-needed")
    endif()

    set(MOD_API_VERSION "${FOUNDRY_MOD_API_VERSION}")
    set(MOD_EXECUTABLES "{ \"linux\": \"lib/linux/amd64/${linux}\", \"windows\": \"lib/windows/amd64/${windows}\", \"android\": \"lib/android/aarch64/${linux}\" }")
    if(libdir STREQUAL "lib/linux/aarch64")
        string(JSON MOD_EXECUTABLES SET "${MOD_EXECUTABLES}" linux-aarch64 "\"lib/linux/aarch64/${linux}\"")
    endif()
    # Escaped as JSON and C both take text, for the manifest and the definitions.
    foreach(field IN ITEMS NAME AUTHOR DESCRIPTION)
        string(REPLACE "\\" "\\\\" MOD_${field} "${MOD_${field}}")
        string(REPLACE "\"" "\\\"" MOD_${field} "${MOD_${field}}")
    endforeach()
    configure_file("${MOD_MANIFEST}" "${MOD_PACKAGE_DIR}/mod.json" @ONLY)
    file(READ "${MOD_PACKAGE_DIR}/mod.json" manifest)
    # ELF unique symbols pin a reloadable shared library after the last handle closes.
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        string(JSON reloadable ERROR_VARIABLE missing GET "${manifest}" reloadable)
        if(NOT missing AND reloadable)
            target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-fno-gnu-unique>")
        endif()
    endif()
    string(JSON mod_namespace GET "${manifest}" namespace)
    string(JSON kind TYPE "${manifest}" namespace)
    string(LENGTH "${mod_namespace}" length)
    if(NOT kind STREQUAL "STRING" OR length GREATER 64 OR NOT mod_namespace MATCHES "^[a-z][a-z0-9]*(_[a-z0-9]+)*$")
        message(FATAL_ERROR "foundry_add_mod(${target}): namespace must be a snake_case name of 1 to 64 characters starting with a letter")
    endif()
    target_compile_definitions(${target} PRIVATE
        "FOUNDRY_MOD_NAMESPACE=\"${mod_namespace}\""
        "FOUNDRY_MOD_ID=\"${MOD_ID}\""
        "FOUNDRY_MOD_UUID=\"${MOD_UUID}\""
        "FOUNDRY_MOD_NAME=\"${MOD_NAME}\""
        "FOUNDRY_MOD_AUTHOR=\"${MOD_AUTHOR}\""
        "FOUNDRY_MOD_DESCRIPTION=\"${MOD_DESCRIPTION}\""
        "FOUNDRY_MOD_VERSION=\"${MOD_VERSION}\""
        FOUNDRY_MOD_VERSION_MAJOR=${major}
        FOUNDRY_MOD_VERSION_MINOR=${minor}
        FOUNDRY_MOD_VERSION_PATCH=${patch}
        "FOUNDRY_MOD_API_VERSION=\"${MOD_API_VERSION}\""
        "FOUNDRY_MOD_LIBRARY=\"${library}\""
    )
endfunction()
