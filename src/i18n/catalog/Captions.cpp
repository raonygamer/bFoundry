#include "Captions.hpp"
#include "Catalog.hpp"
#include "Message.hpp"
#include <algorithm>
#include <blackout/TextPresentation.hpp>
#include <cctype>

namespace localization
{
    namespace
    {
        bool word(char c)
        {
            return std::isalnum(static_cast<unsigned char>(c)) != 0 || static_cast<unsigned char>(c) >= 128;
        }

        struct Phrase
        {
            std::string English, Text, Upper;
        };

        class CaptionIndex
        {
        public:
            std::string render(std::string_view text, bool caps)
            {
                auto& catalog = Catalog::instance();
                if (m_Revision != catalog.revision())
                    refresh(catalog);
                if (auto it = m_Keys.find(text); it != m_Keys.end())
                    return caps ? it->second.Upper : it->second.Text;
                if (m_Phrases.empty())
                    return std::string(text);
                std::string result;
                for (std::size_t pos = 0; pos < text.size();)
                {
                    if (pos == 0 || !word(text[pos - 1]))
                    {
                        auto it = std::ranges::find_if(m_Phrases, [&](const Phrase& p)
                        {
                            auto end = pos + p.English.size();
                            return end <= text.size() && (end == text.size() || !word(text[end])) &&
                                   std::ranges::equal(text.substr(pos, p.English.size()), p.English, [](unsigned char a, unsigned char b)
                            {
                                return std::toupper(a) == std::toupper(b);
                            });
                        });
                        if (it != m_Phrases.end())
                        {
                            result += caps ? it->Upper : it->Text;
                            pos += it->English.size();
                            continue;
                        }
                    }
                    result += text[pos++];
                }
                return result;
            }

        private:
            void refresh(Catalog& catalog)
            {
                m_Revision = catalog.revision();
                m_Phrases.clear();
                m_Keys.clear();
                auto tag = catalog.active();
                for (const auto& [key, english] : catalog.defaults())
                {
                    bool found{};
                    auto text = catalog.text(tag.c_str(), key.c_str(), {}, found);
                    if (!found)
                        continue;
                    auto [it, inserted] = m_Keys.emplace(key, Phrase{ english, text, Message::upper(text, tag) });
                    if (english != text)
                        m_Phrases.push_back(it->second);
                }
                std::stable_sort(m_Phrases.begin(), m_Phrases.end(), [](auto& a, auto& b)
                {
                    return a.English.size() > b.English.size();
                });
            }

            std::uint64_t m_Revision{};
            std::map<std::string, Phrase, std::less<>> m_Keys;
            std::vector<Phrase> m_Phrases;
        };
    }

    std::string Captions::render(std::string_view text, bool caps)
    {
        thread_local CaptionIndex index;
        return index.render(text, caps);
    }

    bool Captions::publish(const blackout::ModAPI& api)
    {
        static constexpr blackout::TextPresentation s_Service{ [](const char* text, std::size_t size, bool caps, void* context, blackout::TextPresentation::Write write)
        {
            auto result = render({ text, size }, caps);
            write(context, result.data(), result.size());
        } };
        return api.publishService(blackout::TextPresentationService, &s_Service);
    }
}
