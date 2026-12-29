#include <foundry/host/platform/Paths.hpp>

namespace foundry::host::platform
{
    std::vector<std::filesystem::path> AdoptBlackoutData()
    {
        // The app never had another name's data.
        return {};
    }

}
