#include <foundry/platform/RunnerDigest.hpp>

#include <windows.h>

#include <bcrypt.h>

#include <memory>

namespace foundry::platform
{
    std::string RunnerDigest(const std::filesystem::path& file, const runner::package::Path&, std::stop_token stop)
    {
        BCRYPT_ALG_HANDLE provider = nullptr;
        if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0)))
            throw std::runtime_error("SHA-256 provider unavailable");
        const auto close = [](BCRYPT_ALG_HANDLE handle)
        {
            BCryptCloseAlgorithmProvider(handle, 0);
        };
        const std::unique_ptr<void, decltype(close)> algorithm(provider, close);
        BCRYPT_HASH_HANDLE raw = nullptr;
        if (!BCRYPT_SUCCESS(BCryptCreateHash(algorithm.get(), &raw, nullptr, 0, nullptr, 0, 0)))
            throw std::runtime_error("Cannot initialize SHA-256");
        const std::unique_ptr<void, decltype(&BCryptDestroyHash)> hash(raw, &BCryptDestroyHash);
        ReadForDigest(file, stop, [&](unsigned char* bytes, unsigned int count)
        {
            if (!BCRYPT_SUCCESS(BCryptHashData(hash.get(), bytes, count, 0)))
                throw std::runtime_error("Cannot compute SHA-256");
        });
        Digest digest;
        if (!BCRYPT_SUCCESS(BCryptFinishHash(hash.get(), digest.data(), static_cast<ULONG>(digest.size()), 0)))
            throw std::runtime_error("Cannot finish SHA-256");
        return Hex(digest);
    }
}
