#pragma once
#include "BitmapFace.hpp"
#include <string_view>

namespace blackout::text
{
    class ScalableFont
    {
    public:
        static std::vector<std::uint8_t> build(const BitmapFace& face, std::string_view family, std::uint64_t fingerprint = 0);
    };
}
