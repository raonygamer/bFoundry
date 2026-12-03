#include "Image.hpp"
#include <algorithm>
#include <cstring>

#define BCDEC_STATIC
#define BCDEC_IMPLEMENTATION
#include <bcdec.h>

namespace textures
{
    namespace
    {
        constexpr std::uint32_t s_MaximumSide = 8192;

        std::uint32_t levelSide(std::uint32_t side, std::size_t level)
        {
            return std::max(1u, side >> level);
        }
    }

    namespace format
    {
        bool supported(std::uint32_t value)
        {
            return value == RGBA8 || value == BGRA8 || compressed(value);
        }

        bool compressed(std::uint32_t value)
        {
            return value == BC1 || value == BC2 || value == BC3 || value == BC4 || value == BC4Signed || value == BC5 || value == BC5Signed ||
                   value == BC6HUnsigned || value == BC6HSigned || value == BC7;
        }

        std::uint32_t pitch(std::uint32_t value, std::uint32_t width)
        {
            if (!compressed(value))
                return width * 4;
            return (width + 3) / 4 * (value == BC1 || value == BC4 || value == BC4Signed ? 8 : 16);
        }

        std::uint32_t rows(std::uint32_t value, std::uint32_t height)
        {
            return compressed(value) ? (height + 3) / 4 : height;
        }
    }

    bool Image::assign(const blackout::TextureImage& source)
    {
        if (!format::supported(source.Format) || !source.Levels || !source.Width || !source.Height || source.Width > s_MaximumSide || source.Height > s_MaximumSide ||
            !source.LevelCount || source.LevelCount > 16 || (std::max(source.Width, source.Height) >> (source.LevelCount - 1)) == 0 ||
            (format::compressed(source.Format) && (source.Width % 4 || source.Height % 4)))
            return false;
        reset(source.Format, source.Width, source.Height);
        for (std::uint32_t level = 0; level < source.LevelCount; ++level)
        {
            const auto& from = source.Levels[level];
            const auto pitch = format::pitch(m_Format, levelSide(m_Width, level));
            const auto rows = format::rows(m_Format, levelSide(m_Height, level));
            if (!from.Data || from.Pitch < pitch || from.Rows < rows)
            {
                m_Levels.clear();
                return false;
            }
            auto* to = addLevel();
            for (std::uint32_t y = 0; y < rows; ++y)
                std::memcpy(to + std::size_t(y) * pitch, from.Data + std::size_t(y) * from.Pitch, pitch);
        }
        return true;
    }

    void Image::reset(std::uint32_t format, std::uint32_t width, std::uint32_t height)
    {
        m_Format = format;
        m_Width = width;
        m_Height = height;
        m_Levels.clear();
    }

    std::uint8_t* Image::addLevel()
    {
        const auto level = m_Levels.size();
        return m_Levels.emplace_back(std::size_t(format::pitch(m_Format, levelSide(m_Width, level))) * format::rows(m_Format, levelSide(m_Height, level))).data();
    }

    bool Image::decode()
    {
        if (m_Format == format::BGRA8)
            return true;
        if (m_Format != format::RGBA8 && m_Format != format::BC1 && m_Format != format::BC2 && m_Format != format::BC3)
            return false;
        Image result;
        result.reset(format::BGRA8, m_Width, m_Height);
        for (std::size_t level = 0; level < m_Levels.size(); ++level)
        {
            const auto width = levelSide(m_Width, level), height = levelSide(m_Height, level);
            auto* out = result.addLevel();
            const auto* source = m_Levels[level].data();
            if (m_Format == format::RGBA8)
            {
                for (std::size_t i = 0; i < std::size_t(width) * height * 4; i += 4)
                {
                    out[i] = source[i + 2];
                    out[i + 1] = source[i + 1];
                    out[i + 2] = source[i];
                    out[i + 3] = source[i + 3];
                }
                continue;
            }
            for (std::uint32_t by = 0; by < height; by += 4)
                for (std::uint32_t bx = 0; bx < width; bx += 4, source += m_Format == format::BC1 ? 8 : 16)
                {
                    std::uint8_t block[4 * 4 * 4];
                    if (m_Format == format::BC1)
                        bcdec_bc1(source, block, 16);
                    else if (m_Format == format::BC2)
                        bcdec_bc2(source, block, 16);
                    else
                        bcdec_bc3(source, block, 16);
                    for (std::uint32_t y = 0; y < std::min(4u, height - by); ++y)
                        for (std::uint32_t x = 0; x < std::min(4u, width - bx); ++x)
                        {
                            const auto* pixel = block + (y * 4 + x) * 4;
                            auto* to = out + (std::size_t(by + y) * width + bx + x) * 4;
                            to[0] = pixel[2];
                            to[1] = pixel[1];
                            to[2] = pixel[0];
                            to[3] = pixel[3];
                        }
                }
        }
        *this = std::move(result);
        return true;
    }

    void Image::buildMips()
    {
        if (m_Levels.size() != 1 || format::compressed(m_Format))
            return;
        while (levelSide(m_Width, m_Levels.size() - 1) > 1 || levelSide(m_Height, m_Levels.size() - 1) > 1)
        {
            const auto level = m_Levels.size();
            const auto fromWidth = levelSide(m_Width, level - 1), fromHeight = levelSide(m_Height, level - 1);
            const auto width = levelSide(m_Width, level), height = levelSide(m_Height, level);
            auto* out = addLevel();
            const auto* from = m_Levels[level - 1].data();
            for (std::uint32_t y = 0; y < height; ++y)
                for (std::uint32_t x = 0; x < width; ++x)
                {
                    const std::size_t xs[]{ std::min(x * 2, fromWidth - 1), std::min(x * 2 + 1, fromWidth - 1) };
                    const std::size_t ys[]{ std::min(y * 2, fromHeight - 1), std::min(y * 2 + 1, fromHeight - 1) };
                    for (int channel = 0; channel < 4; ++channel)
                    {
                        unsigned sum = 2;
                        for (auto sy : ys)
                            for (auto sx : xs) sum += from[(sy * fromWidth + sx) * 4 + channel];
                        out[(std::size_t(y) * width + x) * 4 + channel] = std::uint8_t(sum / 4);
                    }
                }
        }
    }

    bool Image::empty() const
    {
        return m_Levels.empty();
    }

    std::size_t Image::bytes() const
    {
        std::size_t total = 0;
        for (const auto& level : m_Levels) total += level.size();
        return total;
    }

    blackout::TextureImage Image::view() const
    {
        m_View.clear();
        for (std::size_t level = 0; level < m_Levels.size(); ++level)
            m_View.push_back({ m_Levels[level].data(), format::pitch(m_Format, levelSide(m_Width, level)), format::rows(m_Format, levelSide(m_Height, level)) });
        return { m_Format, m_Width, m_Height, static_cast<std::uint32_t>(m_View.size()), m_View.data() };
    }
}
