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
        /// Normalizes a package suffix.
        ///
        /// @param path Archive filename.
        /// @return Lowercase extension including its dot, empty without one.
        std::string Extension(const fs::path& path)
        {
            std::string text = path.extension().string();
            std::ranges::transform(text, text.begin(), [](unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return text;
        }

        /// Computes the startup selection without starting mods.
        ///
        /// @param installed Selected installations by identity.
        /// @param runtime Runtime provider for dependencies.
        /// @param preferences Activation choices to apply.
        /// @return UUIDs appearing in the load plan.
        std::set<std::string> Loading(const std::map<std::string, InstalledMod>& installed, const Manifest& runtime, const ModPreferences& preferences)
        {
            std::set<std::string> uuids;
            for (const InstalledMod* mod : LoadOrder::Plan(installed, runtime, preferences).Order)
            {
                uuids.insert(mod->Info.UUID);
            }
            return uuids;
        }

        /// Detects changes to package selection between preview and commit.
        ///
        /// @param left Fresh discovery results.
        /// @param right Snapshot used for the preview.
        /// @return True for matching UUIDs, directories and exact version strings.
        bool SameInstall(const std::map<std::string, InstalledMod>& left, const std::map<std::string, InstalledMod>& right)
        {
            return std::ranges::equal(left, right, [](const auto& a, const auto& b)
            {
                return a.first == b.first && a.second.Directory == b.second.Directory && a.second.Info.VersionText == b.second.Info.VersionText;
            });
        }
    }

    PackageImport::PackageImport(const std::filesystem::path& modsFolder, const Manifest& ownManifest) :
        mods(modsFolder),
        runtime(ownManifest)
    {
        fs::create_directories(modsFolder);
        std::random_device random;
        do
        {
            stage = modsFolder / (".import-" + std::to_string(random()));
        }
        while (!fs::create_directory(stage));
    }

    PackageImport::~PackageImport()
    {
        std::error_code error;
        fs::remove_all(stage, error);
    }

    std::unique_ptr<PackageImport> PackageImport::Prepare(const fs::path& file, const fs::path& mods, const Manifest& runtime, const ModPreferences& preferences)
    {
        std::unique_ptr<PackageImport> session(new PackageImport(mods, runtime));
        session->current = ModDiscovery::Find(mods, runtime, preferences);
        const std::string kind = Extension(file);
        if (kind == ".bmod")
        {
            session->Stage(file);
        }
        else if (kind == ".bpack")
        {
            ZIPReader pack(file);
            for (std::uint32_t index = 0; index < pack.GetCount(); ++index)
            {
                if (pack.IsDirectory(index))
                {
                    continue;
                }
                if (Extension(pack.Path(index)) != ".bmod")
                {
                    throw std::runtime_error("Expected .bmod in pack");
                }
                const fs::path nested = session->stage / "entry.bmod";
                pack.Extract(index, nested, session->remaining);
                session->Stage(nested);
                fs::remove(nested);
            }
        }
        else
        {
            throw std::runtime_error("Choose a .bmod or .bpack file");
        }
        if (session->uuids.empty())
        {
            throw std::runtime_error("Package contains no mods");
        }
        session->Compare(preferences);
        if (kind == ".bpack" && !session->items.empty())
        {
            session->confirm = true;
        }
        return session;
    }

    void PackageImport::Stage(const fs::path& archive)
    {
        const fs::path folder = stage / std::to_string(uuids.size());
        fs::create_directory(folder);
        ZIPReader zip(archive);
        if (zip.GetCount() > 100000)
        {
            throw std::runtime_error("Too many archive entries");
        }
        std::uint32_t manifest = zip.GetCount();
        for (std::uint32_t index = 0; index < zip.GetCount(); ++index)
        {
            if (!zip.IsDirectory(index) && zip.Path(index) == "mod.json")
            {
                if (manifest != zip.GetCount())
                {
                    throw std::runtime_error("Duplicate mod.json");
                }
                manifest = index;
            }
        }
        if (manifest == zip.GetCount())
        {
            throw std::runtime_error("A .bmod needs mod.json");
        }
        zip.Extract(manifest, folder / "mod.json", remaining);
        std::expected<Manifest, std::string> read = Manifest::Read(folder / "mod.json");
        if (!read)
        {
            throw std::runtime_error("Invalid mod.json: " + read.error());
        }
        Manifest info = std::move(*read);
        const std::optional<std::string> executable = info.GetExecutable();
        if (!executable)
        {
            throw std::runtime_error(info.Name + " is not built for this system");
        }
        if (info.IsRuntime)
        {
            throw std::runtime_error("The runtime is not imported as a mod");
        }
        if (!uuids.insert(info.UUID).second || (!info.ID.empty() && !ids.insert(info.ID).second))
        {
            throw std::runtime_error("Duplicate mod in package");
        }
        for (const auto& [uuid, installed] : current)
        {
            if ((uuid == info.UUID && installed.Info.ID != info.ID) || (uuid != info.UUID && !info.ID.empty() && installed.Info.ID == info.ID))
            {
                throw std::runtime_error("Conflicting mod identity: " + info.Name);
            }
        }
        if (const auto existing = current.find(info.UUID); existing != current.end() && existing->second.Info.VersionText == info.VersionText)
        {
            return;
        }
        // A version already installed, a bundled copy too, is chosen again rather than
        // installed twice.
        for (const fs::path& root : { mods / "bundled", mods })
        {
            std::error_code error;
            for (fs::directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error))
            {
                const std::expected<Manifest, std::string> old = Manifest::Read(entry->path() / "mod.json");
                if (old && old->UUID == info.UUID && old->ID == info.ID && old->VersionText == info.VersionText && fs::is_regular_file(entry->path() / *executable))
                {
                    items.push_back({ *old, {}, entry->path() });
                    return;
                }
            }
        }
        bool library = false;
        for (std::uint32_t index = 0; index < zip.GetCount(); ++index)
        {
            if (index == manifest)
            {
                continue;
            }
            const fs::path relative = zip.Path(index);
#ifdef __ANDROID__
            // A universal pack also carries desktop inference workers and DLLs.
            if (relative != fs::path(*executable) && (relative.generic_string().starts_with("lib/linux/") || relative.generic_string().starts_with("lib/windows/")))
            {
                continue;
            }
#endif
            if (zip.IsDirectory(index))
            {
                fs::create_directories(folder / relative);
                continue;
            }
            library |= relative == fs::path(*executable);
            zip.Extract(index, folder / relative, remaining);
#ifdef __ANDROID__
            if (relative == fs::path(*executable))
            {
                fs::permissions(folder / relative, fs::perms::owner_read);
            }
#endif
        }
        if (!library)
        {
            throw std::runtime_error("A .bmod needs the library its mod.json names");
        }
        const fs::path target = mods / (info.UUID + "@" + info.VersionText);
        items.push_back({ std::move(info), folder, target });
    }

    void PackageImport::Compare(const ModPreferences& preferences)
    {
        chosen = preferences;
        std::map<std::string, InstalledMod> next = current;
        for (const Item& item : items)
        {
            const Manifest& info = item.Info;
            const auto existing = current.find(info.UUID);
            if (existing != current.end())
            {
                confirm = true;
                const Manifest& old = existing->second.Info;
                const bool downgrade = info.Version < old.Version;
                summary.push_back((downgrade ? "Downgrade " : "Update ") + info.Name);
                summary.push_back(old.VersionText + " > " + info.VersionText);
                if (downgrade || preferences.PinnedVersion(info.UUID))
                {
                    chosen.Pin(info.UUID, info.VersionText);
                }
            }
            else
            {
                summary.push_back("Install " + info.Name + " " + info.VersionText);
            }
            InstalledMod installed = { info, item.Target, item.Target / *info.GetExecutable(), false };
            if (existing != current.end())
            {
                installed.Info.AlwaysActive |= existing->second.Info.AlwaysActive;
            }
            next[info.UUID] = std::move(installed);
        }
        if (items.empty())
        {
            return;
        }
        const std::set<std::string> before = Loading(current, runtime, preferences);
        const std::set<std::string> after = Loading(next, runtime, chosen);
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
            chosen.SetEnabled(uuid, false);
            warnings.push_back("Will disable " + mod.Name);
        }
        summary.insert(summary.begin(), warnings.begin(), warnings.end());
        for (const Item& item : items)
        {
            if (item.Info.AlwaysActive && !after.contains(item.Info.UUID))
            {
                throw std::runtime_error("Missing dependency for " + item.Info.Name);
            }
        }
    }

    std::uint32_t PackageImport::Commit(ModPreferences& preferences)
    {
        if (committed || items.empty())
        {
            return 0;
        }
        // Read again where another import or a choice changed what it was read against.
        std::map<std::string, InstalledMod> live = ModDiscovery::Find(mods, runtime, preferences);
        if (!SameInstall(live, current))
        {
            throw std::runtime_error("Installed mods changed. Import again.");
        }
        const std::vector<std::string> previousSummary = std::move(summary);
        summary.clear();
        Compare(preferences);
        if (previousSummary != summary)
        {
            throw std::runtime_error("Mod choices changed. Import again.");
        }
        std::vector<const Item*> moved;
        try
        {
            for (const Item& item : items)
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
            if (!(chosen == preferences) && !chosen.Save(mods))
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
        preferences = chosen;
        committed = true;
        return static_cast<std::uint32_t>(items.size());
    }
}
