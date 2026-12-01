#pragma once
#include "BitmapFace.hpp"
#include <span>
#include <string_view>
namespace fonts
{
    class ScalableFont
    {
    public:
        static std::vector<std::uint8_t> build(const BitmapFace& face, std::string_view family);
        static bool valid(std::span<const std::uint8_t> bytes);
    };
}
