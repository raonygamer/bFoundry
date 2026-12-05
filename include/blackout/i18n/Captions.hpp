#pragma once

#include <blackout/Export.hpp>

#include <blackout/i18n/Catalog.hpp>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace blackout::i18n
{
    // Text as the runtime shows it, in the language shown: a key's text, or English text
    // with the phrases the catalog translates in their place, whole words only, the longest
    // first. Each thread keeps its own index of the phrases, rebuilt as the catalog changes.
    class BLACKOUT_API Captions
    {
    public:
        explicit Captions(const Catalog& catalog) noexcept :
            m_Catalog(catalog)
        {
        }

        // text shown, in capitals where caps is set, as the menus show it.
        std::string render(std::string_view text, bool caps) const;

    private:
        struct Phrase
        {
            std::string English;
            std::string Text;
            std::string Upper;
        };

        struct Index
        {
            const Catalog* Owner = nullptr;
            std::uint64_t Revision = 0;
            std::map<std::string, Phrase, std::less<>> Keys;
            std::vector<Phrase> Phrases;
        };

        void refresh(Index& index) const;

        const Catalog& m_Catalog;
    };
}
