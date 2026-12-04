#include "Textures.hpp"
#include "Library.hpp"
#include <blackout/Textures.hpp>
#include <memory>

namespace textures
{
    namespace
    {
        std::unique_ptr<Library> s_Library;
        const blackout::ModAPI* s_API{};
    }

    bool Textures::start(const blackout::ModAPI& api)
    {
        s_Library = std::make_unique<Library>(api);
        static constexpr blackout::TextureReplacements s_Replacements{ []
        {
            return s_Library ? s_Library->revision() : 0;
        }, []
        {
            return s_Library ? s_Library->arrivals() : 0;
        }, [](const blackout::GuestTexture& texture, const blackout::TextureOriginal& original, std::uint64_t* key, blackout::ResolvedTexture* result)
        {
            return s_Library ? s_Library->resolve(texture, original, *key, *result) : blackout::TextureResolution::Original;
        }, Library::release };
        s_API = &api;
        static constexpr blackout::TextureCatalog s_Catalog{ []
        {
            return s_Library ? static_cast<std::uint32_t>(s_Library->catalog().entries(*s_API).size()) : 0;
        }, [](std::uint32_t index, blackout::CatalogTexture* texture)
        {
            if (!s_Library || !texture)
                return false;
            const auto& entries = s_Library->catalog().entries(*s_API);
            if (index >= entries.size())
                return false;
            const auto& entry = entries[index];
            *texture = { entry.Key, entry.Format, entry.Width, entry.Height, entry.Names.data(), static_cast<std::uint32_t>(entry.Names.size()) };
            return true;
        }, [](std::uint32_t index, void* receiver, blackout::TextureOriginal::Receiver receive)
        {
            if (!s_Library || !receive)
                return false;
            const auto& entries = s_Library->catalog().entries(*s_API);
            Image image;
            if (index >= entries.size() || !s_Library->catalog().read(*s_API, entries[index], image))
                return false;
            receive(receiver, image.view());
            return true;
        } };
        static constexpr blackout::TextureUsages s_Usages{ [](std::uint32_t index, blackout::TextureUsage* usage)
        {
            if (!s_Library || !usage)
                return false;
            const auto& entries = s_Library->catalog().entries(*s_API);
            if (index >= entries.size())
                return false;
            *usage = { entries[index].Roles, entries[index].Levels };
            return true;
        } };
        return api.publishService(blackout::TextureCatalogService, &s_Catalog) && api.publishService(blackout::TextureUsageService, &s_Usages) &&
               api.publishService(blackout::TextureReplacementService, &s_Replacements);
    }

    Library* Textures::library()
    {
        return s_Library.get();
    }

    void Textures::stop()
    {
        s_Library.reset();
    }
}
