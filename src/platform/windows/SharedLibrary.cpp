#include <foundry/platform/SharedLibrary.hpp>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace foundry::platform
{
    std::expected<SharedLibrary, std::string> SharedLibrary::Open(const std::filesystem::path& path)
    {
        // The library's own folder is searched for what it needs, as dlopen's RPATH does.
        HMODULE handle = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!handle)
        {
            return std::unexpected(std::string("Windows error ") + std::to_string(GetLastError()));
        }
        return SharedLibrary(handle, path);
    }

    SharedLibrary::Address SharedLibrary::FindAddress(std::string_view name) const
    {
        if (!handle)
        {
            return nullptr;
        }
        const std::string symbol(name);
        return reinterpret_cast<Address>(GetProcAddress(static_cast<HMODULE>(handle), symbol.c_str()));
    }

    void SharedLibrary::Close() noexcept
    {
        if (handle)
        {
            FreeLibrary(static_cast<HMODULE>(handle));
            handle = nullptr;
        }
    }

    bool SharedLibrary::Unload() noexcept
    {
        if (!handle)
        {
            return false;
        }
        Close();
        return GetModuleHandleW(path.c_str()) == nullptr;
    }

    std::string_view SharedLibrary::GetSystemName() noexcept
    {
        return "windows";
    }
}
