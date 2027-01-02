#pragma once

#include <foundry/Version.hpp>

#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace foundry
{
    /// Files in the current directory or archive. The calling module owns all returned storage.
    struct Package
    {
        static constexpr const char* Name = "foundry:package";     ///< Private package access.
        static constexpr foundry::Version Version = { 1, 0, 0 };   ///< Initial contract.
        using Allocate = void* (*)(void*, std::uint64_t) noexcept; ///< Request a destination of the given byte size.
        void* Owner;                                               ///< Borrowed package root.
        const char* UUID;                                          ///< Installed UUID.
        const char* DataDirectory;                                 ///< Writable filesystem path in UTF-8.
        /// Read an entire relative UTF-8 path. Calls Allocate synchronously for nonempty files.
        std::uint32_t (*Load)(void*, const char*, void*, Allocate) noexcept;

        /// @param path Relative file inside this mod.
        /// @return Contents as whole elements. Throws locally on failure or a partial element.
        template <class T = std::byte>
        std::vector<T> Read(const char* path) const
        {
            static_assert(std::is_trivially_copyable_v<T> && !std::is_pointer_v<T>);
            std::vector<T> result;
            if (!Load(Owner, path, &result, Resize<T>))
                throw std::runtime_error(std::string("cannot read package file ") + (path ? path : ""));
            return result;
        }

    private:
        /// @param object Caller-owned vector.
        /// @param bytes File size.
        /// @return Contiguous storage or null when the file cannot fit.
        template <class T>
        static void* Resize(void* object, std::uint64_t bytes) noexcept
        {
            auto& result = *static_cast<std::vector<T>*>(object);
            if (bytes % sizeof(T) || bytes / sizeof(T) > result.max_size())
                return nullptr;
            try
            {
                result.resize(static_cast<std::size_t>(bytes / sizeof(T)));
                return result.data();
            }
            catch (...)
            {
                return nullptr;
            }
        }
    };
}
