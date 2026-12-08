#include <foundry/i18n/Captions.hpp>

#include <algorithm>
#include <cctype>

namespace foundry::i18n
{
    namespace
    {
        bool word(char c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) != 0 || static_cast<unsigned char>(c) >= 128;
        }
    }

    void Captions::refresh(Index& index) const
    {
        index.Owner = &m_Catalog;
        index.Revision = m_Catalog.revision();
        index.Phrases.clear();
        index.Keys.clear();
        const std::string language = m_Catalog.active();
        for (const auto& [key, english] : m_Catalog.defaults())
        {
            bool found = false;
            std::string text = m_Catalog.text(language, key, {}, found);
            if (!found)
            {
                continue;
            }
            std::string upper = Message::upper(text);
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

    std::string Captions::render(std::string_view text, bool caps) const
    {
        thread_local Index s_Index;
        if (s_Index.Owner != &m_Catalog || s_Index.Revision != m_Catalog.revision())
        {
            refresh(s_Index);
        }
        if (const auto key = s_Index.Keys.find(text); key != s_Index.Keys.end())
        {
            return caps ? key->second.Upper : key->second.Text;
        }
        if (s_Index.Phrases.empty())
        {
            return std::string(text);
        }
        std::string result;
        for (std::size_t position = 0; position < text.size();)
        {
            if (position == 0 || !word(text[position - 1]))
            {
                const auto phrase = std::ranges::find_if(s_Index.Phrases, [&](const Phrase& candidate)
                {
                    const std::size_t end = position + candidate.English.size();
                    return end <= text.size() && (end == text.size() || !word(text[end])) && std::ranges::equal(text.substr(position, candidate.English.size()), candidate.English, [](unsigned char a, unsigned char b)
                    {
                        return std::toupper(a) == std::toupper(b);
                    });
                });
                if (phrase != s_Index.Phrases.end())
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
