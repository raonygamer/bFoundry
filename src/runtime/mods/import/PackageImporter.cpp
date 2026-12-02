#include "PackageImporter.hpp"
#include "ZIPReader.hpp"
#include "runtime/mods/lifecycle/ActivationPolicy.hpp"
#include "runtime/mods/manifest/DependencyOrder.hpp"
#include "runtime/mods/manifest/ModIndex.hpp"
#include <algorithm>
#include <cctype>
#include <random>
#include <stdexcept>

namespace mods
{
    namespace fs = std::filesystem;

    namespace
    {
        std::string extension(const fs::path& path)
        {
            auto ext = path.extension().string();
            std::ranges::transform(ext, ext.begin(), [](unsigned char c)
            {
                return char(std::tolower(c));
            });
            return ext;
        }

        ModDiscovery::Packages installed(const fs::path& root, const ModPreferences& preferences)
        {
            return ModDiscovery::discover(root / "bundled", root, [](const fs::path&, const std::string&)
            {
            }, preferences.versions());
        }

        struct Selection
        {
            LoadPlan Plan;
            std::set<std::string> Enabled;
        };

        Selection resolve(const ModDiscovery::Packages& packages, const ModPreferences& preferences)
        {
            ModIndex index;
            std::map<std::string, Manifest> manifests;
            std::map<std::string, const Manifest*> valid;
            for (const auto& [id, package] : packages)
            {
                index.add(package.Info);
                if (package.Error.empty())
                    manifests.emplace(id, package.Info);
            }
            for (auto& [id, mod] : manifests)
            {
                if (index.ambiguous(mod.ID))
                    continue;
                index.resolveDependencies(mod);
                valid.emplace(id, &mod);
            }
            auto loadOrder = plan(valid);
            auto enabled = ActivationPolicy::selected(loadOrder, valid, preferences);
            return { std::move(loadOrder), std::move(enabled) };
        }
    }

    PackageImport::PackageImport(const fs::path& root) :
        m_Root(root)
    {
        fs::create_directories(root);
        do
        {
            m_Stage = root / (".import-" + std::to_string(std::random_device{}()));
        }
        while (!fs::create_directory(m_Stage));
    }

    PackageImport::~PackageImport()
    {
        std::error_code ec;
        fs::remove_all(m_Stage, ec);
    }

    std::unique_ptr<PackageImport> PackageImport::prepare(const fs::path& file, const fs::path& root, const ModPreferences& preferences)
    {
        auto session = std::unique_ptr<PackageImport>(new PackageImport(root));
        session->m_Current = installed(root, preferences);
        if (extension(file) == ".bmod")
            session->stage(file);
        else if (extension(file) == ".bpack")
        {
            ZIPReader pack(file);
            for (unsigned i = 0; i < pack.count(); ++i)
            {
                auto name = pack.path(i);
                if (pack.directory(i))
                    continue;
                if (extension(name) != ".bmod")
                    throw std::runtime_error("Expected .bmod in pack");
                const auto nested = session->m_Stage / "entry.bmod";
                pack.extract(i, nested, session->m_Remaining);
                session->stage(nested);
                fs::remove(nested);
            }
        }
        else
            throw std::runtime_error("Choose a .bmod or .bpack file");
        if (session->m_UUIDs.empty())
            throw std::runtime_error("Package contains no mods");
        session->compare(preferences);
        if (extension(file) == ".bpack" && !session->m_Items.empty())
            session->m_Replace = true;
        return session;
    }

    void PackageImport::stage(const fs::path& file)
    {
        auto directory = m_Stage / std::to_string(m_UUIDs.size());
        fs::create_directory(directory);
        ZIPReader zip(file);
        if (zip.count() > 100000)
            throw std::runtime_error("Too many archive entries");
        unsigned manifest = zip.count();
        bool dll = false;
        for (unsigned i = 0; i < zip.count(); ++i)
        {
            auto path = zip.path(i);
            if (zip.directory(i))
                continue;
            if (path == "mod.json")
            {
                if (manifest != zip.count())
                    throw std::runtime_error("Duplicate mod.json");
                manifest = i;
            }
            if (path == "mod.dll")
                dll = true;
        }
        if (manifest == zip.count() || !dll)
            throw std::runtime_error("A .bmod needs mod.json and mod.dll");
        zip.extract(manifest, directory / "mod.json", m_Remaining);
        auto info = readManifest(directory / "mod.json");
        if (!m_UUIDs.insert(info.UUID).second || (!info.ID.empty() && !m_IDs.insert(info.ID).second))
            throw std::runtime_error("Duplicate mod in package");
        for (const auto& [uuid, installed] : m_Current)
            if ((uuid == info.UUID && installed.Info.ID != info.ID) || (uuid != info.UUID && !info.ID.empty() && installed.Info.ID == info.ID))
                throw std::runtime_error("Conflicting mod identity: " + info.Name);
        const auto current = m_Current.find(info.UUID);
        if (current != m_Current.end() && current->second.Info.Version == info.Version && current->second.Error.empty())
            return;
        // Re-select an intact version that is already installed, including a bundled copy.
        for (const auto& root : { m_Root / "bundled", m_Root })
        {
            if (!fs::exists(root))
                continue;
            for (const auto& entry : fs::directory_iterator(root))
            {
                if (!fs::is_regular_file(entry.path() / "mod.dll") || !fs::is_regular_file(entry.path() / "mod.json"))
                    continue;
                Manifest old;
                try
                {
                    old = readManifest(entry.path() / "mod.json");
                }
                catch (const std::exception&)
                {
                    continue;
                }
                if (old.UUID == info.UUID && old.ID == info.ID && old.Version == info.Version)
                {
                    m_Items.push_back({ std::move(old), {}, entry.path() });
                    return;
                }
            }
        }
        for (unsigned i = 0; i < zip.count(); ++i)
        {
            if (i == manifest)
                continue;
            auto dest = directory / zip.path(i);
            if (zip.directory(i))
                fs::create_directories(dest);
            else
                zip.extract(i, dest, m_Remaining);
        }
        auto target = m_Root / (info.UUID + "@" + info.VersionText);
        m_Items.push_back({ std::move(info), directory, target });
    }

    void PackageImport::compare(const ModPreferences& preferences)
    {
        m_Pins = preferences.versions();
        auto next = m_Current;
        for (const auto& item : m_Items)
        {
            const auto& info = item.Info;
            auto at = m_Current.find(info.UUID);
            if (at != m_Current.end())
            {
                m_Replace = true;
                const auto& old = at->second.Info;
                const bool downgrade = info.Version < old.Version;
                m_Summary.push_back(std::string(downgrade ? "Downgrade " : "Update ") + info.Name);
                m_Summary.push_back(old.VersionText + " > " + info.VersionText);
                if (downgrade || m_Pins.contains(info.UUID))
                    m_Pins[info.UUID] = info.VersionText;
            }
            else
                m_Summary.push_back("Install " + info.Name + " " + info.VersionText);
            next[info.UUID] = { info, item.Target, {} };
            if (at != m_Current.end())
                next.at(info.UUID).Info.AlwaysActive |= at->second.Info.AlwaysActive;
        }
        if (m_Items.empty())
            return;
        auto before = resolve(m_Current, preferences), after = resolve(next, preferences);
        std::vector<std::string> warnings;
        for (const auto& uuid : before.Plan.Order)
        {
            if (std::ranges::find(after.Plan.Order, uuid) != after.Plan.Order.end())
                continue;
            const auto& mod = next.at(uuid).Info;
            if (mod.AlwaysActive)
                throw std::runtime_error("Incompatible with always-active mod: " + mod.Name);
            if (before.Enabled.contains(uuid))
            {
                m_Disable.insert(uuid);
                warnings.push_back("Will disable " + mod.Name);
            }
        }
        m_Summary.insert(m_Summary.begin(), warnings.begin(), warnings.end());
        for (const auto& item : m_Items)
            if (item.Info.AlwaysActive && !std::ranges::count(after.Plan.Order, item.Info.UUID))
                throw std::runtime_error("Missing dependency for " + item.Info.Name);
    }

    unsigned PackageImport::commit(ModPreferences& preferences)
    {
        if (m_Committed || m_Items.empty())
            return 0;
        // Re-evaluate the entire preview if another install or preference changed while the dialog was open.
        auto live = installed(m_Root, preferences);
        if (live.size() != m_Current.size() || !std::ranges::equal(live, m_Current, [](const auto& a, const auto& b)
        {
            return a.first == b.first && a.second.Directory == b.second.Directory && a.second.Info.VersionText == b.second.Info.VersionText && a.second.Error == b.second.Error;
        }))
            throw std::runtime_error("Installed mods changed. Import again.");
        m_Current = std::move(live);
        const auto summary = m_Summary;
        m_Summary.clear();
        m_Disable.clear();
        compare(preferences);
        if (summary != m_Summary)
            throw std::runtime_error("Mod choices changed. Import again.");
        std::vector<const Item*> installed;
        installed.reserve(m_Items.size());
        try
        {
            for (const auto& item : m_Items)
            {
                if (item.Staged.empty())
                    continue;
                if (fs::exists(item.Target))
                    throw std::runtime_error("Package destination is occupied");
                fs::rename(item.Staged, item.Target);
                installed.push_back(&item);
            }
            if ((!m_Disable.empty() || m_Pins != preferences.versions()) && !preferences.save(m_Disable, false, m_Pins))
                throw std::runtime_error("Could not save mod choices");
        }
        catch (...)
        {
            for (auto item : installed) fs::rename(item->Target, item->Staged);
            throw;
        }
        m_Committed = true;
        return static_cast<unsigned>(m_Items.size());
    }
}
