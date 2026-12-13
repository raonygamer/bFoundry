#include <foundry/platform/SharedLibrary.hpp>

#include <utility>

/// Transfers library ownership across platforms. Opening, lookup and closing use the host implementations in
/// posix/ and windows/.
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
