#include <foundry/updates/Installation.hpp>

#include <stdexcept>

namespace foundry::updates
{
    std::filesystem::path GetUpdateDirectory(const Installation& location)
    {
        namespace fs = std::filesystem;
        const auto& executable = location.Executable;
        const auto root = executable.parent_path();
        const auto name = location.Build.System == "windows" ? "bRunner.exe" : "brunner";
        if (!executable.is_absolute() || !fs::is_regular_file(fs::symlink_status(executable)) ||
            !fs::equivalent(root / name, executable) || !fs::equivalent(root / "mods", location.Mods) ||
            !fs::is_directory(fs::symlink_status(root / "mods")))
            throw std::runtime_error("Custom runner layout requires manual installation");
        return root;
    }
}
