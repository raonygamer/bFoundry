#include <foundry/updates/Workspace.hpp>

#include <stdexcept>

namespace foundry::updates
{
    namespace fs = std::filesystem;

    Workspace::Workspace(const std::filesystem::path& parent) :
        directory(fs::canonical(parent) / ".brunner-update")
    {
        if (!fs::create_directory(directory))
            throw std::runtime_error("Runner update directory in use");
#ifndef _WIN32
        std::error_code error;
        fs::permissions(directory, fs::perms::owner_all, error);
        if (error)
        {
            fs::remove(directory);
            throw std::runtime_error("Cannot secure the update staging directory");
        }
#endif
    }

    Workspace::~Workspace()
    {
        std::error_code error;
        if (!transferred && (completed || (!fs::exists(directory / "backup", error) && !error)))
            fs::remove_all(directory, error);
    }

    const fs::path& Workspace::GetDirectory() const noexcept
    {
        return directory;
    }

    void Workspace::Complete() noexcept
    {
        completed = true;
    }

    void Workspace::HandOff() noexcept
    {
        transferred = true;
    }
}
