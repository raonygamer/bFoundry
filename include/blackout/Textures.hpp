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
// mod unloads. A texture is identified by its key, a hash of what the game stores, so identical copies in different
// levels are one texture. Those on the disc are also named, after their folder and their name there:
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

    // A folder of replacement images, searched with its subfolders. A file replaces
    //     the disc texture its path names, as a dump writes it: "levels/level_00/Wallbase1.dds"
    //     the texture whose key ends its name: "Wallbase1.0123456789abcdef.png", how a dump tells apart different
    //     textures of one name (the path without the key stands for all of them)
    //     every disc texture of its name, for a file that is nowhere on the disc's paths: "Wallbase1.png"
    // and any identical copy of that texture. A remap.json at the folder's root gives one file to many textures, each
    // target a disc path, a bare name or a key:
    //     { "shared/rust.dds": [ "levels/level_01/metal_rust1", "metal_rust2", "0123456789abcdef" ] }
    // DDS (BGRA8, RGBA8 and BC1 to BC7 including BC6H, with mips) and PNG are read. Compressed images go to the GPU
    // as they are. Higher priority wins.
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

    // Replacement files chosen by code, such as a cache that fills while the game runs. Runtime reads and uploads them.
    struct TextureFiles
    {
        int Priority;
        // on the render thread: true with the file's absolute UTF-8 path when the texture has one. Answer quickly
        bool (*Path)(const TextureInfo& texture, char* path, std::size_t size);
        // a new value drops what was loaded, such as after files changed or were removed
        std::uint64_t (*Revision)();
        // a new value after files were added: textures without a replacement are asked again, the rest keep theirs
        std::uint64_t (*Arrivals)();
        static constexpr char Prefix[] = "graphics.textures.files.";

        // the table needs static storage; name tells a mod's tables apart
        bool publish(const ModAPI& api, const char* name) const
        {
            return api.ID && name && Path && Revision && Arrivals && api.publishService((std::string(Prefix) + api.ID + "." + name).c_str(), this);
        }
    };

    // One distinct texture of the game disc.
    struct CatalogTexture
    {
        std::uint64_t Key;
        std::uint32_t Format, Width, Height; // Format is an Xbox D3DFORMAT
        const char* const* Paths;            // every copy on the disc, such as levels/level_00/Wallbase1
        std::uint32_t PathCount;
    };

    // Every texture on the game disc. The first call reads the disc and takes a while: call from a thread of your own.
    // Pointers stay valid while Runtime is loaded.
    //     ServiceRef<TextureCatalog> catalog(*api, TextureCatalogService);
    //     for (std::uint32_t i = 0; i < catalog->count(); ++i) ...
    struct TextureCatalog
    {
        std::uint32_t (*Count)();
        bool (*Get)(std::uint32_t index, CatalogTexture* texture);
        // the largest level as BGRA8
        bool (*Read)(std::uint32_t index, void* receiver, TextureOriginal::Receiver receive);

        std::uint32_t count() const
        {
            return Count();
        }

        bool get(std::uint32_t index, CatalogTexture& texture) const
        {
            return Get(index, &texture);
        }

        bool read(std::uint32_t index, void* receiver, TextureOriginal::Receiver receive) const
        {
            return Read(index, receiver, receive);
        }
    };

    inline constexpr char TextureCatalogService[] = "graphics.textures.catalog.1";

    // What materials do with a texture, as flags. A texture shared by several materials has all of their roles, so
    // anything that rewrites textures has to honour the most demanding one.
    struct TextureRole
    {
        static constexpr std::uint32_t Colour = 1;         // a surface's picture
        static constexpr std::uint32_t Lightmap = 2;       // baked light laid out for particular geometry: data
        static constexpr std::uint32_t Reflection = 4;     // an image reflected by shiny surfaces
        static constexpr std::uint32_t ReflectionMask = 8; // its alpha gates a reflection
    };

    struct TextureUsage
    {
        std::uint32_t Roles;  // TextureRole; 0 when no material the disc describes uses it, such as the interface
        std::uint32_t Levels; // mips the game stores
    };

    // Read from every level, model and weapon on the disc, so it is complete before anything is drawn. Indices are
    // those of TextureCatalog, and the first call takes as long as its first.
    struct TextureUsages
    {
        bool (*Get)(std::uint32_t index, TextureUsage* usage);

        bool get(std::uint32_t index, TextureUsage& usage) const
        {
            return Get(index, &usage);
        }
    };

    inline constexpr char TextureUsageService[] = "graphics.textures.usage.1";

    // Writes the textures of the game to a folder as PNG, under the names a texture folder reads: every texture of the
    // disc, and under other/ the ones the game makes while running. Identical copies are hard links of one file, so
    // editing one edits them all. Move an edited file to the same path in a texture folder to replace it.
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
