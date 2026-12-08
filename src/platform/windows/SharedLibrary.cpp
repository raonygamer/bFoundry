#include <foundry/platform/SharedLibrary.hpp>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace foundry::platform
{
    std::expected<SharedLibrary, std::string> SharedLibrary::open(const std::filesystem::path& path)
    {
        // The library's own folder is searched for what it needs, as dlopen's RPATH does.
        HMODULE handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!handle)
        {
            return std::unexpected(std::string("Windows error ") + std::to_string(GetLastError()));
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
        return reinterpret_cast<Address>(GetProcAddress(static_cast<HMODULE>(m_Handle), symbol.c_str()));
    }

    void SharedLibrary::close() noexcept
    {
        if (m_Handle)
        {
            FreeLibrary(static_cast<HMODULE>(m_Handle));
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
        return GetModuleHandleW(m_Path.c_str()) == nullptr;
    }

    std::string_view SharedLibrary::systemName() noexcept
    {
        return "windows";
    }
}
