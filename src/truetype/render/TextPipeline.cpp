#include "TextPipeline.hpp"
#include <d3dcompiler.h>

namespace fonts
{
    namespace
    {
        constexpr char s_Shader[] = R"(
        struct Vertex {float2 position : POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0;};
        struct Fragment {float4 position : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR0;};
        cbuffer Screen : register(b0) {float2 scale;};
        Texture2D<float> atlas : register(t0);
        SamplerState glyphSampler : register(s0);
        Fragment vsMain(Vertex v) {
            Fragment f;
            f.position=float4(v.position*scale+float2(-1,1),0,1); f.uv=v.uv; f.color=v.color;
            return f;
        }
        float4 psMain(Fragment f) : SV_TARGET {
            float a=f.color.a*atlas.Sample(glyphSampler,f.uv);
            return float4(f.color.rgb*a,a);
        })";

        bool shader(const char* entry, const char* profile, ComPtr<ID3DBlob>& bytecode)
        {
            return SUCCEEDED(D3DCompile(s_Shader, sizeof(s_Shader) - 1, nullptr, nullptr, nullptr, entry, profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bytecode, nullptr));
        }
    }

    bool TextPipeline::initialize(ID3D12Device& device)
    {
        D3D12_DESCRIPTOR_RANGE srv{ D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0 };
        D3D12_ROOT_PARAMETER parameters[2]{};
        parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;
        parameters[0].Constants = { 0, 0, 2 };
        parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        parameters[1].DescriptorTable = { 1, &srv };
        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        sampler.MaxAnisotropy = 1;
        D3D12_ROOT_SIGNATURE_DESC signature{ 2, parameters, 1, &sampler, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT };
        ComPtr<ID3DBlob> blob, vs, ps;
        if (FAILED(D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, nullptr)) || FAILED(device.CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&m_Root))) || !shader("vsMain", "vs_5_0", vs) || !shader("psMain", "ps_5_0", ps))
            return false;
        const D3D12_INPUT_ELEMENT_DESC attributes[]{
            { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(TextVertex, X), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(TextVertex, U), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(TextVertex, RGBA), D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
        };
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
        state.pRootSignature = m_Root.Get();
        state.VS = { vs->GetBufferPointer(), vs->GetBufferSize() };
        state.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
        state.InputLayout = { attributes, 3 };
        state.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        state.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        state.RasterizerState.DepthClipEnable = TRUE;
        state.BlendState.RenderTarget[0] = { TRUE, FALSE, D3D12_BLEND_ONE, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD, D3D12_BLEND_ONE, D3D12_BLEND_INV_SRC_ALPHA, D3D12_BLEND_OP_ADD, D3D12_LOGIC_OP_NOOP, D3D12_COLOR_WRITE_ENABLE_ALL };
        state.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        state.SampleMask = UINT_MAX;
        state.NumRenderTargets = 1;
        state.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
        state.SampleDesc.Count = 1;
        state.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        return SUCCEEDED(device.CreateGraphicsPipelineState(&state, IID_PPV_ARGS(&m_Pipeline)));
    }

    void TextPipeline::bind(const blackout::OutputFrame& frame, GlyphAtlas& atlas) const
    {
        auto* list = frame.Commands;
        ID3D12DescriptorHeap* heap = atlas.heap();
        list->SetDescriptorHeaps(1, &heap);
        list->SetGraphicsRootSignature(m_Root.Get());
        list->SetPipelineState(m_Pipeline.Get());
        const float scale[]{ 2.f / frame.Width, -2.f / frame.Height };
        list->SetGraphicsRoot32BitConstants(0, 2, scale, 0);
        list->SetGraphicsRootDescriptorTable(1, heap->GetGPUDescriptorHandleForHeapStart());
        list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        frame.retain(m_Root.Get());
        frame.retain(m_Pipeline.Get());
        frame.retain(heap);
        frame.retain(atlas.texture());
    }

    void TextPipeline::draw(const blackout::OutputFrame& frame, const blackout::FrameUpload& vertices, std::uint32_t first, std::uint32_t count, const D3D12_RECT& clip) const
    {
        const D3D12_VERTEX_BUFFER_VIEW view{ vertices.GPUAddress + sizeof(TextVertex) * first, static_cast<UINT>(sizeof(TextVertex) * count), sizeof(TextVertex) };
        frame.Commands->IASetVertexBuffers(0, 1, &view);
        frame.Commands->RSSetScissorRects(1, &clip);
        frame.Commands->DrawInstanced(count, 1, 0, 0);
    }
}
