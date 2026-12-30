#pragma once

#include <foundry/black/Equipment.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace foundry::assets
{
    /// File-relative information kept only until a model package has been copied.
    struct ArchiveRecord
    {
        black::ModelEntry Entry;          ///< Key and flags in the original dictionary.
        std::span<const std::byte> Bytes; ///< One complete object, including its local tables.
        std::string_view Name;            ///< Entire texture name, empty for geometry.
        std::uint32_t Destination;        ///< Byte offset in the compacted allocation.
    };

    /// Bounded selection of a package's models and their referenced textures.
    class FOUNDRY_API ArchivePlan
    {
    public:
        /// @param file Disc bytes, borrowed until Copy completes.
        /// @param textures Texture dictionary offset.
        /// @param geometry Geometry dictionary offset.
        /// @param keys Required model keys, empty for all.
        /// @return True for complete, supported geometry with all material names available.
        bool Prepare(std::span<const std::byte> file, std::uint32_t textures, std::uint32_t geometry, std::span<const std::uint64_t> keys);

        /// @param file Original disc bytes.
        /// @param geometry Geometry dictionary offset.
        /// @param key Requested model.
        /// @return Whether the dictionary names this model. Does not touch the model payload.
        static bool Contains(std::span<const std::byte> file, std::uint32_t geometry, std::uint64_t key);

        /// @param block Empty guest allocation at least GetSize() bytes long.
        /// @return Both dictionaries. Their objects still require the native mesh and texture passes.
        black::ModelBundle& Copy(GPointer<std::byte> block) const;

        /// @param block Allocation passed to Copy, after the native material pass.
        /// @return Whether each authored texture ordinal became the address of its own named image.
        bool Bound(GPointer<const std::byte> block) const noexcept;

        /// @return Required allocation size after a successful preparation.
        std::uint32_t GetSize() const noexcept
        {
            return size;
        }

        /// @return Selected textures in source order.
        std::span<const ArchiveRecord> GetTextures() const noexcept
        {
            return images;
        }

        /// @return Selected geometry in source order, before native relocation.
        std::span<const ArchiveRecord> GetModels() const noexcept
        {
            return models;
        }

        /// @param left Complete first name.
        /// @param right Complete second name.
        /// @return Case-insensitive equality using the title's ASCII character set.
        static bool Equal(std::string_view left, std::string_view right) noexcept;

    private:
        std::vector<ArchiveRecord> models; ///< Geometry retained in this batch.
        std::vector<ArchiveRecord> images; ///< One copy per referenced source texture.
        std::uint32_t size = 0;            ///< Zero until every object is checked and placed.
        black::ModelDictionary mesh = {};  ///< Source geometry dictionary metadata.
        black::ModelDictionary map = {};   ///< Source texture dictionary metadata.
    };
}
