#include <foundry/display/SkyDome.hpp>

namespace foundry::display
{
    SkyDome::SkyDome(host::render::Renderer& renderer) noexcept :
        recorder(renderer)
    {
    }

    SkyDome::~SkyDome()
    {
        recorder.DestroyBuffer(indices);
    }

    void SkyDome::Prepare(const std::array<float, 3>& tint) noexcept
    {
        parameters.GradientTint = tint;
    }

    void SkyDome::Select(const std::array<float, 3>& tint, bool planar) noexcept
    {
        parameters.Planar = planar;
        parameters.Tint = tint;
    }

    bool SkyDome::Record(const graphics::View& view, const host::render::DrawCall& draw)
    {
        using namespace host::render;
        if (!draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader || (!draw.Textures[0].Texture && !draw.Textures[1].Texture))
            return false;

        // USA 0x170C80 joins adjacent meridians with seven pairs of triangles.
        static constexpr auto Sector = []
        {
            std::array<std::uint16_t, 7 * 6> result = {};
            constexpr std::array Corners = { 0, 8, 1, 8, 1, 9 };
            for (std::size_t i = 0; i < result.size(); ++i)
                result[i] = static_cast<std::uint16_t>(i / 6 + Corners[i % 6]);
            return result;
        }();
        if (!indices)
        {
            indices = recorder.CreateBuffer(sizeof(Sector));
            if (!indices)
                return false;
            recorder.UpdateBuffer(indices, 0, std::as_bytes(std::span(Sector)));
        }

        auto call = draw;
        call.Pipeline.PrimitiveTopology = Topology::Triangles;
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        call.State.DepthWrite = false;
        call.State.Cull = CullMode::None;
        call.Textures[0].Sampler.U = call.Textures[0].Sampler.V = AddressMode::ClampToEdge;
        call.Textures[1].Sampler.V = AddressMode::ClampToEdge;
        parameters.HasGradient = static_cast<bool>(call.Textures[0].Texture);
        call.VertexUniforms = { std::as_bytes(std::span(&view.Clip, 1)) };
        call.FragmentUniforms = { std::as_bytes(std::span(&parameters, 1)) };
        constexpr IndexedDraw Sky = { Sector.size(), 32 };
        recorder.Draw(call, { indices, std::span(&Sky, 1) });
        return true;
    }
}
