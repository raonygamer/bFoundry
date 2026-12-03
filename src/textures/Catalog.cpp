#include "Catalog.hpp"
#include "DiscTexture.hpp"
#include <algorithm>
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
        constexpr std::uint32_t s_MaximumContainer = 64u << 20;

        std::string lower(std::string_view text)
        {
            std::string result(text);
            std::ranges::transform(result, result.begin(), [](char c)
            {
                return c >= 'A' && c <= 'Z' ? char(c + 32) : c;
            });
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
            const std::span container{ bytes, size };
            for (std::size_t at = 0; at < size; at += 4)
            {
                const auto header = discTextureAt(container, at);
                if (!header)
                    continue;
                const auto name = safeName(header->Name);
                if (name.empty())
                    continue;
                std::uint32_t colours[256];
                if (header->Palette)
                    std::memcpy(colours, bytes + header->Palette, sizeof(colours));
                const blackout::GuestTexture texture{ header->Format, header->Width, header->Height, header->Levels, bytes + header->Data, header->DataBytes, header->Palette ? colours : nullptr };
                const auto key = blackout::textureKey(texture);
                context.Records.push_back({ { key, header->Format, header->Width, header->Height, texture.Levels, context.Container, std::uint32_t(at), {}, {}, 0 }, context.Folder + name });
                found.push_back({ std::uint32_t(at), key, std::string(header->Name) });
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
        const auto texture = discTextureAt(m_Bytes, entry.Header);
        // level 0 alone, decoded: replacements and previews of the catalog start from it
        return texture && readDiscTexture(m_Bytes, *texture, 1, image) && image.decode();
    }
}
