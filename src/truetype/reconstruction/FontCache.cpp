#include "FontCache.hpp"
#include "ScalableFont.hpp"
#include <bit>
#include <fstream>
#include <windows.h>

namespace fonts
{
    namespace
    {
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
            word(1); // Outline format and reconstruction revision.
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

        std::shared_ptr<FontFace> read(const std::filesystem::path& path, std::uint64_t key, const FontEngine& engine)
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            const auto end = file.tellg();
            if (end < 12 || end > 16 * 1024 * 1024 || std::streamoff(end) % 4)
                return {};
            std::vector<std::uint8_t> bytes(static_cast<std::size_t>(end));
            file.seekg(0);
            if (!file.read(reinterpret_cast<char*>(bytes.data()), bytes.size()))
                return {};
            const auto word = [&](std::size_t at)
            {
                return std::uint32_t(bytes[at]) << 24 | std::uint32_t(bytes[at + 1]) << 16 | std::uint32_t(bytes[at + 2]) << 8 | bytes[at + 3];
            };
            const auto count = word(4) >> 16;
            if (word(0) != 0x10000 || count > (bytes.size() - 12) / 16)
                return {};
            for (unsigned i = 0; i < count; ++i)
            {
                const auto at = 12 + 16 * i;
                if (word(at) != 0x424b4944)
                    continue;
                const auto off = word(at + 8);
                if (word(at + 12) != 8 || off > bytes.size() - 8 || ((std::uint64_t(word(off)) << 32) | word(off + 4)) != key)
                    return {};
                std::uint32_t sum{};
                for (std::size_t p = 0; p < bytes.size(); p += 4) sum += word(p);
                if (sum == 0xb1b0afba)
                    return engine.fromMemory(bytes.data(), bytes.size(), 0);
            }
            return {};
        }

        void store(const std::filesystem::path& path, const std::vector<std::uint8_t>& bytes)
        {
            std::error_code ec;
            std::filesystem::create_directories(path.parent_path(), ec);
            if (ec)
                return;
            auto temp = path;
            temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
            std::ofstream file(temp, std::ios::binary | std::ios::trunc);
            file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
            file.close();
            if (file && MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
                return;
            std::filesystem::remove(temp, ec);
        }
    }

    std::shared_ptr<FontFace> FontCache::load(const std::filesystem::path& directory, const BitmapFace& source, bool big, const FontEngine& engine)
    {
        const auto key = fingerprint(source, big);
        const auto path = directory / (big ? "Big.ttf" : "Small.ttf");
        if (!directory.empty())
            if (auto face = read(path, key, engine))
                return face;
        const auto bytes = ScalableFont::build(source, big ? "Blackout Retail Big" : "Blackout Retail Small", key);
        auto face = bytes.empty() ? nullptr : engine.fromMemory(bytes.data(), bytes.size(), 0);
        if (face && !directory.empty())
            store(path, bytes);
        return face;
    }
}
