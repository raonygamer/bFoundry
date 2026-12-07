#pragma once

#include <foundry/Export.hpp>
#include <foundry/text/reconstruction/BitmapFace.hpp>
#include <string_view>

namespace foundry::text
{
    class FOUNDRY_API ScalableFont
    {
    public:
        // big, where given, is the big font's, whose ©, ® and ™ the face takes.
        static std::vector<std::uint8_t> build(const BitmapFace& face, std::string_view family, std::uint64_t fingerprint = 0, const BitmapFace* big = nullptr);
    };
}
