#include <foundry/platform/SharedLibrary.hpp>

#include <dlfcn.h>

namespace foundry::platform
{
    std::expected<SharedLibrary, std::string> SharedLibrary::open(const std::filesystem::path& path)
    {
        void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle)
        {
            const char* error = dlerror();
            return std::unexpected(std::string(error ? error : "unknown error"));
        }
        return SharedLibrary(handle, path);
    }

    SharedLibrary::Address SharedLibrary::address(std::string_view name) const
    {
        if (!m_Handle)
        {
            return nullptr;
        }
        const std::string symbol(name);
        return reinterpret_cast<Address>(dlsym(m_Handle, symbol.c_str()));
    }

    void SharedLibrary::close() noexcept
    {
        if (m_Handle)
        {
            dlclose(m_Handle);
            m_Handle = nullptr;
        }
    }

    bool SharedLibrary::unload() noexcept
    {
        if (!m_Handle)
        {
            return false;
        }
        close();
        // Opened again only where it is still there, then closed again.
        void* const remaining = dlopen(m_Path.c_str(), RTLD_LAZY | RTLD_NOLOAD);
        if (remaining)
        {
            dlclose(remaining);
        }
        return remaining == nullptr;
    }

    std::string_view SharedLibrary::systemName() noexcept
    {
        return "linux";
    }
}
