#pragma once
#include <array>
#include <atomic>
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
#include <condition_variable>
#include <d3d12.h>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <wrl/client.h>

namespace cinematics
{
    struct DecodedFrame
    {
        ~DecodedFrame()
        {
            if (Storage)
                DestroyStorage(Storage);
        }
        std::shared_ptr<const blackout::BufferedVideoDecoder> Decoder;
        void* Storage{};
        void (*DestroyStorage)(void*){};
        ID3D12Resource* RGBA{};
        ID3D12Fence* Ready{};
        std::uint64_t FenceValue{};
        std::vector<std::uint8_t> Pixels;
        blackout::VideoTextureFrame Texture{};
        std::int64_t Timestamp{ -1 };
        unsigned Generation{};
    };

    class FrameQueue
    {
    public:
        FrameQueue(std::shared_ptr<const blackout::BufferedVideoDecoder> decoder, std::string path, ID3D12Device* device);
        ~FrameQueue();
        void attachDevice(ID3D12Device* device);
        void request(std::int64_t timestamp);
        void rewind();
        void stop();
        bool finished() const
        {
            return m_Finished.load();
        }
        std::shared_ptr<const DecodedFrame> sample(std::int64_t timestamp);

    private:
        void run();
        std::shared_ptr<const blackout::BufferedVideoDecoder> m_Decoder;
        const std::string m_Path;
        Microsoft::WRL::ComPtr<ID3D12Device> m_Device;
        std::mutex m_Mutex;
        std::condition_variable m_Changed;
        std::array<std::shared_ptr<DecodedFrame>, 6> m_Frames{};
        std::int64_t m_Target{}, m_Latest{ -1 };
        unsigned m_Generation{};
        bool m_Stop{};
        std::atomic<bool> m_Finished{};
        std::thread m_Worker;
    };
}
