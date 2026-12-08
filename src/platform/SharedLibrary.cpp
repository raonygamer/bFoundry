#include <foundry/platform/SharedLibrary.hpp>

#include <utility>

// What every system shares; opening, looking up and closing are each system's, in posix/
// and windows/.
namespace foundry::platform
{
    SharedLibrary::SharedLibrary(SharedLibrary&& other) noexcept :
        m_Handle(std::exchange(other.m_Handle, nullptr)),
        m_Path(std::move(other.m_Path))
    {
    }

    SharedLibrary& SharedLibrary::operator=(SharedLibrary&& other) noexcept
    {
        if (this != &other)
        {
            close();
            m_Handle = std::exchange(other.m_Handle, nullptr);
            m_Path = std::move(other.m_Path);
        }
        return *this;
    }

    SharedLibrary::~SharedLibrary()
    {
        close();
    }

    void SharedLibrary::keep() noexcept
    {
        m_Handle = nullptr;
    }
}
