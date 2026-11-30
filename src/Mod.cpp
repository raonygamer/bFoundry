#include <blackout/ModAPI.hpp>
#include <string_view>

namespace {
struct FunctionName {
    const char* Name;
    const char* Export;
    std::uint32_t GuestAddress;
};

// The second spelling comes from the recompiler's exports.def for this image.
struct USGame {
    static constexpr std::string_view s_ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
    static constexpr FunctionName s_Functions[] = {
        {"loadGameMovie", "__imp__sub_000D3620", 0x000D3620},
        {"prepareGameMoviePath", "__imp__sub_001F3630", 0x001F3630},
        {"openGameMovieStream", "__imp__sub_0023EC4D", 0x0023EC4D},
        {"crtMalloc", "__imp__sub_000A1E2F", 0x000A1E2F},
        {"crtRealloc", "__imp__sub_000A394A", 0x000A394A},
        {"crtFree", "__imp__sub_000A3791", 0x000A3791}
    };
};
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*) {
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api) ||
        !api->ImageSHA1 || USGame::s_ImageSHA1 != api->ImageSHA1) return false;
    for (const auto& function : USGame::s_Functions) {
        if (!api->registerSymbol(function.Name, function.Export, function.GuestAddress)) {
            api->log(function.Name);
            return false;
        }
    }
    return true;
}
