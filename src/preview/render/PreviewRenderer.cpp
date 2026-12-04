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
        constexpr DXGI_FORMAT s_Colour = DXGI_FORMAT_R8G8B8A8_UNORM, s_Depth = DXGI_FORMAT_D32_FLOAT, s_Output = DXGI_FORMAT_B8G8R8A8_UNORM;
        constexpr std::uint32_t s_AnisotropyLevels = 5; // 1 to 16
        constexpr float s_Near = 0.1f;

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
                state.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
                state.DepthStencilState.DepthWriteMask = pass == Pass::Blended ? D3D12_DEPTH_WRITE_MASK_ZERO : D3D12_DEPTH_WRITE_MASK_ALL;
            }
            state.SampleMask = UINT_MAX;
            state.NumRenderTargets = 1;
            state.RTVFormats[0] = output ? s_Output : s_Colour;
            state.DSVFormat = output ? DXGI_FORMAT_UNKNOWN : s_Depth;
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
        *this = {};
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
        return true;
    }

    bool PreviewRenderer::replace(const blackout::OutputFrame& frame, TextureUpload& textures)
    {
        return m_Scene && m_Scene->replace(frame, textures);
    }

    bool PreviewRenderer::draw(const blackout::OutputFrame& frame, const Camera& camera, const Quality& quality, const Area& area, const Area& clip, float opacity, float brightness)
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
        record(commands, *set, camera, quality.Anisotropy);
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

    void PreviewRenderer::record(ID3D12GraphicsCommandList& commands, const Pipelines& pipelines, const Camera& camera, std::uint32_t anisotropy) const
    {
        const float cosine = std::cos(camera.Pitch);
        const float forward[]{ cosine * std::sin(camera.Yaw), std::sin(camera.Pitch), cosine * std::cos(camera.Yaw) };
        // the world is drawn as the game draws it: looking along +Z, +X lies to the left
        const float right[]{ -std::cos(camera.Yaw), 0, std::sin(camera.Yaw) };
        const float sine = std::sin(camera.Pitch);
        const float up[]{ -sine * std::sin(camera.Yaw), cosine, -sine * std::cos(camera.Yaw) };
        const float tall = std::tan(camera.FieldOfView / 2), wide = tall * float(m_Targets.width()) / float(m_Targets.height());

        ID3D12DescriptorHeap* heaps[]{ m_Scene->heap(), m_Samplers.Get() };
        commands.SetDescriptorHeaps(2, heaps);
        commands.SetGraphicsRootSignature(m_Root.Get());
        auto sampler = m_Samplers->GetGPUDescriptorHandleForHeapStart();
        sampler.ptr += std::uint64_t(std::countr_zero(std::bit_floor(std::clamp(anisotropy, 1u, 16u)))) * m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
        commands.SetGraphicsRootDescriptorTable(s_Sampler, sampler);
        commands.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        float view[16]{};
        const auto& haze = m_Scene->haze();
        const float surface[s_SurfaceConstants]{ 0, 1, haze[0], haze[1], haze[2], m_Scene->hasSky() ? s_HazeDensity : 0.f };
        commands.SetGraphicsRoot32BitConstants(s_Surface, s_SurfaceConstants, surface, 0);
        if (m_Scene->hasSky())
        {
            // the ray through a pixel: forward, plus the screen position along the stretched right and up
            for (int i = 0; i < 3; ++i)
            {
                view[i] = right[i] * wide;
                view[4 + i] = up[i] * tall;
                view[8 + i] = forward[i];
            }
            commands.SetPipelineState(pipelines.Sky.Get());
            commands.SetGraphicsRoot32BitConstants(s_View, 16, view, 0);
            commands.SetGraphicsRootDescriptorTable(s_ColourMap, m_Scene->sky());
            commands.SetGraphicsRootDescriptorTable(s_LightMap, m_Scene->sky());
            commands.DrawInstanced(3, 1, 0, 0);
        }

        const auto row = [&](float* to, const float (&axis)[3], float scale)
        {
            for (int i = 0; i < 3; ++i) to[i] = axis[i] / scale;
            to[3] = -(axis[0] * camera.Position[0] + axis[1] * camera.Position[1] + axis[2] * camera.Position[2]) / scale;
        };
        row(view, right, wide);
        row(view + 4, up, tall);
        row(view + 8, forward, 1);
        view[12] = s_Near; // reversed depth with the far plane at infinity
        commands.SetGraphicsRoot32BitConstants(s_View, 16, view, 0);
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
