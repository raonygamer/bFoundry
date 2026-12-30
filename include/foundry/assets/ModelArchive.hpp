#pragma once

#include <foundry/GAllocation.hpp>
#include <foundry/black/Equipment.hpp>

#include <cstddef>
#include <cstdint>
#include <span>

namespace foundry
{
    class HookGroup;
}

namespace foundry::assets
{
    class ArchivePlan;

    /// Privately relocated, GPU-visible meshes and their original texture set.
    ///
    /// @note Only load on a title thread at a loading boundary. The archive may be
    ///       moved. It must outlive all borrowed pointers and queued draws.
    class FOUNDRY_API ModelArchive
    {
    public:
        /// @param hooks Title lifetime registrations.
        /// @return Whether this build supports private material resolution.
        static bool Install(HookGroup& hooks);

        /// @param file Unrelocated file, optionally ending at the next section.
        /// @param textures Offset of the texture dictionary in file.
        /// @param geometry Offset of the model dictionary in file.
        /// @param keys Model keys, empty for the entire set.
        /// @return True after every requested mesh, collision tree and material has been
        ///         resolved. A failed load publishes nothing. An archive loads only once.
        bool Load(std::span<const std::byte> file, std::uint32_t textures, std::uint32_t geometry, std::span<const std::uint64_t> keys = {});

        /// @param plan Prepared model selection whose source bytes remain live through this call.
        /// @return Whether the validated selection could be published.
        bool Load(const ArchivePlan& plan);

        /// @return Dictionary of models, or null before a successful load.
        GPointer<black::ModelDictionary> GetGeometry() const noexcept;
        /// @return Dictionary of referenced textures, or null before a successful load.
        GPointer<black::ModelDictionary> GetTextures() const noexcept;
        /// @param key Model name encoded by black::ResourceKey.
        /// @return Borrowed geometry, or null if absent.
        GPointer<void> Find(std::uint64_t key) const noexcept;

    private:
        GAllocation pages; ///< One allocation for both dictionaries and all their objects.
    };
}
