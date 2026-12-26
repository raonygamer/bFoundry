#include <foundry/platform/RunnerDigest.hpp>

#include <runner/platform/SharedLibrary.hpp>

#include <openssl/evp.h>

#include <memory>
#include <utility>

namespace foundry::platform
{
    namespace
    {
        using runner::platform::SharedLibrary;

        /// @param runtime Installed bFoundry root.
        /// @return An optional system provider or the packaged version for minimal installations.
        SharedLibrary Provider(const runner::package::Path& runtime)
        {
            for (const char* name : { "libcrypto.so.3", "libcrypto.so.4" })
            {
                if (auto library = SharedLibrary::Open(name))
                    return std::move(*library);
            }
            if (!runtime.IsEmpty())
            {
                auto library = SharedLibrary::OpenPackage(runtime / "lib/linux/amd64/update/libcrypto.so.3");
                if (library)
                    return std::move(*library);
            }
            throw std::runtime_error("SHA-256 provider unavailable");
        }
    }

    std::string RunnerDigest(const std::filesystem::path& file, const runner::package::Path& runtime, std::stop_token stop)
    {
        const auto library = Provider(runtime);
        const auto create = library.FindFunction<decltype(&EVP_MD_CTX_new)>("EVP_MD_CTX_new");
        const auto release = library.FindFunction<decltype(&EVP_MD_CTX_free)>("EVP_MD_CTX_free");
        const auto algorithm = library.FindFunction<decltype(&EVP_sha256)>("EVP_sha256");
        const auto init = library.FindFunction<decltype(&EVP_DigestInit_ex)>("EVP_DigestInit_ex");
        const auto add = library.FindFunction<decltype(&EVP_DigestUpdate)>("EVP_DigestUpdate");
        const auto finish = library.FindFunction<decltype(&EVP_DigestFinal_ex)>("EVP_DigestFinal_ex");
        if (!create || !release || !algorithm || !init || !add || !finish)
            throw std::runtime_error("SHA-256 provider incomplete");
        const std::unique_ptr<EVP_MD_CTX, decltype(release)> hash(create(), release);
        if (!hash || init(hash.get(), algorithm(), nullptr) != 1)
            throw std::runtime_error("Cannot initialize SHA-256");
        ReadForDigest(file, stop, [&](unsigned char* bytes, unsigned int count)
        {
            if (add(hash.get(), bytes, count) != 1)
                throw std::runtime_error("Cannot compute SHA-256");
        });
        Digest digest;
        unsigned int length = 0;
        if (finish(hash.get(), digest.data(), &length) != 1 || length != digest.size())
            throw std::runtime_error("Cannot finish SHA-256");
        return Hex(digest);
    }
}
