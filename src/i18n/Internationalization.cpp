#include <foundry/i18n/Internationalization.hpp>

#include <foundry/i18n/LanguageSetting.hpp>

#include <foundry/Logger.hpp>

namespace foundry::i18n
{
    namespace
    {
        // A giver's texts in the catalog, until it is destroyed.
        class CatalogSource final : public I18n::Source
        {
        public:
            CatalogSource(Catalog& target, Catalog::Owner giver) noexcept :
                catalog(target),
                owner(giver)
            {
            }

            ~CatalogSource() override
            {
                catalog.Detach(owner);
            }

            bool AddLanguage(const Language& language) override
            {
                return catalog.AddLanguage(owner, language);
            }

            bool Keys(std::span<const TextEntry> keys) override
            {
                return catalog.Keys(owner, keys);
            }

            bool Translations(std::string_view language, std::span<const TextEntry> translations, int priority) override
            {
                return catalog.Translations(owner, language, translations, priority);
            }

            bool Resources(std::string_view language, std::span<const TextResource> resources, int priority) override
            {
                return catalog.Resources(owner, language, resources, priority);
            }

            bool Asset(const std::filesystem::path& relative) override
            {
                return catalog.Asset(owner, relative);
            }

            void Clear() override
            {
                catalog.Clear(owner);
            }

        private:
            Catalog& catalog;
            Catalog::Owner owner;
        };

        // The runtime's translations, each with its keys' owner.
        struct Translations
        {
            std::string_view Namespace;
            std::string_view Asset;
        };

        constexpr Translations Files[] = {
            { "foundry-i18n", "assets/translations/i18n.json" },
            { "foundry-audio", "assets/translations/audio.json" },
            { "foundry-display", "assets/translations/display.json" },
            { "foundry-input", "assets/translations/input.json" },
            { "foundry-interface", "assets/translations/interface.json" },
            { "foundry-cinematics", "assets/translations/cinematics.json" },
            { "foundry-truetype", "assets/translations/truetype.json" },
        };
    }

    Internationalization::Internationalization(bjit::guest::Machine& machine, const runner::Disc* disc, const std::filesystem::path& own) :
        owner(catalog.Attach("bfoundry", own)),
        text(catalog),
        captions(catalog),
        game(catalog, owner, disc),
        hooks(machine)
    {
        for (const Translations& file : Files)
        {
            if (!catalog.Asset(owner, file.Asset, file.Namespace))
            {
                Logger::Warn("i18n: translations unreadable: {}", file.Asset);
            }
        }
        text.Hook(hooks);
        game.Install(hooks);
    }

    std::unique_ptr<I18n::Source> Internationalization::Attach(std::string_view id, const std::filesystem::path& directory) const
    {
        const Catalog::Owner attached = catalog.Attach(std::string(id), directory);
        return attached != 0 ? std::make_unique<CatalogSource>(catalog, attached) : nullptr;
    }

    std::vector<Language> Internationalization::GetLanguages() const
    {
        return catalog.GetLanguages();
    }

    bool Internationalization::Select(std::string_view language) const
    {
        if (setting)
        {
            return setting->Select(std::string(language));
        }
        const std::string tag = Message::Canonical(language);
        if (tag.empty())
        {
            return false;
        }
        catalog.Prefer(tag);
        return true;
    }

    std::string Internationalization::GetSelected() const
    {
        return catalog.GetActive();
    }

    bool Internationalization::HasKey(std::string_view key) const
    {
        return catalog.HasKey(key);
    }

    bool Internationalization::HasTranslation(std::string_view language, std::string_view key) const
    {
        return catalog.HasTranslation(language, key);
    }

    std::string Internationalization::Text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments) const
    {
        bool found = false;
        return catalog.GetText(language, key, arguments, found);
    }

    std::string Internationalization::Resource(std::string_view language, std::string_view key, TextDomain kind) const
    {
        return catalog.GetResourcePath(language, key, kind);
    }

    std::string Internationalization::Caption(std::string_view source, bool caps) const
    {
        return captions.Render(source, caps);
    }

    std::uint64_t Internationalization::GetRevision() const noexcept
    {
        return catalog.GetRevision();
    }
}
