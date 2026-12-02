#pragma once
#include <atomic>
#include <blackout/I18N.hpp>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <tuple>
#include <vector>

namespace localization
{
    struct LanguageInfo
    {
        std::string ID, Name, Fallback;
        std::uint32_t Domains{};
    };

    struct Contribution
    {
        struct Value
        {
            std::string Text;
            int Priority;
        };

        std::map<std::string, LanguageInfo, std::less<>> Languages;
        std::map<std::string, std::string, std::less<>> Keys;
        std::map<std::pair<std::string, std::string>, Value> Translations;
        std::map<std::tuple<std::string, std::string, blackout::LocalizationDomain>, Value> Resources;
    };

    class Catalog
    {
    public:
        using Owner = blackout::LocalizationOwner;
        static Catalog& instance();
        Owner attach(std::string id, std::filesystem::path directory);
        void detach(Owner owner);
        void clear(Owner owner);
        bool language(Owner owner, const blackout::Language& value);
        bool keys(Owner owner, std::span<const blackout::TextKey> values);
        bool translations(Owner owner, const char* language, std::span<const blackout::Translation> values, int priority);
        bool resources(Owner owner, const char* language, std::span<const blackout::LanguageResource> values, int priority);
        bool asset(Owner owner, const char* relative, std::string_view keyNamespace = {});
        std::vector<LanguageInfo> languages() const;
        std::string active() const;
        void prefer(std::string tag);
        decltype(Contribution::Keys) defaults() const;
        bool hasKey(const char* key) const;
        bool hasTranslation(const char* tag, const char* key) const;
        std::string text(const char* tag, const char* key, std::span<const blackout::FormatArgument> args, bool& found) const;
        std::string resource(const char* tag, const char* key, blackout::LocalizationDomain domain) const;
        std::uint64_t revision() const;

    private:
        struct Source
        {
            std::string ID;
            std::filesystem::path Directory;
            Contribution Data;
        };

        void rebuild();
        std::vector<std::string> fallback(std::string tag) const;
        mutable std::mutex m_Mutex;
        std::map<Owner, Source> m_Sources;
        Contribution m_Index;
        std::string m_Preferred = "en-US", m_Active = "en-US";
        Owner m_Next{};
        std::atomic<std::uint64_t> m_Revision{};
    };
}
