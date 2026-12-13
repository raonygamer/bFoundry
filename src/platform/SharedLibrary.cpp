#include <foundry/platform/SharedLibrary.hpp>

#include <utility>

// What every system shares; opening, looking up and closing are each system's, in posix/
// and windows/.
namespace foundry::platform
{
    SharedLibrary::SharedLibrary(SharedLibrary&& other) noexcept :
        handle(std::exchange(other.handle, nullptr)),
        path(std::move(other.path))
    {
    }

    SharedLibrary& SharedLibrary::operator=(SharedLibrary&& other) noexcept
    {
        if (this != &other)
        {
            Close();
            handle = std::exchange(other.handle, nullptr);
            path = std::move(other.path);
        }
        return *this;
    }

    SharedLibrary::~SharedLibrary()
    {
        Close();
    }

    void SharedLibrary::Keep() noexcept
    {
        handle = nullptr;
    }
}
