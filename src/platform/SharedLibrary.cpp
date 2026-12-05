#include <blackout/platform/SharedLibrary.hpp>

#include <utility>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace blackout::platform
{
    std::expected<SharedLibrary, std::string> SharedLibrary::open(const std::filesystem::path& path)
    {
#ifdef _WIN32
        // The library's own folder is searched for what it needs, as dlopen's RPATH does.
        HMODULE handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!handle)
        {
            return std::unexpected(std::string("Windows error ") + std::to_string(GetLastError()));
        }
        return SharedLibrary(handle);
#else
        void* handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!handle)
        {
            const char* error = dlerror();
            return std::unexpected(std::string(error ? error : "unknown error"));
        }
        return SharedLibrary(handle);
#endif
    }

    SharedLibrary::SharedLibrary(SharedLibrary&& other) noexcept :
        m_Handle(std::exchange(other.m_Handle, nullptr))
    {
    }

    SharedLibrary& SharedLibrary::operator=(SharedLibrary&& other) noexcept
    {
        if (this != &other)
        {
            close();
            m_Handle = std::exchange(other.m_Handle, nullptr);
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

    SharedLibrary::Address SharedLibrary::address(std::string_view name) const
    {
        if (!m_Handle)
        {
            return nullptr;
        }
        const std::string symbol(name);
#ifdef _WIN32
        return reinterpret_cast<Address>(GetProcAddress(static_cast<HMODULE>(m_Handle), symbol.c_str()));
#else
        return reinterpret_cast<Address>(dlsym(m_Handle, symbol.c_str()));
#endif
    }

    void SharedLibrary::close() noexcept
    {
        if (!m_Handle)
        {
            return;
        }
#ifdef _WIN32
        FreeLibrary(static_cast<HMODULE>(m_Handle));
#else
        dlclose(m_Handle);
#endif
        m_Handle = nullptr;
    }

    std::string SharedLibrary::fileName(std::string_view stem)
    {
#ifdef _WIN32
        return std::string(stem) + ".dll";
#else
        return std::string(stem) + ".so";
#endif
    }

    std::string_view SharedLibrary::systemName() noexcept
    {
#ifdef _WIN32
        return "windows";
#else
        return "linux";
#endif
    }
}
