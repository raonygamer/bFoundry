#include <foundry/platform/HTTPS.hpp>

namespace foundry::platform
{
    bool HTTPSRequest::Write(const char* bytes, std::size_t size) noexcept
    {
        if (Stop.stop_requested() || size > Remaining)
            return false;
        try
        {
            if (!Output.write(bytes, static_cast<std::streamsize>(size)))
                return false;
            Remaining -= size;
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
}
