#include <foundry/host/platform/Paths.hpp>
#include <runner/platform/Paths.hpp>

#include <foundry/host/platform/PathMoves.hpp>

#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_stdinc.h>

#include <system_error>

// What every system shares; where the data goes are each system's, in
// posix/, windows/ and android/.
namespace foundry::host::platform
{
    std::filesystem::path GetCacheDirectory()
    {
        std::filesystem::path base;
        if (char* preferences = SDL_GetPrefPath("", "brunner"))
        {
            base = std::filesystem::path(reinterpret_cast<const char8_t*>(preferences));
            SDL_free(preferences);
        }
        else
        {
            base = runner::platform::GetExecutableDirectory();
        }
        const std::filesystem::path cache = base / "cache";
        std::error_code error;
        std::filesystem::create_directories(cache, error);
        return error ? std::filesystem::path() : cache;
    }

    std::vector<std::filesystem::path> MoveFolders(const std::vector<std::pair<std::filesystem::path, std::filesystem::path>>& moves)
    {
        std::vector<std::filesystem::path> moved;
        for (const auto& [from, to] : moves)
        {
            std::error_code error;
            if (std::filesystem::is_directory(from, error) && !std::filesystem::exists(to, error))
            {
                std::filesystem::rename(from, to, error);
                if (!error)
                {
                    moved.push_back(to);
                }
            }
        }
        return moved;
    }
}
