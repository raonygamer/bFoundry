#pragma once

#include <foundry/Export.hpp>

#include <foundry/i18n/Catalog.hpp>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::i18n
{
    /// Text as the runtime shows it, in the language shown: a key's text, or English text with the phrases the
    /// catalog translates in their place, whole words only, the longest first. Each thread keeps its own index of
    /// the phrases, rebuilt as the catalog changes.
    class FOUNDRY_API Captions
    {
    public:
        /// Uses a live catalog for menu captions.
        ///
        /// @param source Catalog that outlives the renderer.
        explicit Captions(const Catalog& source) noexcept :
            catalog(source)
        {
        }

        /// Resolves an exact key first, then searches English phrases longest first.
        ///
        /// @param text Key or English text to display.
        /// @param caps Whether translated portions use menu capitals.
        /// @return Translated caption with unmatched portions left unchanged.
        std::string Render(std::string_view text, bool caps) const;

    private:
        /// Cached renderings for one catalog key.
        struct Phrase
        {
            std::string English; ///< Default text matched at word boundaries.
            std::string Text;    ///< Translation in the active language.
            std::string Upper;   ///< Capitalized translation for menu labels.
        };

        /// Per-thread snapshot of keys and translatable phrases.
        struct Index
        {
            const Catalog* Owner = nullptr;                  ///< Source identity used to reject a cache from another catalog.
            std::uint64_t Revision = 0;                      ///< Generation observed at the beginning of the last refresh.
            std::map<std::string, Phrase, std::less<>> Keys; ///< Lookup table for exact qualified names.
            std::vector<Phrase> Phrases;                     ///< Changed translations ordered by decreasing English byte length.
        };

        /// Rebuilds one thread's lookup tables from the active catalog.
        ///
        /// @param index Cache to replace before matching.
        void Refresh(Index& index) const;

        const Catalog& catalog; ///< Borrowed source of keys, translations and revisions.
    };
}
