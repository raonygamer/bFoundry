#include <foundry/updates/DesktopPackage.hpp>

#include <foundry/mods/Manifest.hpp>
#include <runner/platform/SharedLibrary.hpp>

#include <algorithm>
#include <format>
#include <set>
#include <stdexcept>
#include <string_view>

namespace foundry::updates
{
    namespace
    {
        namespace fs = std::filesystem;
        using runner::package::Path;

        /// Fails closed on links, non-directory ancestors and foreign files.
        /// @param root Installation or freshly created staging directory.
        /// @param name Validated relative filename in the runner distribution.
        /// @param created Record any new empty directories for rollback. Null checks without writing.
        /// @return Whether a regular file already exists there.
        bool PreparePath(const fs::path& root, const fs::path& name, std::vector<fs::path>* created)
        {
            auto directory = root;
            for (const auto& component : name.parent_path())
            {
                directory /= component;
                const auto status = fs::symlink_status(directory);
                if (status.type() == fs::file_type::not_found)
                {
                    if (!created)
                        return false;
                    if (fs::create_directory(directory))
                    {
                        created->push_back(directory);
                        continue;
                    }
                }
                if (!fs::is_directory(status) || fs::canonical(directory) != directory)
                    throw std::runtime_error("Invalid installation directory");
            }
            const auto file = fs::symlink_status(root / name);
            if (file.type() == fs::file_type::not_found)
                return false;
            if (!fs::is_regular_file(file))
                throw std::runtime_error("Refusing to replace a non-file");
            return true;
        }

        /// One file displaced or installed during publication.
        struct Change
        {
            fs::path Target;        ///< Live installation path.
            fs::path Original;      ///< Previous file under the private rollback directory.
            bool Saved = false;     ///< Original was moved out of the way.
            bool Published = false; ///< Replacement reached the installation.
        };

        /// Restores the installation, retaining originals on disk if recovery itself fails.
        /// @param changes Files visited before failure.
        /// @param created Empty directories owned by this transaction.
        /// @param backup Directory containing the saved files.
        void RollBack(std::vector<Change>& changes, const std::vector<fs::path>& created, const fs::path& backup)
        {
            std::error_code error;
            bool restored = true;
            for (auto it = changes.rbegin(); it != changes.rend(); ++it)
            {
                if (it->Published)
                {
                    fs::remove(it->Target, error);
                    restored &= !error;
                }
                if (it->Saved)
                {
                    fs::rename(it->Original, it->Target, error);
                    restored &= !error;
                }
            }
            for (auto it = created.rbegin(); it != created.rend(); ++it)
                fs::remove(*it, error);
            if (restored)
                fs::remove_all(backup, error);
        }
    }

    DesktopPackage::DesktopPackage(const fs::path& download)
    {
        const auto root = Path(download).OpenArchive(512ull << 20);
        const auto system = runner::platform::SharedLibrary::GetSystemName();
        const bool windows = system == "windows";
        const auto executable = windows ? "bRunner.exe" : "brunner";
        std::set<std::string> required = { "brunner.png", "LICENSE" };
        for (const char* stem : { "bRunnerCore", "bJIT", "bKRNL", "asmjit", "Zydis", "Zycore", "miniz" })
            required.insert(windows ? std::format("{}.dll", stem) : std::format("lib{}.so", stem));

        for (const auto& entry : root.GetChildren())
        {
            const auto name = entry.GetName().string();
            if (entry.IsDirectory())
            {
                if (name == "licences")
                    AddTree(entry);
                else if (name != "mods")
                    throw std::runtime_error("Unexpected runner directory");
                continue;
            }
            if (name == executable)
                continue;
            if (!required.erase(name) && (windows || (name != "libstdc++.so.6" && name != "libgcc_s.so.1")))
                throw std::runtime_error("Unexpected runner file");
            if (entry.GetSize() == 0)
                throw std::runtime_error("Empty runner file");
            files.push_back(entry);
        }
        const auto binary = root / executable;
        if (!required.empty() || !binary.IsFile() || !binary.GetSize())
            throw std::runtime_error("Incomplete runner package");

        const auto mods = (root / "mods").GetChildren();
        if (mods.size() != 1 || mods.front().GetName() != "bundled")
            throw std::runtime_error("Expected bundled runtime only");
        const auto packages = mods.front().GetChildren();
        if (packages.size() != 1)
            throw std::runtime_error("Expected one bundled runtime");
        const auto& runtime = packages.front();
        const auto manifest = mods::Manifest::Read(runtime / "mod.json");
        if (!manifest || !manifest->IsRuntime || manifest->ID != "bfoundry" || manifest->UUID != "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd" ||
            runtime.GetName() != "bfoundry@" + manifest->VersionText)
            throw std::runtime_error("Unexpected bundled runtime");
        const auto native = std::format("lib/{}/amd64/", system);
        const auto module = native + (windows ? "bFoundry.dll" : "libbFoundry.so");
        const auto sdl = native + (windows ? "SDL3.dll" : "libSDL3.so.0");
        if (manifest->Executables.at(std::string(system)) != module || !(runtime / module).IsFile() || !(runtime / sdl).IsFile() ||
            !(runtime / module).GetSize() || !(runtime / sdl).GetSize())
            throw std::runtime_error("Incomplete bundled runtime");
        AddTree(runtime);
        files.push_back(binary);
    }

    void DesktopPackage::AddTree(const Path& directory)
    {
        for (const auto& entry : directory.GetChildren())
        {
            if (entry.IsDirectory())
                AddTree(entry);
            else
                files.push_back(entry);
        }
    }

    void DesktopPackage::Stage(const fs::path& destination, std::stop_token stop) const
    {
        if (!fs::create_directory(destination))
            throw std::runtime_error("Runner staging directory already exists");
        const auto root = fs::canonical(destination);
        std::vector<fs::path> created;
        for (const auto& file : files)
        {
            if (stop.stop_requested())
                throw std::runtime_error("Runner update cancelled");
            const auto& name = file.GetPath();
            if (PreparePath(root, name, &created))
                throw std::runtime_error("Duplicate runner file");
            file.CopyTo(root / name);
        }
#ifndef _WIN32
        fs::permissions(root / "brunner", fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add);
#endif
    }

    void DesktopPackage::Publish(const fs::path& source, const fs::path& root, const fs::path& backup, const std::function<void()>& start) const
    {
        std::vector<Change> changes;
        std::vector<fs::path> created;
        changes.reserve(files.size());
        const auto install = fs::canonical(root);
        for (const auto& file : files)
        {
            if (!fs::is_regular_file(fs::symlink_status(source / file.GetPath())))
                throw std::runtime_error("Missing staged file");
            PreparePath(install, file.GetPath(), nullptr);
        }
        if (!fs::create_directory(backup))
            throw std::runtime_error("Rollback directory already exists");
        try
        {
            for (const auto& file : files)
            {
                const auto& name = file.GetPath();
                auto& change = changes.emplace_back(install / name, backup / name);
                if (PreparePath(install, name, &created))
                {
                    fs::create_directories(change.Original.parent_path());
                    // A hard link keeps the installed name valid through an atomic
                    // replacement. Some removable filesystems support moves only.
                    std::error_code error;
                    fs::create_hard_link(change.Target, change.Original, error);
                    if (error)
                        fs::rename(change.Target, change.Original);
                    change.Saved = true;
                }
                fs::rename(source / name, change.Target);
                change.Published = true;
            }
            if (start)
                start();
        }
        catch (...)
        {
            RollBack(changes, created, backup);
            throw;
        }
    }
}
