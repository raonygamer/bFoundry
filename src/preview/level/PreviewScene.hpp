#pragma once
#include "textures/Image.hpp"
#include <array>
#include <blackout/Textures.hpp>
#include <cstdint>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace preview
{
    struct SceneVertex
    {
        float Position[3];
        float UV[2], LightUV[2];
        std::uint32_t Colour; // D3DCOLOR
    };

    struct SceneDraw
    {
        enum class Kind : std::uint8_t
        {
            Opaque,
            CutOut,
            Blended
        };

        std::uint32_t FirstIndex, IndexCount; // a triangle strip
        std::int32_t BaseVertex;
        std::int32_t Colour, Lightmap; // into Textures; -1 without one
        Kind Surface;
    };

    // The geometry and textures of some units of a level, gathered from the disc into what the renderer uploads.
    class PreviewScene
    {
    public:
        // adds the static geometry of one unit file; false when it holds none that can be drawn
        bool addUnit(std::span<const std::uint8_t> unit);
        // the level's sky gradient, from its LevelDat.bin
        bool addSky(std::span<const std::uint8_t> levelData);

        std::vector<SceneVertex> Vertices;
        std::vector<std::uint16_t> Indices;
        std::vector<SceneDraw> Draws;
        std::vector<textures::Image> Textures;
        std::vector<blackout::TextureInfo> Identities; // of each texture as the game knows it, for its replacements
        std::int32_t Sky{ -1 };
        std::array<float, 3> Haze{}; // the sky's colour at the horizon, red first

    private:
        std::int32_t texture(std::span<const std::uint8_t> container, std::size_t at);
        bool addBatch(std::span<const std::uint8_t> unit, std::size_t zone, std::size_t batch);

        std::unordered_map<std::size_t, std::int32_t> m_Loaded; // by the header's offset in the unit being added
    };
}
