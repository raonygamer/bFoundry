#pragma once
#include "MovieABI.hpp"
#include <blackout/VideoDecoder.hpp>
#include <blackout/VideoTexture.hpp>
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
        std::uint32_t Data{}, Width{}, Height{}, Pitch{};
        std::uint64_t Serial{};
    };
    struct Movie {
        void* Stream{};
        blackout::VideoFrame First{};
        std::array<Buffer, 2> Buffers;
        unsigned NextBuffer{};
    };
    bool open(const OpenFrame& frame);
    bool release(const HandleFrame& frame);
    bool reset(const HandleFrame& frame);
    bool next(const NextFrame& frame);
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
