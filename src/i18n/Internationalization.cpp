#include <foundry/i18n/Internationalization.hpp>

#include <foundry/i18n/LanguageSetting.hpp>

#include <foundry/Logger.hpp>

namespace foundry::i18n
{
    namespace
    {
        /// A giver's texts in the catalog, until it is destroyed.
        class CatalogSource final : public I18n::Source
        {
        public:
            /// Adopts an existing registration.
            ///
            /// @param target Catalog that must outlive this source.
            /// @param giver Owner token to detach at destruction.
            CatalogSource(Catalog& target, Catalog::Owner giver) noexcept :
                catalog(target),
                owner(giver)
            {
            }

            /// Removes this contributor's languages, messages and resources.
            ~CatalogSource() override
            {
                catalog.Detach(owner);
            }

            /// Registers or updates a language description.
            ///
            /// @param language Tag, display name, fallback and supported domains.
            /// @return False for an invalid tag, missing name, invalid or self fallback, unknown domain bits or
            ///         detached source.
            bool AddLanguage(const Language& language) override
            {
                return catalog.AddLanguage(owner, language);
            }

            /// Registers a batch of English defaults.
            ///
            /// @param keys Qualified keys owned by this source and their nonempty English text, copied on
            ///        registration.
            /// @return False without changing entries if detached, a key lies outside the source namespace or a
            ///         value is empty.
            bool Keys(std::span<const TextEntry> keys) override
            {
                return catalog.Keys(owner, keys);
            }

            /// Supplies translations, including overrides of other sources' keys.
            ///
            /// @param language Language tag to register or query.
            /// @param translations Key and message pairs copied during registration.
            /// @param priority Higher values win across sources. Equal priorities favor the lexically first
            ///        source ID.
            /// @return False for a detached source, invalid language or key or empty text.
            bool Translations(std::string_view language, std::span<const TextEntry> translations, int priority) override
            {
                return catalog.Translations(owner, language, translations, priority);
            }

            /// Registers paths to localized assets.
            ///
            /// @param language Language tag to register or query.
            /// @param resources Key, path and domain records copied during registration.
            /// @param priority Higher values win across sources. Equal priorities favor the lexically first
            ///        source ID.
            /// @return False for a detached source, invalid language, key or domain or empty path.
            bool Resources(std::string_view language, std::span<const TextResource> resources, int priority) override
            {
                return catalog.Resources(owner, language, resources, priority);
            }

            /// Imports a JSON file atomically. It may declare languages with `id`, `display_name`, `fallback` and
            /// `domains`, default keys, translations by language, resources with `language`, `key`, `domain` and
            /// `path`, and a shared priority.
            ///
            /// @param relative JSON file within the contributor's directory.
            /// @return False without partial additions if the owner, files, paths or data are invalid.
            bool Asset(const std::filesystem::path& relative) override
            {
                return catalog.Asset(owner, relative);
            }

            /// Removes the contributed data while retaining the registration.
            void Clear() override
            {
                catalog.Clear(owner);
            }

        private:
            Catalog& catalog;     ///< Borrowed destination for this package.
            Catalog::Owner owner; ///< Contribution token released on destruction.
        };

        /// Built-in feature translation asset and its permitted key prefix.
        struct Translations
        {
            std::string_view Namespace; ///< Feature ID used for keys within the shared runtime source.
            std::string_view Asset;     ///< JSON filename relative to the runtime package.
        };

        /// Built-in translation assets loaded at runtime startup.
        constexpr Translations Files[] = {
            { "foundry-i18n", "assets/translations/i18n.json" },
            { "foundry-audio", "assets/translations/audio.json" },
            { "foundry-display", "assets/translations/display.json" },
            { "foundry-input", "assets/translations/input.json" },
            { "foundry-interface", "assets/translations/interface.json" },
            { "foundry-update", "assets/translations/updates.json" },
            { "foundry-cinematics", "assets/translations/cinematics.json" },
            { "foundry-truetype", "assets/translations/truetype.json" },
        };
    }

    Internationalization::Internationalization(bjit::guest::Machine& machine, const runner::Disc* disc, const runner::package::Path& own) :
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

    std::unique_ptr<I18n::Source> Internationalization::Attach(std::string_view id, const runner::package::Path& directory) const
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

    runner::package::Path Internationalization::Resource(std::string_view language, std::string_view key, TextDomain kind) const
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
