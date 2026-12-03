#pragma once
#include <blackout/TextureReplacement.hpp>
#include <cstdint>
#include <vector>

namespace textures
{
    // An image Runtime owns, with the view the SDK structures describe.
    class Image
    {
    public:
        // false when the source is malformed or its format cannot be drawn
        bool assign(const blackout::TextureImage& source);
        void reset(std::uint32_t format, std::uint32_t width, std::uint32_t height);
        // appends the next level, tightly packed
        std::uint8_t* addLevel();
        // BGRA8 of every level, from BGRA8, RGBA8 or BC1 to BC3
        bool decode();
        // halves level 0 down to one pixel, for a BGRA8 or RGBA8 image that has one level
        void buildMips();
        bool empty() const;
        std::size_t bytes() const;
        blackout::TextureImage view() const;

    private:
        std::uint32_t m_Format{}, m_Width{}, m_Height{};
        std::vector<std::vector<std::uint8_t>> m_Levels;
        mutable std::vector<blackout::TextureLevel> m_View;
    };

    namespace format
    {
        // DXGI_FORMAT values
        inline constexpr std::uint32_t RGBA8 = 28, BC1 = 71, BC2 = 74, BC3 = 77, BC4 = 80, BC4Signed = 81, BC5 = 83, BC5Signed = 84, BGRA8 = 87,
                                       BC6HUnsigned = 95, BC6HSigned = 96, BC7 = 98;

        bool supported(std::uint32_t value);
        bool compressed(std::uint32_t value);
        std::uint32_t pitch(std::uint32_t value, std::uint32_t width);
        std::uint32_t rows(std::uint32_t value, std::uint32_t height);
    }
}
