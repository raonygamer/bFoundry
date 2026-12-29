target_sources(bFoundry PRIVATE
    src/ui/screens/UpdatePrompt.cpp
    src/ui/screens/UpdateScene.cpp
    src/updates/Release.cpp
    src/updates/UpdateService.cpp
    src/updates/Workspace.cpp
    src/platform/RunnerUpdate.cpp)
if(NOT ANDROID)
    target_sources(bFoundry PRIVATE
        src/updates/DesktopPackage.cpp
        src/updates/DesktopInstallation.cpp
        src/platform/${FOUNDRY_PLATFORM}/RunnerInstallation.cpp)
endif()
if(ANDROID)
    target_sources(bFoundry PRIVATE src/platform/android/RunnerUpdate.cpp)
elseif(WIN32)
    target_sources(bFoundry PRIVATE src/platform/windows/RunnerUpdate.cpp)
    target_link_libraries(bFoundry PRIVATE bcrypt)
else()
    target_sources(bFoundry PRIVATE src/platform/posix/RunnerUpdate.cpp)
    find_path(FOUNDRY_CRYPTO_INCLUDE_DIR openssl/evp.h REQUIRED)
    target_include_directories(bFoundry PRIVATE "${FOUNDRY_CRYPTO_INCLUDE_DIR}")

    # Keep OpenSSL out of the runtime's startup dependencies. Prefer the host's
    # maintained library. A private copy is only tried for runner verification.
    find_library(FOUNDRY_CRYPTO_LIBRARY NAMES libcrypto.so.3)
    find_file(FOUNDRY_CRYPTO_LICENSE
        NAMES LICENSE.txt copyright LICENSE
        PATHS /usr/share/licenses/openssl /usr/share/doc/libssl3t64 /usr/share/doc/libssl3 /usr/share/doc/libssl-dev /usr/share/licenses/openssl-libs
        NO_DEFAULT_PATH)
    if(FOUNDRY_CRYPTO_LIBRARY AND FOUNDRY_CRYPTO_LICENSE)
        configure_file("${FOUNDRY_CRYPTO_LIBRARY}" "${FOUNDRY_PACKAGE_DIR}/lib/linux/amd64/update/libcrypto.so.3" COPYONLY)
        configure_file("${FOUNDRY_CRYPTO_LICENSE}" "${FOUNDRY_PACKAGE_DIR}/licences/OpenSSL.txt" COPYONLY)
        if(EXISTS /usr/share/common-licenses/Apache-2.0)
            configure_file(/usr/share/common-licenses/Apache-2.0 "${FOUNDRY_PACKAGE_DIR}/licences/OpenSSL-Apache-2.0.txt" COPYONLY)
        endif()
    endif()
endif()
