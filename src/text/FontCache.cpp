#include <foundry/text/FontCache.hpp>

#include <foundry/text/reconstruction/ScalableFont.hpp>

#include <bit>
#include <cstdint>
#include <format>
#include <fstream>
#include <iterator>
#include <random>
#include <system_error>
#include <vector>

namespace foundry::text
{
    namespace
    {
        // Raised whenever the outlines' format or the reconstruction changes, so that faces
        // an earlier one built are built again.
        constexpr std::uint32_t Revision = 2;
        // What a face's table checksums add up to, as the head table's adjustment makes them.
        constexpr std::uint32_t Checksum = 0xB1B0AFBA;
        // The table that holds the fingerprint a face was built from.
        constexpr std::uint32_t FingerprintTag = 0x424B4944;

        std::uint64_t fingerprint(const BitmapFace& source, bool big)
        {
            std::uint64_t hash = 14695981039346656037ull;
            const auto byte = [&](std::uint8_t v)
            {
                hash = (hash ^ v) * 1099511628211ull;
            };
            const auto word = [&](std::uint32_t v)
            {
                for (unsigned i = 0; i < 4; ++i) byte(static_cast<std::uint8_t>(v >> (8 * i)));
            };
            word(Revision);
            byte(big);
            word(source.Width);
            word(source.Height);
            for (auto v : { source.ScaleX, source.ScaleY, source.Spacing, source.LineSpacing }) word(std::bit_cast<std::uint32_t>(v));
            for (const auto& [code, g] : source.Glyphs)
            {
                word(code);
                for (auto v : { g.Cell.X, g.Cell.Y, g.Cell.W, g.Cell.H }) word(v);
                for (auto v : { g.Left, g.Top, g.Advance }) word(std::bit_cast<std::uint32_t>(v));
                byte(g.Artwork);
            }
            for (auto p : source.Pixels)
            {
                byte(p.B);
                byte(p.G);
                byte(p.R);
                byte(p.A);
            }
            return hash;
        }

        std::uint32_t bigEndian(const std::vector<std::uint8_t>& bytes, std::size_t at)
        {
            return std::uint32_t{ bytes[at] } << 24 | std::uint32_t{ bytes[at + 1] } << 16 | std::uint32_t{ bytes[at + 2] } << 8 | bytes[at + 3];
        }

        // The face stored at path, where it was built from key and is whole.
        std::unique_ptr<FontFace> read(const std::filesystem::path& path, std::uint64_t key)
        {
            std::ifstream file(path, std::ios::binary);
            std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            if (bytes.size() < 12 || bytes.size() > 16 * 1024 * 1024 || bytes.size() % 4 != 0)
            {
                return nullptr;
            }
            const std::uint32_t count = bigEndian(bytes, 4) >> 16;
            if (bigEndian(bytes, 0) != 0x10000 || count > (bytes.size() - 12) / 16)
            {
                return nullptr;
            }
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const std::size_t at = 12 + 16 * std::size_t{ i };
                if (bigEndian(bytes, at) != FingerprintTag)
                {
                    continue;
                }
                const std::uint32_t offset = bigEndian(bytes, at + 8);
                if (bigEndian(bytes, at + 12) != 8 || offset > bytes.size() - 8 || (std::uint64_t{ bigEndian(bytes, offset) } << 32 | bigEndian(bytes, offset + 4)) != key)
                {
                    return nullptr;
                }
                std::uint32_t sum = 0;
                for (std::size_t p = 0; p < bytes.size(); p += 4)
                {
                    sum += bigEndian(bytes, p);
                }
                return sum == Checksum ? FontFace::load(std::move(bytes)) : nullptr;
            }
            return nullptr;
        }

        // Writes bytes to path through a file of its own beside it, so that a face is never
        // seen half written.
        void store(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
        {
            std::error_code error;
            std::filesystem::create_directories(path.parent_path(), error);
            if (error)
            {
                return;
            }
            std::filesystem::path temporary = path;
            temporary += std::format(".{:08x}.tmp", std::random_device()());
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                if (!file.flush())
                {
                    file.close();
                    std::filesystem::remove(temporary, error);
                    return;
                }
            }
            std::filesystem::rename(temporary, path, error);
            if (error)
            {
                std::filesystem::remove(temporary, error);
            }
        }
    }

    std::unique_ptr<FontFace> FontCache::load(const std::filesystem::path& folder, const BitmapFace& source, bool big, const BitmapFace* bigSource)
    {
        const std::uint64_t key = fingerprint(source, big);
        const std::filesystem::path path = folder / (big ? "Big.ttf" : "Small.ttf");
        if (!folder.empty())
        {
            if (std::unique_ptr<FontFace> face = read(path, key))
            {
                return face;
            }
        }
        std::vector<std::uint8_t> bytes = ScalableFont::build(source, big ? "BLACK Retail Big" : "BLACK Retail Small", key, big ? nullptr : bigSource);
        if (bytes.empty())
        {
            return nullptr;
        }
        if (!folder.empty())
        {
            store(path, bytes);
        }
        return FontFace::load(std::move(bytes));
    }
}
