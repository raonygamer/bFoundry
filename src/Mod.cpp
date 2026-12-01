#include "symbols/CRT.hpp"
#include "symbols/GraphicsDevice.hpp"
#include "symbols/Movie.hpp"
#include "symbols/MoviePlayer.hpp"
#include "symbols/MovieStream.hpp"
#include <string_view>

namespace
{
    class USGame
    {
    public:
        static constexpr std::string_view ImageSHA1 = "c5bfed25449c8212d7a976f15246e87ead57713f";
        static constexpr const symbols::FunctionSymbol* Functions[] = {
            &symbols::GraphicsDevice::SetTexture,
            &symbols::MoviePlayer::PreparePath,
            &symbols::Movie::Load,
            &symbols::MovieStream::Open,
            &symbols::CRT::Malloc,
            &symbols::CRT::Realloc,
            &symbols::CRT::Free
        };
    };
}

BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char*)
{
    if (!api || api->Version != blackout::APIVersion || api->Size < sizeof(*api) ||
        !api->ImageSHA1 || USGame::ImageSHA1 != api->ImageSHA1)
        return false;
    for (const auto* function : USGame::Functions)
    {
        if (!function->publish(*api))
        {
            api->log(function->QualifiedName);
            return false;
        }
    }
    return true;
}
