#include <blackout/i18n/Internationalization.hpp>

#include <blackout/i18n/LanguageSetting.hpp>

#include <blackout/Logger.hpp>

namespace blackout::i18n
{
    namespace
    {
        // A giver's texts in the catalog, until it is destroyed.
        class CatalogSource final : public I18N::Source
        {
        public:
            CatalogSource(Catalog& catalog, Catalog::Owner owner) noexcept :
                m_Catalog(catalog),
                m_Owner(owner)
            {
            }

            ~CatalogSource() override
            {
                m_Catalog.detach(m_Owner);
            }

            bool language(const Language& language) override
            {
                return m_Catalog.language(m_Owner, language);
            }

            bool keys(std::span<const TextEntry> keys) override
            {
                return m_Catalog.keys(m_Owner, keys);
            }

            bool translations(std::string_view language, std::span<const TextEntry> translations, int priority) override
            {
                return m_Catalog.translations(m_Owner, language, translations, priority);
            }

            bool resources(std::string_view language, std::span<const TextResource> resources, int priority) override
            {
                return m_Catalog.resources(m_Owner, language, resources, priority);
            }

            bool asset(const std::filesystem::path& relative) override
            {
                return m_Catalog.asset(m_Owner, relative);
            }

            void clear() override
            {
                m_Catalog.clear(m_Owner);
            }

        private:
            Catalog& m_Catalog;
            Catalog::Owner m_Owner;
        };

        // The runtime's translations, each with its keys' owner.
        struct Translations
        {
            std::string_view Namespace;
            std::string_view Asset;
        };

        constexpr Translations Files[] = {
            { "blackout-i18n", "assets/translations/i18n.json" },
            { "blackout-audio", "assets/translations/audio.json" },
            { "blackout-display", "assets/translations/display.json" },
            { "blackout-input", "assets/translations/input.json" },
            { "blackout-interface", "assets/translations/interface.json" },
            { "blackout-cinematics", "assets/translations/cinematics.json" },
            { "blackout-truetype", "assets/translations/truetype.json" },
        };
    }

    Internationalization::Internationalization(bjit::Recompiler& recompiler, const GSymbolTable& symbols, const brunner::Disc* disc, const std::filesystem::path& own) :
        m_Owner(m_Catalog.attach("blackout-runtime", own)),
        m_Text(m_Catalog),
        m_Captions(m_Catalog),
        m_Game(m_Catalog, m_Owner, disc),
        m_Hooks(recompiler)
    {
        for (const Translations& file : Files)
        {
            if (!m_Catalog.asset(m_Owner, file.Asset, file.Namespace))
            {
                Logger::warn("the translations in {} cannot be read", file.Asset);
            }
        }
        m_Text.hook(m_Hooks, symbols);
        m_Game.install(m_Hooks);
    }

    std::unique_ptr<I18N::Source> Internationalization::attach(std::string_view id, const std::filesystem::path& directory) const
    {
        const Catalog::Owner owner = m_Catalog.attach(std::string(id), directory);
        return owner != 0 ? std::make_unique<CatalogSource>(m_Catalog, owner) : nullptr;
    }

    std::vector<Language> Internationalization::languages() const
    {
        return m_Catalog.languages();
    }

    bool Internationalization::select(std::string_view language) const
    {
        if (m_Setting)
        {
            return m_Setting->select(std::string(language));
        }
        const std::string tag = Message::canonical(language);
        if (tag.empty())
        {
            return false;
        }
        m_Catalog.prefer(tag);
        return true;
    }

    std::string Internationalization::selected() const
    {
        return m_Catalog.active();
    }

    bool Internationalization::hasKey(std::string_view key) const
    {
        return m_Catalog.hasKey(key);
    }

    bool Internationalization::hasTranslation(std::string_view language, std::string_view key) const
    {
        return m_Catalog.hasTranslation(language, key);
    }

    std::string Internationalization::text(std::string_view language, std::string_view key, std::span<const TextArgument> arguments) const
    {
        bool found = false;
        return m_Catalog.text(language, key, arguments, found);
    }

    std::string Internationalization::resource(std::string_view language, std::string_view key, TextDomain kind) const
    {
        return m_Catalog.resource(language, key, kind);
    }

    std::string Internationalization::caption(std::string_view text, bool caps) const
    {
        return m_Captions.render(text, caps);
    }

    std::uint64_t Internationalization::revision() const noexcept
    {
        return m_Catalog.revision();
    }
}
