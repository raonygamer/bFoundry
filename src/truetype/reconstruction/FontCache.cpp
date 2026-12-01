#include "FontCache.hpp"
#include "ScalableFont.hpp"
#include <array>
#include <bcrypt.h>
#include <bit>
#include <fstream>
#include <shlobj.h>

namespace fonts
{
    namespace
    {
        using Digest = std::array<std::uint8_t, 32>;

        bool digest(const BitmapFace& source, std::string_view family, Digest& output)
        {
            // The key includes every input to the contour fit and face metrics.
            std::vector<std::uint8_t> data{ 'B', 'F', 5 };
            data.reserve(data.size() + family.size() + source.Pixels.size() * sizeof(BitmapPixel) + source.Glyphs.size() * 32);
            data.insert(data.end(), family.begin(), family.end());
            auto append = [&](auto value)
            {
                auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(value)>>(value);
                data.insert(data.end(), bytes.begin(), bytes.end());
            };
            append(source.Width);
            append(source.Height);
            append(source.ScaleX);
            append(source.ScaleY);
            append(source.Spacing);
            append(source.LineSpacing);
            for (auto& [code, glyph] : source.Glyphs)
            {
                append(code);
                append(glyph.Cell.X);
                append(glyph.Cell.Y);
                append(glyph.Cell.W);
                append(glyph.Cell.H);
                append(glyph.Left);
                append(glyph.Top);
                append(glyph.Advance);
                append(glyph.Artwork);
            }
            auto pixels = std::as_bytes(std::span(source.Pixels));
            auto ptr = reinterpret_cast<const std::uint8_t*>(pixels.data());
            data.insert(data.end(), ptr, ptr + pixels.size());
            BCRYPT_ALG_HANDLE algorithm{};
            if (BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
                return false;
            auto status = BCryptHash(algorithm, nullptr, 0, data.data(), static_cast<ULONG>(data.size()), output.data(), static_cast<ULONG>(output.size()));
            BCryptCloseAlgorithmProvider(algorithm, 0);
            return status >= 0;
        }

        std::filesystem::path cachePath(const Digest& digest)
        {
            PWSTR local{};
            if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
                return {};
            std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder(local, CoTaskMemFree);
            std::wstring name;
            for (auto b : digest)
            {
                constexpr std::wstring_view hex = L"0123456789abcdef";
                name += hex[b >> 4];
                name += hex[b & 15];
            }
            return std::filesystem::path(folder.get()) / L"Blackout" / L"FontCache" / (name + L".cache");
        }

        std::vector<std::uint8_t> read(const std::filesystem::path& path, const Digest& key)
        {
            std::error_code error;
            auto size = std::filesystem::file_size(path, error);
            if (error || size <= key.size() || size > 4 * 1024 * 1024)
                return {};
            std::ifstream in(path, std::ios::binary);
            Digest stored{};
            if (!in.read(reinterpret_cast<char*>(stored.data()), stored.size()) || stored != key)
                return {};
            std::vector<std::uint8_t> bytes(size - key.size());
            if (!in.read(reinterpret_cast<char*>(bytes.data()), bytes.size()) || !ScalableFont::valid(bytes))
                return {};
            return bytes;
        }

        void save(const std::filesystem::path& path, const Digest& key, std::span<const std::uint8_t> bytes)
        {
            std::error_code error;
            std::filesystem::create_directories(path.parent_path(), error);
            if (error)
                return;
            GUID id{};
            wchar_t name[40]{};
            if (FAILED(CoCreateGuid(&id)) || !StringFromGUID2(id, name, 40))
                return;
            auto temp = path.parent_path() / name;
            HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                return;
            auto write = [&](std::span<const std::uint8_t> part)
            {
                DWORD written{};
                return WriteFile(file, part.data(), static_cast<DWORD>(part.size()), &written, nullptr) && written == part.size();
            };
            bool complete = write(key) && write(bytes);
            CloseHandle(file);
            if (!complete || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
                DeleteFileW(temp.c_str());
        }
    }

    std::shared_ptr<FontFace> FontCache::reconstruct(const FontEngine& engine, const BitmapFace& source, std::string_view family)
    {
        Digest key{};
        std::filesystem::path path;
        if (digest(source, family, key))
            path = cachePath(key);
        if (!path.empty())
        {
            auto cached = read(path, key);
            if (!cached.empty())
                if (auto face = engine.fromMemory(cached.data(), cached.size(), 0))
                    return face;
        }
        auto bytes = ScalableFont::build(source, family);
        if (bytes.empty())
            return {};
        auto face = engine.fromMemory(bytes.data(), bytes.size(), 0);
        if (face && !path.empty())
            save(path, key, bytes);
        return face;
    }
}
