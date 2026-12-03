#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace textures
{
    // Collects what the materials of every container do with the textures of the disc. Containers are added one at a
    // time, with the textures found in each; a texture named by several materials takes all their roles.
    class MaterialUsage
    {
    public:
        struct Texture
        {
            std::uint32_t Offset; // of its header in the container
            std::uint64_t Key;
            std::string Name;
        };

        // path is the container's on the disc
        void add(std::string_view path, std::span<const std::uint8_t> bytes, std::span<const Texture> textures);
        // after every container: the roles (blackout::TextureRole) of each key some material uses
        std::unordered_map<std::uint64_t, std::uint32_t> resolve() const;

    private:
        class Container;

        std::unordered_map<std::uint64_t, std::uint32_t> m_Roles;
        std::unordered_map<std::string, std::vector<std::uint64_t>> m_Names; // lowercase, every texture on the disc
        std::unordered_map<std::string, std::uint32_t> m_Elsewhere;          // named without a texture of its own
    };
}
