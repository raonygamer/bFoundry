#include <foundry/display/ContactShadows.hpp>

namespace foundry::display
{
    void ContactShadows::Clear() noexcept
    {
        vertices.clear();
    }

    void ContactShadows::Add(const black::Shadow& shadow, const black::ShadowReceiver& face)
    {
        if (!(face.Normal[1] >= 0.1f) || !(shadow.Opacity > 0.f))
            return;
        // USA 0x16C633 offsets each receiver one inch along its normal.
        const float x = face.Normal[0] * 0.0254f;
        const float y = face.Normal[1] * 0.0254f;
        const float z = face.Normal[2] * 0.0254f;
        for (const auto& point : face.Corners)
            vertices.push_back({ { point[0] + x, point[1] + y, point[2] + z }, { shadow.Position[0] + x, shadow.Position[2] + z, shadow.Opacity } });
    }

    void ContactShadows::Add(const black::Shadow& shadow)
    {
        const auto& normal = shadow.Normal;
        if (!(normal[1] >= 0.1f) || !(shadow.Opacity > 0.f))
            return;
        // USA 0x170251 solves the plane for Y at the four corners, then lifts it one centimetre.
        const auto& center = shadow.Position;
        constexpr std::array Corners = { 0, 2, 1, 1, 2, 3 };
        for (const auto corner : Corners)
        {
            const float x = corner & 1 ? 0.5f : -0.5f;
            const float z = corner & 2 ? 0.5f : -0.5f;
            const float y = center[1] - (normal[0] * x + normal[2] * z) / normal[1] + 0.01f;
            vertices.push_back({ { center[0] + x, y, center[2] + z }, { center[0], center[2], shadow.Opacity } });
        }
    }

    std::size_t ContactShadows::Record(host::render::Renderer& recorder, const graphics::View& view, const host::render::DrawCall& draw) const
    {
        using namespace host::render;
        if (vertices.empty() || !draw.Pipeline.VertexShader || !draw.Pipeline.FragmentShader || !draw.Textures[0].Texture)
            return 0;
        auto call = draw;
        call.Pipeline.PrimitiveTopology = Topology::Triangles;
        call.Pipeline.BindingCount = 1;
        call.Pipeline.Bindings[0].Stride = sizeof(Vertex);
        call.Pipeline.AttributeCount = 2;
        call.Pipeline.Attributes[0] = { 0, 0, { VertexComponent::Float32, 3 }, offsetof(Vertex, Position) };
        call.Pipeline.Attributes[1] = { 1, 0, { VertexComponent::Float32, 3 }, offsetof(Vertex, Footprint) };
        call.State.Viewport = call.State.Scissor = { 0, 0, view.Size.Width, view.Size.Height };
        call.State.DepthTest = true;
        call.State.DepthWrite = false;
        call.State.Cull = CullMode::None;
        auto& blend = call.Pipeline.Blend;
        blend.Enable = true;
        blend.SourceColor = blend.SourceAlpha = BlendFactor::SourceAlpha;
        blend.DestinationColor = blend.DestinationAlpha = BlendFactor::InverseSourceAlpha;
        call.Textures[0].Sampler.U = call.Textures[0].Sampler.V = AddressMode::ClampToEdge;
        call.VertexUniforms = { std::as_bytes(std::span(&view.Clip, 1)) };
        call.Vertices[0] = std::as_bytes(std::span(vertices));
        call.Count = static_cast<std::uint32_t>(vertices.size());
        recorder.Draw(call);
        return vertices.size() / 3;
    }
}
