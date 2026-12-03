// Draws units read from the disc with the preview renderer into bitmap files, without the game.
//
//   blackout-preview-test <views> <LevelDat.bin|-> <Unit_NN.bin>...
//
// Each line of <views> is: <output.bmp> width height samples anisotropy x y z yaw pitch fov, angles in degrees.
#include "preview/render/PreviewRenderer.hpp"
#include "preview/render/Resources.hpp"
#include <cstdio>
#include <cstring>
#include <dxgi1_4.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using Microsoft::WRL::ComPtr;

    std::vector<std::uint8_t> load(const char* path)
    {
        std::ifstream file(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
    }

    class Device
    {
    public:
        bool initialize()
        {
            if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_Device))))
                return false;
            const D3D12_COMMAND_QUEUE_DESC queue{ D3D12_COMMAND_LIST_TYPE_DIRECT };
            return SUCCEEDED(m_Device->CreateCommandQueue(&queue, IID_PPV_ARGS(&m_Queue))) &&
                   SUCCEEDED(m_Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_Allocator))) &&
                   SUCCEEDED(m_Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_Allocator.Get(), nullptr, IID_PPV_ARGS(&m_Commands))) &&
                   SUCCEEDED(m_Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_Fence)));
        }

        // a frame as the host hands one to an output pass, retaining until submit
        blackout::OutputFrame frame(std::uint32_t width, std::uint32_t height, D3D12_CPU_DESCRIPTOR_HANDLE target)
        {
            return { m_Device.Get(), m_Commands.Get(), width, height, 0, 0, float(width), float(height), this,
                     [](void*, std::uint64_t, std::uint32_t, blackout::FrameUpload&)
            {
                return false;
            },
                     [](void* self, IUnknown* object)
            {
                static_cast<Device*>(self)->m_Retained.emplace_back(object);
            },
                     target.ptr };
        }

        bool submit()
        {
            if (FAILED(m_Commands->Close()))
                return false;
            ID3D12CommandList* lists[]{ m_Commands.Get() };
            m_Queue->ExecuteCommandLists(1, lists);
            if (FAILED(m_Queue->Signal(m_Fence.Get(), ++m_Value)))
                return false;
            while (m_Fence->GetCompletedValue() < m_Value) Sleep(1);
            m_Retained.clear();
            return SUCCEEDED(m_Device->GetDeviceRemovedReason()) && SUCCEEDED(m_Allocator->Reset()) && SUCCEEDED(m_Commands->Reset(m_Allocator.Get(), nullptr));
        }

        ID3D12Device& device()
        {
            return *m_Device.Get();
        }

        ID3D12GraphicsCommandList& commands()
        {
            return *m_Commands.Get();
        }

    private:
        ComPtr<ID3D12Device> m_Device;
        ComPtr<ID3D12CommandQueue> m_Queue;
        ComPtr<ID3D12CommandAllocator> m_Allocator;
        ComPtr<ID3D12GraphicsCommandList> m_Commands;
        ComPtr<ID3D12Fence> m_Fence;
        std::vector<ComPtr<IUnknown>> m_Retained;
        std::uint64_t m_Value{};
    };

    bool save(const char* path, const std::uint8_t* pixels, std::uint32_t width, std::uint32_t height, std::uint32_t pitch)
    {
        BITMAPFILEHEADER file{ 0x4D42, DWORD(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + width * height * 4), 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) };
        BITMAPINFOHEADER info{ sizeof(BITMAPINFOHEADER), LONG(width), -LONG(height), 1, 32, BI_RGB };
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(&file), sizeof(file)).write(reinterpret_cast<const char*>(&info), sizeof(info));
        for (std::uint32_t y = 0; y < height; ++y) out.write(reinterpret_cast<const char*>(pixels + std::size_t(y) * pitch), width * 4);
        return bool(out);
    }
}

int main(int count, char** arguments)
{
    if (count < 4)
        return 2;
    preview::PreviewScene scene;
    for (int i = 3; i < count; ++i)
        if (!scene.addUnit(load(arguments[i])))
            std::printf("nothing to draw in %s\n", arguments[i]);
    if (std::strcmp(arguments[2], "-") && !scene.addSky(load(arguments[2])))
        std::printf("no sky in %s\n", arguments[2]);
    std::printf("%zu vertices, %zu indices, %zu draws, %zu textures\n", scene.Vertices.size(), scene.Indices.size(), scene.Draws.size(), scene.Textures.size());

    Device device;
    preview::PreviewRenderer renderer;
    if (!device.initialize() || !renderer.show(device.frame(1, 1, {}), scene) || !device.submit())
    {
        std::printf("the scene could not be uploaded\n");
        return 1;
    }
    std::ifstream views(arguments[1]);
    std::string path;
    std::uint32_t width, height, samples, anisotropy;
    preview::Camera camera;
    constexpr float s_Degrees = 3.14159265f / 180;
    int failures = 0;
    while (views >> path >> width >> height >> samples >> anisotropy >> camera.Position[0] >> camera.Position[1] >> camera.Position[2] >> camera.Yaw >> camera.Pitch >> camera.FieldOfView)
    {
        camera.Yaw *= s_Degrees;
        camera.Pitch *= s_Degrees;
        camera.FieldOfView *= s_Degrees;
        const D3D12_HEAP_PROPERTIES properties{ D3D12_HEAP_TYPE_DEFAULT };
        D3D12_RESOURCE_DESC description{ D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, width, height, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, { 1, 0 }, D3D12_TEXTURE_LAYOUT_UNKNOWN, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET };
        ComPtr<ID3D12Resource> target;
        auto& d3d = device.device();
        auto heap = preview::createDescriptorHeap(d3d, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, false);
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
        std::uint64_t bytes{};
        d3d.GetCopyableFootprints(&description, 0, 1, 0, &footprint, nullptr, nullptr, &bytes);
        const auto readback = preview::createBuffer(d3d, D3D12_HEAP_TYPE_READBACK, bytes, D3D12_RESOURCE_STATE_COPY_DEST);
        if (!heap || !readback || FAILED(d3d.CreateCommittedResource(&properties, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(&target))))
            return 1;
        const auto view = heap->GetCPUDescriptorHandleForHeapStart();
        d3d.CreateRenderTargetView(target.Get(), nullptr, view);
        auto& commands = device.commands();
        constexpr float s_Magenta[]{ 1, 0, 1, 1 };
        commands.ClearRenderTargetView(view, s_Magenta, 0, nullptr);
        const bool drawn = renderer.draw(device.frame(width, height, view), camera, { samples, anisotropy }, { 0, 0, std::int32_t(width), std::int32_t(height) }, { 0, 0, std::int32_t(width), std::int32_t(height) }, 1, 1);
        preview::transition(commands, *target.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        const D3D12_TEXTURE_COPY_LOCATION to{ readback.Get(), D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, { .PlacedFootprint = footprint } };
        const D3D12_TEXTURE_COPY_LOCATION from{ target.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX };
        commands.CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
        std::uint8_t* pixels{};
        if (!device.submit() || !drawn || FAILED(readback->Map(0, nullptr, reinterpret_cast<void**>(&pixels))) || !save(path.c_str(), pixels, width, height, footprint.Footprint.RowPitch))
        {
            std::printf("FAILED %s\n", path.c_str());
            ++failures;
            continue;
        }
        std::printf("drew %s\n", path.c_str());
    }
    return failures ? 1 : 0;
}
