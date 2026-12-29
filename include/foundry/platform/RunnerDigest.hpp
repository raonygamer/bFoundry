#pragma once

#include <foundry/platform/RunnerUpdate.hpp>

#include <array>
#include <format>
#include <fstream>
#include <stdexcept>

namespace foundry::platform
{
    /// Raw SHA-256 result.
    using Digest = std::array<unsigned char, 32>;
    constexpr unsigned int DigestBlockSize = 64 * 1024; ///< Shared size of native and JNI transfer buffers.

    /// Streams the installer into a platform digest, checking cancellation between chunks.
    /// @tparam Consume Callback which must accept all bytes or throw.
    /// @param file Verified-size download in a private staging directory.
    /// @param stop Cancellation token owned by the update job.
    /// @param consume Hash update callback receiving a borrowed buffer.
    template <typename Consume>
    void ReadForDigest(const std::filesystem::path& file, std::stop_token stop, Consume consume)
    {
        std::ifstream input(file, std::ios::binary);
        std::array<unsigned char, DigestBlockSize> buffer;
        while (input && !stop.stop_requested())
        {
            input.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
            if (const auto count = input.gcount())
                consume(buffer.data(), static_cast<unsigned int>(count));
        }
        if (stop.stop_requested() || input.bad() || !input.eof())
            throw std::runtime_error("Cannot read runner update");
    }

    /// @param digest Platform digest result.
    /// @return Hexadecimal text in GitHub's release format.
    inline std::string Hex(const Digest& digest)
    {
        std::string hex;
        hex.reserve(digest.size() * 2);
        for (auto value : digest)
            std::format_to(std::back_inserter(hex), "{:02x}", value);
        return hex;
    }
}
