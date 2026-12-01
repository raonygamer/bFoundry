#include "MovieReplacements.hpp"
#include <algorithm>
#include <memory>

namespace cinematics
{
    MovieReplacements& MovieReplacements::instance()
    {
        static MovieReplacements s_Movies;
        return s_Movies;
    }

    std::string MovieReplacements::moviePath(std::string_view path)
    {
        std::string key(path);
        for (auto& c : key)
        {
            if (c == '\\')
                c = '/';
            else if (c >= 'A' && c <= 'Z')
                c += 'a' - 'A';
        }
        if (!key.starts_with("d:/videos/") || !key.ends_with(".xmv") || key.size() <= sizeof("d:/videos/.xmv") - 1)
            return {};
        return key;
    }

    MovieReplacements::Registration::~Registration()
    {
        std::lock_guard lock(Catalog.m_Mutex);
        Catalog.m_Entries.erase(Entry);
    }

    blackout::Handle MovieReplacements::add(const blackout::ModAPI& owner, const char* movie, const char* asset, int priority)
    {
        if (!owner.ID || !owner.Directory || !movie || !asset)
            return 0;
        auto key = moviePath(movie);
        const auto relative = std::filesystem::path(reinterpret_cast<const char8_t*>(asset));
        if (key.empty() || relative.has_root_path() || relative.empty() || *relative.begin() != L"assets")
            return 0;
        const auto directory = std::filesystem::path(reinterpret_cast<const char8_t*>(owner.Directory));
        auto root = std::filesystem::canonical(directory / L"assets");
        auto file = std::filesystem::canonical(directory / relative);
        auto tail = file.lexically_relative(root);
        if (tail.empty() || *tail.begin() == L".." || !std::filesystem::is_regular_file(file))
            return 0;

        // Allocate the ticket before publishing its entry. The release callback also rolls back a refused registration.
        std::unique_ptr<Registration> ticket;
        {
            std::lock_guard lock(m_Mutex);
            auto [first, last] = m_Entries.equal_range(key);
            if (std::any_of(first, last, [&](const auto& item)
            {
                return item.second.Owner == owner.ID;
            }))
                return 0;
            ticket.reset(new Registration{ *this, m_Entries.emplace(std::move(key), Entry{ owner.ID, std::move(file), priority }) });
        }
        auto handle = owner.trackRegistration(blackout::CinematicsService, ticket.get(), [](void* value)
        {
            delete static_cast<Registration*>(value);
        });
        if (handle)
            ticket.release();
        return handle;
    }

    std::filesystem::path MovieReplacements::find(std::string_view movie) const
    {
        const auto key = moviePath(movie);
        std::lock_guard lock(m_Mutex);
        const Entry* best{};
        auto [pos, last] = m_Entries.equal_range(key);
        for (; pos != last; ++pos)
        {
            const auto& candidate = pos->second;
            if (!best || candidate.Priority > best->Priority || (candidate.Priority == best->Priority && candidate.Owner < best->Owner))
                best = &candidate;
        }
        return best ? best->Asset : std::filesystem::path{};
    }

    bool MovieReplacements::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::Cinematics s_Service{ [](const blackout::ModAPI& owner, const char* movie, const char* asset, int priority) -> blackout::Handle
        {
            try
            {
                return instance().add(owner, movie, asset, priority);
            }
            catch (...)
            {
                return 0;
            }
        } };
        return api.publishService(blackout::CinematicsService, &s_Service);
    }
}
