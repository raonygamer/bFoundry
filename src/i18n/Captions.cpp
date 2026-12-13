#include <foundry/i18n/Captions.hpp>

#include <algorithm>
#include <cctype>

namespace foundry::i18n
{
    namespace
    {
        /// Checks whether a byte can extend an English phrase match.
        ///
        /// @param c Neighboring byte at a potential word boundary.
        /// @return True for an alphanumeric or non-ASCII byte.
        bool IsWord(char c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) != 0 || static_cast<unsigned char>(c) >= 128;
        }
    }

    void Captions::Refresh(Index& index) const
    {
        index.Owner = &catalog;
        index.Revision = catalog.GetRevision();
        index.Phrases.clear();
        index.Keys.clear();
        const std::string language = catalog.GetActive();
        for (const auto& [key, english] : catalog.GetDefaults())
        {
            bool found = false;
            std::string text = catalog.GetText(language, key, {}, found);
            if (!found)
            {
                continue;
            }
            std::string upper = Message::Upper(text);
            const auto [kept, inserted] = index.Keys.emplace(key, Phrase{ english, std::move(text), std::move(upper) });
            if (english != kept->second.Text)
            {
                index.Phrases.push_back(kept->second);
            }
        }
        std::ranges::stable_sort(index.Phrases, std::ranges::greater(), [](const Phrase& phrase)
        {
            return phrase.English.size();
        });
    }

    std::string Captions::Render(std::string_view text, bool caps) const
    {
        thread_local Index ThreadIndex;
        if (ThreadIndex.Owner != &catalog || ThreadIndex.Revision != catalog.GetRevision())
        {
            Refresh(ThreadIndex);
        }
        if (const auto key = ThreadIndex.Keys.find(text); key != ThreadIndex.Keys.end())
        {
            return caps ? key->second.Upper : key->second.Text;
        }
        if (ThreadIndex.Phrases.empty())
        {
            return std::string(text);
        }
        std::string result;
        for (std::size_t position = 0; position < text.size();)
        {
            if (position == 0 || !IsWord(text[position - 1]))
            {
                const auto phrase = std::ranges::find_if(ThreadIndex.Phrases, [&](const Phrase& candidate)
                {
                    const std::size_t end = position + candidate.English.size();
                    return end <= text.size() && (end == text.size() || !IsWord(text[end])) && std::ranges::equal(text.substr(position, candidate.English.size()), candidate.English, [](unsigned char a, unsigned char b)
                    {
                        return std::toupper(a) == std::toupper(b);
                    });
                });
                if (phrase != ThreadIndex.Phrases.end())
                {
                    result += caps ? phrase->Upper : phrase->Text;
                    position += phrase->English.size();
                    continue;
                }
            }
            result += text[position++];
        }
        return result;
    }
}
