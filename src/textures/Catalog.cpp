#include "Catalog.hpp"
#include <algorithm>
#include <bit>
#include <blackout/DiscDirectory.hpp>
#include <blackout/DiscReader.hpp>
#include <blackout/ServiceRef.hpp>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

namespace textures
{
    namespace
    {
        // The US disc stores each texture behind a D3DTexture header: Common, Data (relative to the header), Lock,
        // Format and Size, the palette's offset at 0x14, then the format again, the size and the name.
        constexpr std::uint32_t s_Common = 0x00040001;
        constexpr std::size_t s_Header = 0x64, s_NameAt = 0x44, s_NameSize = 0x20;
        constexpr std::uint32_t s_MaximumContainer = 64u << 20;
        constexpr std::uint32_t s_A8R8G8B8 = 0x06, s_P8 = 0x0B, s_DXT1 = 0x0C, s_DXT3 = 0x0E, s_DXT5 = 0x0F, s_A8B8G8R8 = 0x3A;
        constexpr std::size_t s_PaletteBytes = 256 * 4;

        std::string lower(std::string_view text)
        {
            std::string result(text);
            std::ranges::transform(result, result.begin(), [](char c)
            {
                return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            });
            return result;
        }

        std::uint32_t word(const std::uint8_t* at)
        {
            std::uint32_t value;
            std::memcpy(&value, at, 4);
            return value;
        }

        // bytes of level 0 as stored, 0 for a format the disc is not known to use
        std::size_t levelBytes(std::uint32_t format, std::uint32_t width, std::uint32_t height)
        {
            const std::size_t blocks = std::size_t(std::max(width / 4, 1u)) * std::max(height / 4, 1u);
            switch (format)
            {
            case s_DXT1:
                return blocks * 8;
            case s_DXT3:
            case s_DXT5:
                return blocks * 16;
            case s_P8:
                return std::size_t(width) * height;
            case s_A8R8G8B8:
            case s_A8B8G8R8:
                return std::size_t(width) * height * 4;
            default:
                return 0;
            }
        }

        // where texel (x, y) of a swizzled surface lies: the bits of both coordinates interleaved while both have more
        std::size_t swizzled(std::uint32_t x, std::uint32_t y, std::uint32_t width, std::uint32_t height)
        {
            std::size_t result = 0;
            for (std::uint32_t bit = 1, out = 0; bit < width || bit < height; bit <<= 1)
            {
                if (bit < width)
                    result |= std::size_t((x & bit) != 0) << out++;
                if (bit < height)
                    result |= std::size_t((y & bit) != 0) << out++;
            }
            return result;
        }

        std::string safeName(std::string_view name)
        {
            std::string result;
            for (const char c : name)
                if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126)
                    return {};
                else
                    result += std::strchr("<>:\"/\\|?*", c) ? '_' : c;
            while (!result.empty() && (result.back() == '.' || result.back() == ' ')) result.pop_back();
            return result;
        }

        struct Listing
        {
            std::vector<std::pair<std::string, bool>> Children;
        };

        void list(const blackout::DiscDirectory& disc, const std::string& folder, int depth, std::vector<std::string>& containers)
        {
            Listing listing;
            disc.visit(folder.c_str(), &listing, [](void* context, const char* name, bool directory)
            {
                static_cast<Listing*>(context)->Children.emplace_back(name, directory);
            });
            std::ranges::sort(listing.Children);
            for (const auto& [child, directory] : listing.Children)
            {
                const auto path = folder.empty() ? child : folder + '/' + child;
                if (directory)
                {
                    if (depth < 8)
                        list(disc, path, depth + 1, containers);
                }
                else if (const auto name = lower(child); name.ends_with(".bin") || name.ends_with(".db"))
                    containers.push_back(path);
            }
        }
    }

    struct Catalog::Record
    {
        Entry Texture; // without paths
        std::string Base;
    };

    const std::vector<Catalog::Entry>& Catalog::entries(const blackout::ModAPI& api)
    {
        std::call_once(m_Built, [&]
        {
            build(api);
        });
        return m_Entries;
    }

    const Catalog::Entry* Catalog::find(std::uint64_t key) const
    {
        const auto found = m_Keys.find(key);
        return found == m_Keys.end() ? nullptr : &m_Entries[found->second];
    }

    std::vector<std::uint64_t> Catalog::resolve(std::string_view target) const
    {
        const auto name = lower(target);
        const auto& map = name.find('/') == name.npos ? m_Names : m_Paths;
        // a path without a folder is also a path, such as a texture at the root
        if (const auto found = m_Paths.find(name); found != m_Paths.end())
            return found->second;
        const auto found = map.find(name);
        return found == map.end() ? std::vector<std::uint64_t>{} : found->second;
    }

    void Catalog::build(const blackout::ModAPI& api)
    {
        blackout::ServiceRef<blackout::DiscDirectory> disc(api, blackout::DiscDirectoryService);
        if (!disc)
        {
            api.log("Textures: the host cannot list the disc, so textures keep their keys as names");
            return;
        }
        list(*disc, {}, 0, m_Containers);
        std::vector<Record> records;
        MaterialUsage usage;
        for (std::uint32_t i = 0; i < m_Containers.size(); ++i) scan(api, i, records, usage);
        name(records);
        const auto roles = usage.resolve();
        for (auto& entry : m_Entries)
        {
            for (const auto& path : entry.Paths) entry.Names.push_back(path.c_str());
            if (const auto found = roles.find(entry.Key); found != roles.end())
                entry.Roles = found->second;
        }
        {
            std::lock_guard lock(m_Mutex);
            m_Bytes = {};
            m_Held = ~0u;
        }
        const auto message = "Textures: " + std::to_string(m_Entries.size()) + " distinct textures on the disc";
        api.log(message.c_str());
    }

    void Catalog::scan(const blackout::ModAPI& api, std::uint32_t container, std::vector<Record>& records, MaterialUsage& usage)
    {
        blackout::ServiceRef<blackout::DiscReader> reader(api, blackout::DiscReaderService);
        if (!reader)
            return;

        struct Context
        {
            std::uint32_t Container;
            std::vector<Record>& Records;
            MaterialUsage& Usage;
            std::string_view Path;
            std::string Folder;
        } context{ container, records, usage, m_Containers[container], {} };

        if (const auto end = m_Containers[container].rfind('/'); end != std::string::npos)
            context.Folder = m_Containers[container].substr(0, end + 1);
        reader->visit(m_Containers[container].c_str(), s_MaximumContainer, &context, [](void* target, const std::uint8_t* bytes, std::uint32_t size)
        {
            auto& context = *static_cast<Context*>(target);
            std::vector<MaterialUsage::Texture> found;
            for (std::size_t at = 0; at + s_Header <= size; at += 4)
            {
                const auto* header = bytes + at;
                if (word(header) != s_Common)
                    continue;
                const auto data = word(header + 4), packed = word(header + 12);
                const auto format = packed >> 8 & 0xff;
                const auto width = word(header + 0x38), height = word(header + 0x3c);
                if (word(header + 0x34) != format || !std::has_single_bit(width) || !std::has_single_bit(height) || width > 4096 || height > 4096 ||
                    width != 1u << (packed >> 20 & 15) || height != 1u << (packed >> 24 & 15))
                    continue;
                const auto length = levelBytes(format, width, height);
                const auto palette = format == s_P8 ? word(header + 0x14) : 0;
                if (!length || data < s_Header || at + data + length > size || (format == s_P8 && (palette < s_Header || at + palette + s_PaletteBytes > size)))
                    continue;
                const auto* text = reinterpret_cast<const char*>(header + s_NameAt);
                const auto name = safeName({ text, strnlen(text, s_NameSize) });
                if (name.empty())
                    continue;
                std::uint32_t colours[256];
                if (palette)
                    std::memcpy(colours, header + palette, s_PaletteBytes);
                const blackout::GuestTexture texture{ format, width, height, packed >> 16 & 15, header + data, length, palette ? colours : nullptr };
                const auto key = blackout::textureKey(texture);
                context.Records.push_back({ { key, format, width, height, texture.Levels, context.Container, std::uint32_t(at + data), palette ? std::uint32_t(at + palette) : 0, {}, {}, 0 }, context.Folder + name });
                found.push_back({ std::uint32_t(at), key, std::string(text, strnlen(text, s_NameSize)) });
            }
            context.Usage.add(context.Path, { bytes, size }, found);
            return true;
        });
    }

    void Catalog::name(std::vector<Record>& records)
    {
        // a name shared by different contents takes each content's key after it
        std::map<std::string, std::set<std::uint64_t>> used;
        for (const auto& record : records) used[lower(record.Base)].insert(record.Texture.Key);
        std::set<std::string> taken;
        for (auto& record : records)
        {
            auto path = record.Base;
            if (used[lower(record.Base)].size() > 1)
            {
                char suffix[20];
                std::snprintf(suffix, sizeof(suffix), ".%016llx", static_cast<unsigned long long>(record.Texture.Key));
                path += suffix;
            }
            const auto [found, added] = m_Keys.try_emplace(record.Texture.Key, m_Entries.size());
            if (added)
                m_Entries.push_back(std::move(record.Texture));
            if (!taken.insert(lower(path)).second)
                continue;
            m_Entries[found->second].Paths.push_back(path);
            const auto key = m_Entries[found->second].Key;
            m_Paths[lower(path)].push_back(key);
            // the name without a key stands for every content that shares it
            if (path != record.Base)
                if (auto& shared = m_Paths[lower(record.Base)]; std::ranges::find(shared, key) == shared.end())
                    shared.push_back(key);
            const auto slash = record.Base.rfind('/');
            auto& named = m_Names[lower(slash == std::string::npos ? record.Base : record.Base.substr(slash + 1))];
            if (std::ranges::find(named, key) == named.end())
                named.push_back(key);
        }
    }

    bool Catalog::read(const blackout::ModAPI& api, const Entry& entry, Image& image)
    {
        std::lock_guard lock(m_Mutex);
        if (m_Held != entry.Container)
        {
            m_Held = ~0u;
            blackout::ServiceRef<blackout::DiscReader> reader(api, blackout::DiscReaderService);
            if (!reader || !reader->visit(m_Containers[entry.Container].c_str(), s_MaximumContainer, &m_Bytes, [](void* target, const std::uint8_t* bytes, std::uint32_t size)
            {
                static_cast<std::vector<std::uint8_t>*>(target)->assign(bytes, bytes + size);
                return true;
            }))
                return false;
            m_Held = entry.Container;
        }
        const auto length = levelBytes(entry.Format, entry.Width, entry.Height);
        if (entry.Data + length > m_Bytes.size() || (entry.Palette && entry.Palette + s_PaletteBytes > m_Bytes.size()))
            return false;
        const auto* data = m_Bytes.data() + entry.Data;
        if (entry.Format == s_DXT1 || entry.Format == s_DXT3 || entry.Format == s_DXT5)
        {
            // block compressed textures are stored in rows of blocks
            if (entry.Width < 4 || entry.Height < 4)
                return false;
            const auto format = entry.Format == s_DXT1 ? format::BC1 : entry.Format == s_DXT3 ? format::BC2
                                                                                              : format::BC3;
            image.reset(format, entry.Width, entry.Height);
            std::memcpy(image.addLevel(), data, length);
            return image.decode();
        }
        image.reset(format::BGRA8, entry.Width, entry.Height);
        auto* out = image.addLevel();
        for (std::uint32_t y = 0; y < entry.Height; ++y)
            for (std::uint32_t x = 0; x < entry.Width; ++x, out += 4)
            {
                const auto texel = swizzled(x, y, entry.Width, entry.Height);
                const auto* from = entry.Format == s_P8 ? m_Bytes.data() + entry.Palette + data[texel] * 4 : data + texel * 4;
                std::memcpy(out, from, 4);
                if (entry.Format == s_A8B8G8R8)
                    std::swap(out[0], out[2]);
            }
        return true;
    }
}
