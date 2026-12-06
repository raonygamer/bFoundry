#pragma once

#include <blackout/Export.hpp>

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace blackout::platform
{
    // A shared library loaded at run time: a .so on Linux, a .dll on Windows.
    class BLACKOUT_API SharedLibrary
    {
    public:
        // Loads the library at path, or says why it cannot.
        static std::expected<SharedLibrary, std::string> open(const std::filesystem::path& path);

        SharedLibrary(SharedLibrary&& other) noexcept;
        SharedLibrary& operator=(SharedLibrary&& other) noexcept;
        SharedLibrary(const SharedLibrary&) = delete;
        SharedLibrary& operator=(const SharedLibrary&) = delete;
        // Unloads the library, unless it was kept.
        ~SharedLibrary();

        // The function the library exports as name, or null.
        template <typename Function>
        Function function(std::string_view name) const
        {
            return reinterpret_cast<Function>(address(name));
        }

        // Keeps the library loaded until the process exits, for code of it that stays in use:
        // hooks, services. Its functions are no longer looked up after.
        void keep() noexcept;

        // Closes the library now, as the destructor would, and says whether it left the
        // process: not where something else holds it open, or the system keeps it, as for
        // a library with unique symbols or thread-local destructors on Linux.
        bool unload() noexcept;

        // This system as mods' manifests name it in their "executables": "linux" or "windows".
        static std::string_view systemName() noexcept;

    private:
        SharedLibrary(void* handle, std::filesystem::path path) noexcept :
            m_Handle(handle),
            m_Path(std::move(path))
        {
        }

        using Address = void (*)();
        Address address(std::string_view name) const;
        void close() noexcept;

        void* m_Handle = nullptr;
        std::filesystem::path m_Path;
    };
}
