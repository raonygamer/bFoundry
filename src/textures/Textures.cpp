#include "Textures.hpp"
#include "Library.hpp"
#include <memory>

namespace textures
{
    namespace
    {
        std::unique_ptr<Library> s_Library;
    }

    bool Textures::start(const blackout::ModAPI& api)
    {
        s_Library = std::make_unique<Library>(api);
        static constexpr blackout::TextureReplacements s_Replacements{ []
        {
            return s_Library ? s_Library->revision() : 0;
        }, [](const blackout::GuestTexture& texture, const blackout::TextureOriginal& original, std::uint64_t* key, blackout::ResolvedTexture* result)
        {
            return s_Library ? s_Library->resolve(texture, original, *key, *result) : blackout::TextureResolution::Original;
        }, Library::release };
        return api.publishService(blackout::TextureReplacementService, &s_Replacements);
    }

    void Textures::stop()
    {
        s_Library.reset();
    }
}
