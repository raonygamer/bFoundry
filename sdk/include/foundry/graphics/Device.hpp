#pragma once

#include <foundry/Version.hpp>

#include <span>
#include <type_traits>

namespace foundry::graphics
{
    /// Immutable uploads during OnLoad. Handles are local to this activation and retired on withdrawal.
    struct Device
    {
        static constexpr const char* Name = "foundry:device";                                             ///< Rendering resources.
        static constexpr foundry::Version Version = { 1, 0, 0 };                                          ///< Initial contract.
        void* Owner;                                                                                      ///< Resource owner.
        std::uint32_t (*Buffer)(void*, const void*, std::uint32_t) noexcept;                              ///< Copy vertex or index bytes.
        std::uint32_t (*Image)(void*, std::uint32_t, std::uint32_t, const void*, std::uint32_t) noexcept; ///< Copy tightly packed BGRA8.
        std::uint32_t (*Shader)(void*, std::uint32_t, const std::uint32_t*, std::uint32_t) noexcept;      ///< SPIR-V words, stage zero for vertex or one for fragment.

        /// @param data Vertex or index array.
        /// @return Buffer handle or zero on failure.
        template <class T, std::size_t N>
        std::uint32_t Geometry(std::span<T, N> data) const noexcept
        {
            static_assert(std::is_trivially_copyable_v<T>);
            return data.size_bytes() <= UINT32_MAX ? Buffer(Owner, data.data(), static_cast<std::uint32_t>(data.size_bytes())) : 0;
        }

        /// @param width Image width.
        /// @param height Image height.
        /// @param pixels Contiguous BGRA texels.
        /// @return Texture handle or zero on failure.
        std::uint32_t Texture(std::uint32_t width, std::uint32_t height, std::span<const std::uint32_t> pixels) const noexcept
        {
            return pixels.size_bytes() <= UINT32_MAX ? Image(Owner, width, height, pixels.data(), static_cast<std::uint32_t>(pixels.size_bytes())) : 0;
        }

        /// @param module Precompiled SPIR-V module.
        /// @param fragment True for fragment, false for vertex.
        /// @return Shader handle or zero on failure.
        std::uint32_t Program(std::span<const std::uint32_t> module, bool fragment) const noexcept
        {
            return module.size_bytes() <= UINT32_MAX ? Shader(Owner, fragment, module.data(), static_cast<std::uint32_t>(module.size())) : 0;
        }
    };
}
