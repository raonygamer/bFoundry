#pragma once
#include "MovieABI.hpp"
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
#include <chrono>
#include <memory>
#include <array>
#include <filesystem>
#include <map>
#include <mutex>
#include <vector>

namespace cinematics {
class MoviePlayback {
public:
    static MoviePlayback& instance();
    bool load(const blackout::ModAPI& api, const char* directory);
    void unload();
private:
    struct Buffer {
        std::vector<std::uint8_t> Pixels;
        std::uint32_t Width{}, Height{}, Pitch{};
        std::int64_t Milliseconds{};
        std::uint64_t Serial{};
    };
    struct Presentation {
        std::uint32_t Data{};
        std::int64_t Timestamp{};
        std::chrono::steady_clock::time_point FirstDraw{};
        std::vector<std::shared_ptr<const Buffer>> Frames;
    };
    struct Movie {
        void* Stream{};
        blackout::VideoFrame Pending{};
        std::shared_ptr<const Buffer> Last;
        std::array<Presentation, 2> Surfaces;
        unsigned NextSurface{};
        std::int64_t PreviousTimestamp{-1};
        bool Exhausted{};
    };
    void open(const OpenFrame& frame);
    void release(const HandleFrame& frame);
    void reset(const HandleFrame& frame);
    void present(const NextFrame& frame);
    bool acquire(std::uint32_t data, blackout::VideoTextureFrame& frame);
    const blackout::ModAPI* m_API{};
    const blackout::VideoDecoder* m_Decoder{};
    blackout::ServiceLease m_Lease{};
    blackout::GuestFunction m_Open{}, m_Release{}, m_Reset{}, m_Next{};
    std::map<std::string, std::filesystem::path> m_Paths;
    std::map<std::uint32_t, Movie> m_Movies;
    std::mutex m_Mutex;
    std::uint64_t m_Serial{};
};
}
