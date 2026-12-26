#include <foundry/host/platform/Paths.hpp>

#include <foundry/host/platform/PathMoves.hpp>

#include <cstdlib>

namespace foundry::host::platform
{
    std::vector<std::filesystem::path> AdoptBlackoutData()
    {
        std::vector<std::pair<std::filesystem::path, std::filesystem::path>> moves;
        // Both in the one folder.
        std::filesystem::path dataHome;
        if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg)
        {
            dataHome = xdg;
        }
        else if (const char* home = std::getenv("HOME"))
        {
            dataHome = std::filesystem::path(home) / ".local" / "share";
        }
        if (!dataHome.empty())
        {
            moves.emplace_back(dataHome / "blackout", dataHome / "brunner");
        }
        return MoveFolders(moves);
    }

}
