#pragma once
#include "FrameQueue.hpp"
#include "MovieABI.hpp"
#include <array>
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
#include <chrono>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace cinematics
{
    class MoviePlayback
    {
    public:
        static MoviePlayback& instance();
        bool load(const blackout::ModAPI& api, const char* directory);
        void unload();

    private:
        struct Presentation
        {
            std::uint32_t Data{};
            std::int64_t Timestamp{};
            std::chrono::steady_clock::time_point FirstDraw{};
            std::int64_t Interval{};
        };
        struct Movie
        {
            std::unique_ptr<FrameQueue> Queue;
            std::array<Presentation, 2> Surfaces;
            unsigned NextSurface{};
            std::int64_t PreviousTimestamp{ -1 };
        };
        void open(const OpenFrame& frame);
        void release(const HandleFrame& frame);
        void reset(const HandleFrame& frame);
        void present(const NextFrame& frame);
        bool acquire(std::uint32_t data, blackout::VideoSurface& frame);
        const blackout::ModAPI* m_API{};
        std::shared_ptr<const blackout::BufferedVideoDecoder> m_Decoder;
        blackout::GuestFunction m_Open{}, m_Release{}, m_Reset{}, m_Next{};
        std::map<std::string, std::filesystem::path> m_Paths;
        std::map<std::uint32_t, Movie> m_Movies;
        std::mutex m_Mutex;
        Microsoft::WRL::ComPtr<ID3D12Device> m_Device;
        std::vector<std::unique_ptr<FrameQueue>> m_Retired;
    };
}
