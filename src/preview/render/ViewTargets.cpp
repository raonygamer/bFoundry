#include "ViewTargets.hpp"
#include "Resources.hpp"
#include <initializer_list>
#include <utility>

namespace preview
{
    namespace
    {
        constexpr DXGI_FORMAT s_Colour = DXGI_FORMAT_R8G8B8A8_UNORM, s_Depth = DXGI_FORMAT_D32_FLOAT;

        ComPtr<ID3D12Resource> image(ID3D12Device& device, std::uint32_t width, std::uint32_t height, DXGI_FORMAT format, std::uint32_t samples, D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state)
        {
            const D3D12_HEAP_PROPERTIES properties{ D3D12_HEAP_TYPE_DEFAULT };
            D3D12_RESOURCE_DESC description{};
            description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
            description.Width = width;
            description.Height = height;
            description.DepthOrArraySize = description.MipLevels = 1;
            description.Format = format;
            description.SampleDesc.Count = samples;
            description.Flags = flags;
            D3D12_CLEAR_VALUE clear{ format };
            const bool target = flags & (D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
            ComPtr<ID3D12Resource> result;
            // reversed depth: far is 0, which the zeroed clear value already says
            device.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &description, state, target && format == s_Depth ? &clear : nullptr, IID_PPV_ARGS(&result));
            return result;
        }
    }

    bool ViewTargets::fit(const blackout::OutputFrame& frame, std::uint32_t width, std::uint32_t height, std::uint32_t samples)
    {
        if (m_Heap && width == m_Width && height == m_Height && samples == m_Samples)
            return true;
        retain(frame);
        *this = {};
        auto& device = *frame.Device;
        const bool resolves = samples > 1;
        m_Picture = image(device, width, height, s_Colour, 1, resolves ? D3D12_RESOURCE_FLAG_NONE : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        if (resolves)
            m_Colour = image(device, width, height, s_Colour, samples, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET);
        m_Depth = image(device, width, height, s_Depth, samples, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_DEPTH_WRITE);
        m_Targets = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, false);
        m_DepthTarget = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1, false);
        auto heap = createDescriptorHeap(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1, true);
        if (!m_Picture || (resolves && !m_Colour) || !m_Depth || !m_Targets || !m_DepthTarget || !heap)
        {
            *this = {};
            return false;
        }
        device.CreateRenderTargetView(resolves ? m_Colour.Get() : m_Picture.Get(), nullptr, m_Targets->GetCPUDescriptorHandleForHeapStart());
        device.CreateDepthStencilView(m_Depth.Get(), nullptr, m_DepthTarget->GetCPUDescriptorHandleForHeapStart());
        device.CreateShaderResourceView(m_Picture.Get(), nullptr, heap->GetCPUDescriptorHandleForHeapStart());
        m_Heap = std::move(heap);
        m_Width = width;
        m_Height = height;
        m_Samples = samples;
        return true;
    }

    void ViewTargets::retain(const blackout::OutputFrame& frame) const
    {
        for (IUnknown* object : { static_cast<IUnknown*>(m_Colour.Get()), static_cast<IUnknown*>(m_Depth.Get()), static_cast<IUnknown*>(m_Picture.Get()), static_cast<IUnknown*>(m_Heap.Get()) })
            if (object)
                frame.retain(object);
    }

    void ViewTargets::begin(ID3D12GraphicsCommandList& commands, const float (&clear)[4]) const
    {
        if (!m_Colour)
            transition(commands, *m_Picture.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        const auto colour = m_Targets->GetCPUDescriptorHandleForHeapStart();
        const auto depth = m_DepthTarget->GetCPUDescriptorHandleForHeapStart();
        commands.OMSetRenderTargets(1, &colour, FALSE, &depth);
        commands.ClearRenderTargetView(colour, clear, 0, nullptr);
        commands.ClearDepthStencilView(depth, D3D12_CLEAR_FLAG_DEPTH, 0, 0, 0, nullptr);
        const D3D12_VIEWPORT viewport{ 0, 0, float(m_Width), float(m_Height), 0, 1 };
        const D3D12_RECT scissor{ 0, 0, LONG(m_Width), LONG(m_Height) };
        commands.RSSetViewports(1, &viewport);
        commands.RSSetScissorRects(1, &scissor);
    }

    void ViewTargets::end(ID3D12GraphicsCommandList& commands) const
    {
        if (!m_Colour)
        {
            transition(commands, *m_Picture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            return;
        }
        transition(commands, *m_Colour.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        transition(commands, *m_Picture.Get(), D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_RESOLVE_DEST);
        commands.ResolveSubresource(m_Picture.Get(), 0, m_Colour.Get(), 0, s_Colour);
        transition(commands, *m_Picture.Get(), D3D12_RESOURCE_STATE_RESOLVE_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        transition(commands, *m_Colour.Get(), D3D12_RESOURCE_STATE_RESOLVE_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    }
}
