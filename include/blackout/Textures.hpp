#pragma once
#include <blackout/ModAPI.hpp>
#include <blackout/ModData.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/TextureReplacement.hpp>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>
#include <system_error>

// Texture replacement and dumping. Publish from BlackoutLoad; Runtime drops everything a mod published when the
// mod unloads. A texture is named by its key, a hash of what the game stores:
//     blackout::TextureFolder::publish(*api, directory);                 // files in assets/textures
//     static constexpr blackout::TextureSource s_Source{ 0, wants, load }; // images made by code
//     s_Source.publish(*api, "tint");
//     blackout::TextureDump::publish(*api, dumpEnabled);                 // originals written as PNG
namespace blackout
{
    // Stable across versions: pack files carry it in their names.
    inline std::uint64_t textureKey(const GuestTexture& texture)
    {
        constexpr std::uint64_t prime = 0x100000001b3ull;
        std::uint64_t hash = 0xcbf29ce484222325ull;
        const auto mix = [&](std::uint64_t word)
        {
            hash = (hash ^ word) * prime;
            hash ^= hash >> 29;
        };
        const auto bytes = [&](const std::uint8_t* data, std::size_t size)
        {
            for (; size >= 8; data += 8, size -= 8)
            {
                std::uint64_t word;
                std::memcpy(&word, data, 8);
                mix(word);
            }
            std::uint64_t tail = 0;
            std::memcpy(&tail, data, size);
            mix(tail ^ std::uint64_t(size) << 56);
        };
        mix(std::uint64_t(texture.Format) << 32 | texture.Size);
        mix(std::uint64_t(texture.Width) << 32 | texture.Height);
        bytes(texture.Data, texture.Size);
        if (texture.Palette)
            bytes(reinterpret_cast<const std::uint8_t*>(texture.Palette), 256 * sizeof(std::uint32_t));
        return hash ? hash : 1;
    }

    // What is known of a texture without reading its pixels.
    struct TextureInfo
    {
        std::uint64_t Key;
        std::uint32_t Width, Height, Levels;
        std::uint32_t Format; // Xbox D3DFORMAT
        bool Paletted;
    };

    // A folder of replacement images, searched with its subfolders. A file replaces the texture whose key ends its
    // name: "wall_0123456789abcdef.dds" or the name a dump gave it. DDS (BGRA8, RGBA8 and BC1 to BC7 including BC6H,
    // with mips) and PNG are read. Compressed images go to the GPU as they are. Higher priority wins.
    struct TextureFolder
    {
        const char* Directory; // absolute, UTF-8
        int Priority;
        static constexpr char Prefix[] = "graphics.textures.folder.";

        // folder is relative to the mod's directory, as BlackoutLoad receives it. True when the folder exists.
        static bool publish(const ModAPI& api, const char* modDirectory, const char* folder = "assets/textures", int priority = 0)
        {
            if (!api.ID || !modDirectory || !folder)
                return false;
            const auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(modDirectory)) / reinterpret_cast<const char8_t*>(folder);
            std::error_code error;
            return std::filesystem::is_directory(path, error) && publishDirectory(api, path, priority);
        }

        // any directory, such as one under the mod's data folder
        static bool publishDirectory(const ModAPI& api, const std::filesystem::path& directory, int priority = 0)
        {
            struct Record
            {
                std::string Path;
                TextureFolder Folder;
            };

            static std::deque<Record> s_Records; // published tables need static storage
            if (!api.ID)
                return false;
            const auto utf8 = directory.u8string();
            auto& record = s_Records.emplace_back(std::string(reinterpret_cast<const char*>(utf8.c_str())), TextureFolder{});
            record.Folder = { record.Path.c_str(), priority };
            const auto name = std::string(Prefix) + api.ID + "." + std::to_string(s_Records.size());
            return api.publishService(name.c_str(), &record.Folder);
        }
    };

    // Where a source delivers its image. The pixels are copied during the call.
    struct TextureOutput
    {
        void* Context;
        bool (*Submit)(void* context, const TextureImage& image);

        // BGRA8, RGBA8 or block compressed (BC1 to BC7) with the mips given. Compressed sizes are multiples of 4.
        // false when the image is malformed or in a format the renderer cannot take
        bool submit(const TextureImage& image) const
        {
            return Submit(Context, image);
        }

        bool submitBGRA(std::uint32_t width, std::uint32_t height, const std::uint8_t* pixels, std::uint32_t pitch) const
        {
            constexpr std::uint32_t bgra8 = 87; // DXGI_FORMAT_B8G8R8A8_UNORM
            const TextureLevel level{ pixels, pitch, height };
            return submit({ bgra8, width, height, 1, &level });
        }
    };

    // Replacements made by code: generated, filtered or upscaled. A single BGRA8 level gets its mips from Runtime.
    struct TextureSource
    {
        int Priority;
        // on the render thread: answer quickly from the information alone
        bool (*Wants)(const TextureInfo& texture);
        // on Runtime's texture thread, where slow work belongs. original is BGRA8 with every level the game has.
        // False declines, and the next candidate is asked.
        bool (*Load)(const TextureInfo& texture, const TextureImage& original, const TextureOutput& output);
        // optional: return a new value when the source would answer differently, such as after a setting changed
        std::uint64_t (*Revision)() = nullptr;
        static constexpr char Prefix[] = "graphics.textures.source.";

        // the source needs static storage; name tells a mod's sources apart
        bool publish(const ModAPI& api, const char* name) const
        {
            return api.ID && name && Wants && Load && api.publishService((std::string(Prefix) + api.ID + "." + name).c_str(), this);
        }
    };

    // Writes each texture the game draws to a folder as <width>x<height>_<key>.png, once. Edit one and move it into a
    // texture folder to replace it.
    struct TextureDump
    {
        const char* Directory; // absolute, UTF-8
        bool (*Enabled)();     // on the render thread, once a frame
        static constexpr char Prefix[] = "graphics.textures.dump.";

        // dumps to textures/ in the mod's data folder
        static bool publish(const ModAPI& api, bool (*enabled)())
        {
            static std::string s_Directory;
            static TextureDump s_Dump{};
            ServiceRef<ModData> data(api, ModDataService);
            if (!api.ID || !enabled || !data || !data->visit(api, &s_Directory, [](void* directory, const char* utf8)
            {
                *static_cast<std::string*>(directory) = std::string(utf8) + "/textures";
            }))
                return false;
            s_Dump = { s_Directory.c_str(), enabled };
            return api.publishService((std::string(Prefix) + api.ID).c_str(), &s_Dump);
        }
    };
}
