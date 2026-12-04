#include "PreviewRenderer.hpp"
#include "Resources.hpp"
#include "Shaders.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <d3dcompiler.h>

namespace preview
{
    namespace
    {
        constexpr DXGI_FORMAT s_Output = DXGI_FORMAT_B8G8R8A8_UNORM;
        constexpr std::uint32_t s_AnisotropyLevels = 5; // 1 to 16
        // in metres; the haze has hidden the level well before the far plane
        constexpr float s_Near = 0.2f, s_Far = 3000;

        constexpr std::uint32_t s_SurfaceConstants = 7; // lit, opacity, the haze colour and density and the brightness
        constexpr float s_HazeDensity = 0.0028f;

        // root parameters
        constexpr std::uint32_t s_View = 0, s_Surface = 1, s_ColourMap = 2, s_LightMap = 3, s_Sampler = 4;

        ComPtr<ID3DBlob> compile(const char* entry, const char* profile)
        {
            ComPtr<ID3DBlob> code;
            D3DCompile(s_Shaders, sizeof(s_Shaders) - 1, nullptr, nullptr, nullptr, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, nullptr);
            return code;
        }

        enum class Pass
        {
            Sky,
            Opaque,
            CutOut,
            Blended,
            Composite,
            Cover
        };

        ComPtr<ID3D12PipelineState> pipeline(ID3D12Device& device, ID3D12RootSignature& root, Pass pass, std::uint32_t samples)
        {
            const bool output = pass == Pass::Composite || pass == Pass::Cover;
            const bool screen = pass == Pass::Sky || output;
            const char* pixel = pass == Pass::Sky ? "psSky" : pass == Pass::Opaque ? "psOpaque"
                                                          : pass == Pass::CutOut   ? "psCutOut"
                                                          : pass == Pass::Blended  ? "psBlended"
                                                          : pass == Pass::Cover    ? "psCover"
                                                                                   : "psComposite";
            const auto vs = compile(screen ? "vsScreen" : "vsSurface", "vs_5_0"), ps = compile(pixel, "ps_5_0");
            if (!vs || !ps)
                return {};
            static constexpr D3D12_INPUT_ELEMENT_DESC s_Attributes[]{
                { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, offsetof(SceneVertex, Position), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(SceneVertex, UV), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                { "TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(SceneVertex, LightUV), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
                { "COLOR", 0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, offsetof(SceneVertex, Colour), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
            };
            D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
            state.pRootSignature = &root;
            state.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
            state.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
            if (!screen)
                state.InputLayout = { s_Attributes, UINT(std::size(s_Attributes)) };
            state.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
            state.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            state.RasterizerState.DepthClipEnable = TRUE;
            state.RasterizerState.MultisampleEnable = samples > 1;
            auto& blend = state.BlendState.RenderTarget[0];
            blend = { FALSE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_ZERO, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL };
            if (pass == Pass::Blended || output)
            {
                blend.BlendEnable = TRUE;
                blend.SrcBlend = pass == Pass::Blended ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_ONE;
                blend.DestBlend = blend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
            }
            state.BlendState.AlphaToCoverageEnable = pass == Pass::CutOut && samples > 1;
            if (!screen)
            {
                state.DepthStencilState.DepthEnable = TRUE;
                state.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
                state.DepthStencilState.DepthWriteMask = pass == Pass::Blended ? D3D12_DEPTH_WRITE_MASK_ZERO : D3D12_DEPTH_WRITE_MASK_ALL;
            }
            state.SampleMask = UINT_MAX;
            state.NumRenderTargets = 1;
            state.RTVFormats[0] = output ? s_Output : s_ViewColour;
            // the sky draws where nothing else is, without depth, but into the same targets
            state.DSVFormat = output ? DXGI_FORMAT_UNKNOWN : s_ViewDepth;
            state.SampleDesc.Count = samples;
            state.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            ComPtr<ID3D12PipelineState> result;
            device.CreateGraphicsPipelineState(&state, IID_PPV_ARGS(&result));
            return result;
        }
    }

    bool PreviewRenderer::initialize(ID3D12Device& device)
    {
        if (m_Device == &device)
            return m_Composite && m_Cover;
        // passes are told of other geometry by another revision, whatever the device
        const auto revision = m_Revision;
        *this = {};
        m_Revision = revision;
        m_Device = &device;
        const D3D12_DESCRIPTOR_RANGE colour{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0 }, light{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 1, 0, 0 },
            sampler{ D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, 1, 0, 0, 0 };
        D3D12_ROOT_PARAMETER parameters[5]{};
        parameters[s_View].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[s_View].Constants = { 0, 0, 16 };
        parameters[s_Surface].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[s_Surface].Constants = { 1, 0, s_SurfaceConstants };
        const D3D12_DESCRIPTOR_RANGE* ranges[]{ &colour, &light, &sampler };
        for (std::uint32_t i = 0; i < 3; ++i)
        {
            auto& parameter = parameters[s_ColourMap + i];
            parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            parameter.DescriptorTable = { 1, ranges[i] };
            parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        }
        D3D12_STATIC_SAMPLER_DESC clamp{};
        clamp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        clamp.AddressU = clamp.AddressV = clamp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        clamp.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        clamp.MaxLOD = D3D12_FLOAT32_MAX;
        clamp.ShaderRegister = 1;
        clamp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        const D3D12_ROOT_SIGNATURE_DESC signature{ 5, parameters, 1, &clamp, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
        ComPtr<ID3DBlob> blob;
        if (FAILED(D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr)) ||
            FAILED(device.CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&m_Root))))
            return false;
        m_Samplers = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER, s_AnisotropyLevels, true);
        if (!m_Samplers)
            return false;
        auto descriptor = m_Samplers->GetCPUDescriptorHandleForHeapStart();
        for (std::uint32_t level = 0; level < s_AnisotropyLevels; ++level, descriptor.ptr += device.GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER))
        {
            D3D12_SAMPLER_DESC description{};
            description.Filter = level ? D3D12_FILTER_ANISOTROPIC : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
            description.AddressU = description.AddressV = description.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
            description.MaxAnisotropy = 1u << level;
            description.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
            description.MaxLOD = D3D12_FLOAT32_MAX;
            device.CreateSampler(&description, descriptor);
        }
        m_Composite = pipeline(device, *m_Root.Get(), Pass::Composite, 1);
        m_Cover = pipeline(device, *m_Root.Get(), Pass::Cover, 1);
        return m_Composite && m_Cover;
    }

    const PreviewRenderer::Pipelines* PreviewRenderer::pipelines(ID3D12Device& device, std::uint32_t samples)
    {
        auto& set = m_Pipelines[std::countr_zero(samples)];
        if (!set.Blended)
        {
            set.Sky = pipeline(device, *m_Root.Get(), Pass::Sky, samples);
            set.Opaque = pipeline(device, *m_Root.Get(), Pass::Opaque, samples);
            set.CutOut = pipeline(device, *m_Root.Get(), Pass::CutOut, samples);
            set.Blended = pipeline(device, *m_Root.Get(), Pass::Blended, samples);
        }
        return set.Sky && set.Opaque && set.CutOut && set.Blended ? &set : nullptr;
    }

    bool PreviewRenderer::show(const blackout::OutputFrame& frame, std::unique_ptr<SceneResources> scene)
    {
        if (!scene || !initialize(*frame.Device))
            return false;
        const bool recorded = scene->record(frame);
        // copies already recorded into this command list name the resources, whether or not the rest succeeded
        scene->retain(frame);
        if (!recorded)
            return false;
        if (m_Scene)
            m_Scene->retain(frame);
        m_Scene = std::move(scene);
        // what passes keep across frames starts again with another level
        ++m_Revision;
        m_Frame += 2;
        return true;
    }

    bool PreviewRenderer::replace(const blackout::OutputFrame& frame, TextureUpload& textures)
    {
        return m_Scene && m_Scene->replace(frame, textures);
    }

    bool PreviewRenderer::draw(const blackout::OutputFrame& frame, PreviewPasses& passes, const Camera& camera, const Quality& quality, const Area& area, const Area& clip, float opacity, float brightness)
    {
        const auto width = area.Right - area.Left, height = area.Bottom - area.Top;
        if (!m_Scene || m_Device != frame.Device || width <= 0 || height <= 0 || width > 8192 || height > 8192 || opacity <= 0)
            return false;
        auto samples = std::bit_floor(std::clamp(quality.Samples, 1u, 8u));
        const auto* set = pipelines(*frame.Device, samples);
        // a sample count the device cannot draw at leaves fewer samples, not an empty window
        while ((!set || !m_Targets.fit(frame, std::uint32_t(width), std::uint32_t(height), samples)) && samples > 1)
        {
            samples /= 2;
            set = pipelines(*frame.Device, samples);
        }
        if (!set || !m_Targets.fit(frame, std::uint32_t(width), std::uint32_t(height), samples))
            return false;
        auto& commands = *frame.Commands;
        static constexpr float s_Clear[4]{ 0, 0, 0, 0 };
        m_Targets.begin(commands, s_Clear);
        const auto view = sceneCamera(camera);
        record(commands, *set, camera, view, quality.Anisotropy);
        ++m_Frame;
        blackout::PreviewFrame passFrame{};
        passFrame.Geometry.Revision = m_Revision;
        if (m_Scene->traced(passFrame.Geometry))
        {
            passFrame.Scene = { frame.Device, frame.Commands, m_Targets.colour(), m_Targets.depth(), m_Targets.colourView().ptr, s_ViewColour,
                                m_Targets.width(), m_Targets.height(), m_Targets.samples(), 0, 0, float(m_Targets.width()), float(m_Targets.height()), 0, 1,
                                m_Frame, view, frame.Context, frame.Allocate, frame.Retain };
            passes.record(passFrame);
        }
        m_Targets.end(commands);

        const D3D12_CPU_DESCRIPTOR_HANDLE output{ SIZE_T(frame.Target) };
        commands.OMSetRenderTargets(1, &output, FALSE, nullptr);
        const D3D12_VIEWPORT viewport{ float(area.Left), float(area.Top), float(width), float(height), 0, 1 };
        const D3D12_RECT scissor{ std::max<LONG>(std::max(area.Left, clip.Left), 0), std::max<LONG>(std::max(area.Top, clip.Top), 0),
                                  std::min<LONG>(std::min(area.Right, clip.Right), frame.Width), std::min<LONG>(std::min(area.Bottom, clip.Bottom), frame.Height) };
        commands.RSSetViewports(1, &viewport);
        commands.RSSetScissorRects(1, &scissor);
        ID3D12DescriptorHeap* heaps[]{ m_Targets.heap(), m_Samplers.Get() };
        commands.SetDescriptorHeaps(2, heaps);
        commands.SetGraphicsRootSignature(m_Root.Get());
        commands.SetPipelineState(m_Composite.Get());
        const float surface[s_SurfaceConstants]{ 0, std::min(opacity, 1.f), 0, 0, 0, 0, std::clamp(brightness, 0.f, 1.f) };
        commands.SetGraphicsRoot32BitConstants(s_Surface, s_SurfaceConstants, surface, 0);
        for (const auto slot : { s_ColourMap, s_LightMap }) commands.SetGraphicsRootDescriptorTable(slot, m_Targets.heap()->GetGPUDescriptorHandleForHeapStart());
        commands.SetGraphicsRootDescriptorTable(s_Sampler, m_Samplers->GetGPUDescriptorHandleForHeapStart());
        commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands.DrawInstanced(3, 1, 0, 0);
        m_Targets.retain(frame);
        m_Scene->retain(frame);
        frame.retain(m_Root.Get());
        frame.retain(m_Samplers.Get());
        frame.retain(m_Composite.Get());
        for (IUnknown* object : { static_cast<IUnknown*>(set->Sky.Get()), static_cast<IUnknown*>(set->Opaque.Get()), static_cast<IUnknown*>(set->CutOut.Get()), static_cast<IUnknown*>(set->Blended.Get()) })
            frame.retain(object);
        return true;
    }

    void PreviewRenderer::cover(const blackout::OutputFrame& frame, const Area& clip, float opacity)
    {
        const D3D12_RECT scissor{ std::max<LONG>(clip.Left, 0), std::max<LONG>(clip.Top, 0), std::min<LONG>(clip.Right, frame.Width), std::min<LONG>(clip.Bottom, frame.Height) };
        if (opacity <= 0 || scissor.right <= scissor.left || scissor.bottom <= scissor.top || !initialize(*frame.Device))
            return;
        auto& commands = *frame.Commands;
        const D3D12_CPU_DESCRIPTOR_HANDLE output{ SIZE_T(frame.Target) };
        commands.OMSetRenderTargets(1, &output, FALSE, nullptr);
        const D3D12_VIEWPORT viewport{ 0, 0, float(frame.Width), float(frame.Height), 0, 1 };
        commands.RSSetViewports(1, &viewport);
        commands.RSSetScissorRects(1, &scissor);
        commands.SetGraphicsRootSignature(m_Root.Get());
        commands.SetPipelineState(m_Cover.Get());
        const float surface[s_SurfaceConstants]{ 0, std::min(opacity, 1.f) };
        commands.SetGraphicsRoot32BitConstants(s_Surface, s_SurfaceConstants, surface, 0);
        commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        commands.DrawInstanced(3, 1, 0, 0);
        frame.retain(m_Root.Get());
        frame.retain(m_Cover.Get());
    }

    PreviewRenderer::Basis PreviewRenderer::basis(const Camera& camera) const
    {
        const float cosine = std::cos(camera.Pitch), sine = std::sin(camera.Pitch);
        Basis result;
        // the world is drawn as the game draws it: looking along +Z, +X lies to the left
        result.Right = { -std::cos(camera.Yaw), 0, std::sin(camera.Yaw) };
        result.Up = { -sine * std::sin(camera.Yaw), cosine, -sine * std::cos(camera.Yaw) };
        result.Forward = { cosine * std::sin(camera.Yaw), sine, cosine * std::cos(camera.Yaw) };
        result.Tall = std::tan(camera.FieldOfView / 2);
        result.Wide = result.Tall * float(m_Targets.width()) / float(m_Targets.height());
        return result;
    }

    blackout::SceneCamera PreviewRenderer::sceneCamera(const Camera& camera) const
    {
        const auto axes = basis(camera);
        blackout::SceneCamera result{};
        // row vectors: a world position times the view gives right, up and forward distances from the camera
        const std::array<float, 3>* columns[]{ &axes.Right, &axes.Up, &axes.Forward };
        for (int column = 0; column < 3; ++column)
        {
            const auto& axis = *columns[column];
            for (int row = 0; row < 3; ++row) result.View[row * 4 + column] = axis[row];
            result.View[12 + column] = -(axis[0] * camera.Position[0] + axis[1] * camera.Position[1] + axis[2] * camera.Position[2]);
        }
        result.View[15] = 1;
        auto& p = result.Projection;
        p[0] = 1 / axes.Wide;
        p[5] = 1 / axes.Tall;
        p[10] = s_Far / (s_Far - s_Near);
        p[11] = 1;
        p[14] = -s_Near * s_Far / (s_Far - s_Near);
        return result;
    }

    void PreviewRenderer::record(ID3D12GraphicsCommandList& commands, const Pipelines& pipelines, const Camera& camera, const blackout::SceneCamera& view, std::uint32_t anisotropy) const
    {
        const auto axes = basis(camera);
        const auto &right = axes.Right, &up = axes.Up, &forward = axes.Forward;
        const float tall = axes.Tall, wide = axes.Wide;

        ID3D12DescriptorHeap* heaps[]{ m_Scene->heap(), m_Samplers.Get() };
        commands.SetDescriptorHeaps(2, heaps);
        commands.SetGraphicsRootSignature(m_Root.Get());
        auto sampler = m_Samplers->GetGPUDescriptorHandleForHeapStart();
        sampler.ptr += std::uint64_t(std::countr_zero(std::bit_floor(std::clamp(anisotropy, 1u, 16u)))) * m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
        commands.SetGraphicsRootDescriptorTable(s_Sampler, sampler);
        commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        float rows[16]{};
        const auto& haze = m_Scene->haze();
        const float surface[s_SurfaceConstants]{ 0, 1, haze[0], haze[1], haze[2], m_Scene->hasSky() ? s_HazeDensity : 0.f };
        commands.SetGraphicsRoot32BitConstants(s_Surface, s_SurfaceConstants, surface, 0);
        if (m_Scene->hasSky())
        {
            // the ray through a pixel: forward, plus the screen position along the stretched right and up
            for (int i = 0; i < 3; ++i)
            {
                rows[i] = right[i] * wide;
                rows[4 + i] = up[i] * tall;
                rows[12 + i] = forward[i];
            }
            commands.SetPipelineState(pipelines.Sky.Get());
            commands.SetGraphicsRoot32BitConstants(s_View, 16, rows, 0);
            commands.SetGraphicsRootDescriptorTable(s_ColourMap, m_Scene->sky());
            commands.SetGraphicsRootDescriptorTable(s_LightMap, m_Scene->sky());
            commands.DrawInstanced(3, 1, 0, 0);
        }

        // the shaders take the columns of view times projection, so passes see the camera the world was drawn with
        for (int column = 0; column < 4; ++column)
            for (int row = 0; row < 4; ++row)
            {
                float sum = 0;
                for (int k = 0; k < 4; ++k) sum += view.View[row * 4 + k] * view.Projection[k * 4 + column];
                rows[column * 4 + row] = sum;
            }
        commands.SetGraphicsRoot32BitConstants(s_View, 16, rows, 0);
        commands.IASetVertexBuffers(0, 1, &m_Scene->vertices());
        commands.IASetIndexBuffer(&m_Scene->indices());
        commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ID3D12PipelineState* bound{};
        for (const auto& draw : m_Scene->draws())
        {
            auto* pipeline = draw.Surface == SceneDraw::Kind::Opaque ? pipelines.Opaque.Get() : draw.Surface == SceneDraw::Kind::CutOut ? pipelines.CutOut.Get()
                                                                                                                                        : pipelines.Blended.Get();
            if (pipeline != bound)
                commands.SetPipelineState(bound = pipeline);
            const std::uint32_t lit = draw.Lightmap >= 0;
            commands.SetGraphicsRoot32BitConstants(s_Surface, 1, &lit, 0);
            commands.SetGraphicsRootDescriptorTable(s_ColourMap, m_Scene->texture(draw.Colour));
            commands.SetGraphicsRootDescriptorTable(s_LightMap, m_Scene->texture(draw.Lightmap));
            commands.DrawIndexedInstanced(draw.IndexCount, 1, draw.FirstIndex, draw.BaseVertex, 0);
        }
    }

    void PreviewRenderer::release(const blackout::OutputFrame& frame)
    {
        if (m_Scene)
            m_Scene->retain(frame);
        m_Scene.reset();
        m_Targets.retain(frame);
        m_Targets = {};
    }
}
