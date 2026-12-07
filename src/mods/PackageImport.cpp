#include <foundry/mods/PackageImport.hpp>

#include <foundry/mods/ZIPReader.hpp>

#include <foundry/mods/LoadOrder.hpp>

#include <algorithm>
#include <cctype>
#include <random>
#include <stdexcept>

namespace foundry::mods
{
    namespace fs = std::filesystem;

    namespace
    {
        std::string extension(const fs::path& path)
        {
            std::string text = path.extension().string();
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return text;
        }

        // The mods that would load with installed and preferences, by UUID.
        std::set<std::string> loading(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences)
        {
            std::set<std::string> uuids;
            for (const InstalledMod* mod : LoadOrder::plan(installed, runtime, preferences).Order)
            {
                uuids.insert(mod->Info.UUID);
            }
            return uuids;
        }

        bool sameInstall(const std::map<std::string, InstalledMod>& left, const std::map<std::string, InstalledMod>& right)
        {
            return std::ranges::equal(left, right, [](const auto& a, const auto& b)
            {
                return a.first == b.first && a.second.Directory == b.second.Directory && a.second.Info.VersionText == b.second.Info.VersionText;
            });
        }
    }

    PackageImport::PackageImport(const fs::path& mods, const Manifest& runtime) :
        m_Mods(mods),
        m_Runtime(runtime)
    {
        fs::create_directories(mods);
        std::random_device random;
        do
        {
            m_Stage = mods / (".import-" + std::to_string(random()));
        }
        while (!fs::create_directory(m_Stage));
    }

    PackageImport::~PackageImport()
    {
        std::error_code error;
        fs::remove_all(m_Stage, error);
    }

    std::unique_ptr<PackageImport> PackageImport::prepare(const fs::path& file, const fs::path& mods, const Manifest& runtime, const ModPreferences& preferences)
    {
        std::unique_ptr<PackageImport> session(new PackageImport(mods, runtime));
        session->m_Current = ModDiscovery::find(mods, runtime, preferences);
        const std::string kind = extension(file);
        if (kind == ".bmod")
        {
            session->stage(file);
        }
        else if (kind == ".bpack")
        {
            ZIPReader pack(file);
            for (std::uint32_t index = 0; index < pack.count(); ++index)
            {
                if (pack.directory(index))
                {
                    continue;
                }
                if (extension(pack.path(index)) != ".bmod")
                {
                    throw std::runtime_error("Expected .bmod in pack");
                }
                const fs::path nested = session->m_Stage / "entry.bmod";
                pack.extract(index, nested, session->m_Remaining);
                session->stage(nested);
                fs::remove(nested);
            }
        }
        else
        {
            throw std::runtime_error("Choose a .bmod or .bpack file");
        }
        if (session->m_UUIDs.empty())
        {
            throw std::runtime_error("Package contains no mods");
        }
        session->compare(preferences);
        if (kind == ".bpack" && !session->m_Items.empty())
        {
            session->m_Confirm = true;
        }
        return session;
    }

    void PackageImport::stage(const fs::path& archive)
    {
        const fs::path folder = m_Stage / std::to_string(m_UUIDs.size());
        fs::create_directory(folder);
        ZIPReader zip(archive);
        if (zip.count() > 100000)
        {
            throw std::runtime_error("Too many archive entries");
        }
        std::uint32_t manifest = zip.count();
        for (std::uint32_t index = 0; index < zip.count(); ++index)
        {
            if (!zip.directory(index) && zip.path(index) == "mod.json")
            {
                if (manifest != zip.count())
                {
                    throw std::runtime_error("Duplicate mod.json");
                }
                manifest = index;
            }
        }
        if (manifest == zip.count())
        {
            throw std::runtime_error("A .bmod needs mod.json");
        }
        zip.extract(manifest, folder / "mod.json", m_Remaining);
        std::expected<Manifest, std::string> read = Manifest::read(folder / "mod.json");
        if (!read)
        {
            throw std::runtime_error("Invalid mod.json: " + read.error());
        }
        Manifest info = std::move(*read);
        const std::optional<std::string> executable = info.executable();
        if (!executable)
        {
            throw std::runtime_error(info.Name + " is not built for this system");
        }
        if (info.IsRuntime)
        {
            throw std::runtime_error("The runtime is not imported as a mod");
        }
        if (!m_UUIDs.insert(info.UUID).second || (!info.ID.empty() && !m_IDs.insert(info.ID).second))
        {
            throw std::runtime_error("Duplicate mod in package");
        }
        for (const auto& [uuid, installed] : m_Current)
        {
            if ((uuid == info.UUID && installed.Info.ID != info.ID) || (uuid != info.UUID && !info.ID.empty() && installed.Info.ID == info.ID))
            {
                throw std::runtime_error("Conflicting mod identity: " + info.Name);
            }
        }
        if (const auto current = m_Current.find(info.UUID); current != m_Current.end() && current->second.Info.VersionText == info.VersionText)
        {
            return;
        }
        // A version already installed, a bundled copy too, is chosen again rather than
        // installed twice.
        for (const fs::path& root : { m_Mods / "bundled", m_Mods })
        {
            std::error_code error;
            for (fs::directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
            {
                const std::expected<Manifest, std::string> old = Manifest::read(entry->path() / "mod.json");
                if (old && old->UUID == info.UUID && old->ID == info.ID && old->VersionText == info.VersionText && fs::is_regular_file(entry->path() / *executable))
                {
                    m_Items.push_back({ *old, {}, entry->path() });
                    return;
                }
            }
        }
        bool library = false;
        for (std::uint32_t index = 0; index < zip.count(); ++index)
        {
            if (index == manifest)
            {
                continue;
            }
            const fs::path relative = zip.path(index);
            if (zip.directory(index))
            {
                fs::create_directories(folder / relative);
                continue;
            }
            library |= relative == fs::path(*executable);
            zip.extract(index, folder / relative, m_Remaining);
        }
        if (!library)
        {
            throw std::runtime_error("A .bmod needs the library its mod.json names");
        }
        const fs::path target = m_Mods / (info.UUID + "@" + info.VersionText);
        m_Items.push_back({ std::move(info), folder, target });
    }

    void PackageImport::compare(const ModPreferences& preferences)
    {
        m_Chosen = preferences;
        std::map<std::string, InstalledMod> next = m_Current;
        for (const Item& item : m_Items)
        {
            const Manifest& info = item.Info;
            const auto current = m_Current.find(info.UUID);
            if (current != m_Current.end())
            {
                m_Confirm = true;
                const Manifest& old = current->second.Info;
                const bool downgrade = info.Version < old.Version;
                m_Summary.push_back((downgrade ? "Downgrade " : "Update ") + info.Name);
                m_Summary.push_back(old.VersionText + " > " + info.VersionText);
                if (downgrade || preferences.pinnedVersion(info.UUID))
                {
                    m_Chosen.pin(info.UUID, info.VersionText);
                }
            }
            else
            {
                m_Summary.push_back("Install " + info.Name + " " + info.VersionText);
            }
            InstalledMod installed = { info, item.Target, item.Target / *info.executable(), false };
            if (current != m_Current.end())
            {
                installed.Info.AlwaysActive |= current->second.Info.AlwaysActive;
            }
            next[info.UUID] = std::move(installed);
        }
        if (m_Items.empty())
        {
            return;
        }
        const std::set<std::string> before = loading(m_Current, m_Runtime, preferences);
        const std::set<std::string> after = loading(next, m_Runtime, m_Chosen);
        std::vector<std::string> warnings;
        for (const std::string& uuid : before)
        {
            if (after.contains(uuid))
            {
                continue;
            }
            const Manifest& mod = next.at(uuid).Info;
            if (mod.AlwaysActive)
            {
                throw std::runtime_error("Incompatible with always-active mod: " + mod.Name);
            }
            m_Chosen.setEnabled(uuid, false);
            warnings.push_back("Will disable " + mod.Name);
        }
        m_Summary.insert(m_Summary.begin(), warnings.begin(), warnings.end());
        for (const Item& item : m_Items)
        {
            if (item.Info.AlwaysActive && !after.contains(item.Info.UUID))
            {
                throw std::runtime_error("Missing dependency for " + item.Info.Name);
            }
        }
    }

    std::uint32_t PackageImport::commit(ModPreferences& preferences)
    {
        if (m_Committed || m_Items.empty())
        {
            return 0;
        }
        // Read again where another import or a choice changed what it was read against.
        std::map<std::string, InstalledMod> live = ModDiscovery::find(m_Mods, m_Runtime, preferences);
        if (!sameInstall(live, m_Current))
        {
            throw std::runtime_error("Installed mods changed. Import again.");
        }
        const std::vector<std::string> summary = std::move(m_Summary);
        m_Summary.clear();
        compare(preferences);
        if (summary != m_Summary)
        {
            throw std::runtime_error("Mod choices changed. Import again.");
        }
        std::vector<const Item*> moved;
        try
        {
            for (const Item& item : m_Items)
            {
                if (item.Staged.empty())
                {
                    continue;
                }
                if (fs::exists(item.Target))
                {
                    throw std::runtime_error("Package destination is occupied");
                }
                fs::rename(item.Staged, item.Target);
                moved.push_back(&item);
            }
            if (!(m_Chosen == preferences) && !m_Chosen.save(m_Mods))
            {
                throw std::runtime_error("Could not save mod choices");
            }
        }
        catch (...)
        {
            for (const Item* item : moved)
            {
                std::error_code error;
                fs::rename(item->Target, item->Staged, error);
            }
            throw;
        }
        preferences = m_Chosen;
        m_Committed = true;
        return static_cast<std::uint32_t>(m_Items.size());
    }
}
