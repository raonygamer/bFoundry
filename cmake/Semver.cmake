include_guard(GLOBAL)
include(FetchContent)
FetchContent_Declare(semver GIT_REPOSITORY https://github.com/z4kn4fein/cpp-semver.git
                     GIT_TAG 48ba35ebe3588906d623739e760de2b3529e97af)
FetchContent_MakeAvailable(semver)
