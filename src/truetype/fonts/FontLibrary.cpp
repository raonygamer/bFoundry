#include "FontLibrary.hpp"
#include <algorithm>

namespace fonts
{
    FontLibrary& FontLibrary::instance()
    {
        static FontLibrary s_Library;
        return s_Library;
    }

    bool FontLibrary::start(const blackout::ModAPI&, const std::filesystem::path& directory)
    {
        if (!m_Engine.initialize())
            return false;
        m_Builtins = m_Next++;
        m_Clients.emplace(m_Builtins, Client{ "blackout-truetype", directory });
        return true;
    }

    void FontLibrary::setRetail(std::size_t slot, const std::shared_ptr<FontFace>& face)
    {
        const char* name = slot == 0 ? blackout::BigFont : blackout::SmallFont;
        std::lock_guard lock(m_Mutex);
        auto it = m_Names.find(name);
        if (it != m_Names.end())
        {
            auto& current = m_Faces.at(it->second);
            current.Face = face;
        }
        else if (face)
        {
            const auto id = m_Next++;
            m_Faces.emplace(id, RegisteredFace{ m_Builtins, name, face });
            m_Names.emplace(name, id);
        }
    }

    void FontLibrary::stop()
    {
        std::lock_guard lock(m_Mutex);
        m_Layouts.clear();
        m_Faces.clear();
        m_Names.clear();
        m_Clients.clear();
    }

    blackout::FontClient FontLibrary::attach(const blackout::ModAPI& owner)
    {
        if (!owner.ID || !owner.Directory)
            return 0;
        auto client = std::make_unique<blackout::FontClient>();
        {
            std::lock_guard lock(m_Mutex);
            *client = m_Next++;
            m_Clients.emplace(*client, Client{ owner.ID, std::filesystem::path(reinterpret_cast<const char8_t*>(owner.Directory)) });
        }
        auto id = *client;
        if (!owner.trackRegistration(blackout::FontsService, client.get(), [](void* p)
        {
            std::unique_ptr<blackout::FontClient> token(static_cast<blackout::FontClient*>(p));
            instance().detach(*token);
        }))
        {
            detach(id);
            return 0;
        }
        client.release();
        return id;
    }

    void FontLibrary::detach(blackout::FontClient client)
    {
        std::lock_guard lock(m_Mutex);
        m_Clients.erase(client);
        std::erase_if(m_Layouts, [&](const auto& kv)
        {
            return kv.second.Owner == client;
        });
        std::erase_if(m_Faces, [&](const auto& kv)
        {
            if (kv.second.Owner != client)
                return false;
            m_Names.erase(kv.second.Name);
            return true;
        });
    }

    blackout::FontID FontLibrary::insert(blackout::FontClient client, const char* name, std::shared_ptr<FontFace> face)
    {
        if (!face || !name || !*name)
            return 0;
        const std::string_view local(name);
        if (local.size() > 128 || local.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_.") != std::string_view::npos)
            return 0;
        std::lock_guard lock(m_Mutex);
        auto owner = m_Clients.find(client);
        if (owner == m_Clients.end())
            return 0;
        auto scoped = owner->second.ID + ":" + name;
        if (m_Names.contains(scoped))
            return 0;
        const auto id = m_Next++;
        m_Faces.emplace(id, RegisteredFace{ client, scoped, std::move(face) });
        try
        {
            m_Names.emplace(std::move(scoped), id);
        }
        catch (...)
        {
            m_Faces.erase(id);
            throw;
        }
        return id;
    }

    blackout::FontID FontLibrary::file(blackout::FontClient client, const char* name, const char* filename, std::uint32_t index, bool asset)
    {
        if (!filename || !*filename)
            return 0;
        auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(filename));
        if (asset)
        {
            std::filesystem::path root;
            {
                std::lock_guard lock(m_Mutex);
                auto it = m_Clients.find(client);
                if (it == m_Clients.end())
                    return 0;
                root = it->second.Directory;
            }
            if (path.is_absolute() || path.has_root_name() || path.has_root_directory())
                return 0;
            std::error_code error;
            root = std::filesystem::canonical(root, error);
            if (error)
                return 0;
            path = std::filesystem::canonical(root / path, error);
            if (error)
                return 0;
            auto relative = path.lexically_relative(root);
            if (relative.empty() || *relative.begin() == "..")
                return 0;
        }
        else
            path = std::filesystem::absolute(path);
        return insert(client, name, m_Engine.fromFile(path, index));
    }

    blackout::FontID FontLibrary::memory(blackout::FontClient client, const char* name, const void* bytes, std::size_t size, std::uint32_t index)
    {
        return insert(client, name, m_Engine.fromMemory(bytes, size, index));
    }

    bool FontLibrary::remove(blackout::FontClient client, blackout::FontID id)
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Faces.find(id);
        if (it == m_Faces.end() || it->second.Owner != client)
            return false;
        m_Names.erase(it->second.Name);
        m_Faces.erase(it);
        return true;
    }

    blackout::FontID FontLibrary::find(std::string_view name) const
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Names.find(name);
        return it == m_Names.end() || !m_Faces.at(it->second).Face ? 0 : it->second;
    }

    std::shared_ptr<FontFace> FontLibrary::face(blackout::FontID id) const
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Faces.find(id);
        return it == m_Faces.end() ? nullptr : it->second.Face;
    }

    blackout::TextLayoutID FontLibrary::layout(blackout::FontClient client, std::string_view utf8, const blackout::TextLayoutOptions& options)
    {
        auto fallback = face(options.Fallback);
        if (options.Fallback && !fallback)
            return 0;
        auto shaped = TextLayout::create(m_Engine, face(options.Font), std::move(fallback), utf8, options);
        if (!shaped)
            return 0;
        std::lock_guard lock(m_Mutex);
        if (!m_Clients.contains(client))
            return 0;
        auto id = m_Next++;
        m_Layouts.emplace(id, RegisteredLayout{ client, std::move(shaped) });
        return id;
    }

    std::shared_ptr<TextLayout> FontLibrary::text(blackout::TextLayoutID id) const
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Layouts.find(id);
        return it == m_Layouts.end() ? nullptr : it->second.Layout;
    }

    bool FontLibrary::release(blackout::FontClient client, blackout::TextLayoutID id)
    {
        std::lock_guard lock(m_Mutex);
        auto it = m_Layouts.find(id);
        if (it == m_Layouts.end() || it->second.Owner != client)
            return false;
        m_Layouts.erase(it);
        return true;
    }
}
