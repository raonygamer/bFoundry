#pragma once
#include "FontEngine.hpp"
#include "truetype/layout/TextLayout.hpp"
#include <map>
#include <mutex>

namespace fonts
{
    class FontLibrary
    {
    public:
        static FontLibrary& instance();
        bool start(const blackout::ModAPI& api, const std::filesystem::path& directory);
        void stop();
        void setRetail(std::size_t slot, const std::shared_ptr<FontFace>& face);

        const FontEngine& engine() const
        {
            return m_Engine;
        }

        std::shared_ptr<FontFace> face(blackout::FontID id) const;
        std::shared_ptr<TextLayout> text(blackout::TextLayoutID id) const;
        blackout::FontClient attach(const blackout::ModAPI& owner);
        void detach(blackout::FontClient client);
        blackout::FontID find(std::string_view scoped) const;
        blackout::FontID file(blackout::FontClient client, const char* name, const char* filename, std::uint32_t index, bool asset);
        blackout::FontID memory(blackout::FontClient client, const char* name, const void* bytes, std::size_t size, std::uint32_t index);
        bool remove(blackout::FontClient client, blackout::FontID id);
        blackout::TextLayoutID layout(blackout::FontClient client, std::string_view utf8, const blackout::TextLayoutOptions& options);
        bool release(blackout::FontClient client, blackout::TextLayoutID id);

    private:
        struct Client
        {
            std::string ID;
            std::filesystem::path Directory;
        };

        struct RegisteredFace
        {
            blackout::FontClient Owner;
            std::string Name;
            std::shared_ptr<FontFace> Face;
        };

        struct RegisteredLayout
        {
            blackout::FontClient Owner;
            std::shared_ptr<TextLayout> Layout;
        };

        blackout::FontID insert(blackout::FontClient client, const char* name, std::shared_ptr<FontFace> face);
        mutable std::mutex m_Mutex;
        FontEngine m_Engine;
        std::map<blackout::FontClient, Client> m_Clients;
        std::map<blackout::FontID, RegisteredFace> m_Faces;
        std::map<std::string, blackout::FontID, std::less<>> m_Names;
        std::map<blackout::TextLayoutID, RegisteredLayout> m_Layouts;
        blackout::FontClient m_Builtins{};
        std::uint64_t m_Next{ 1 };
    };
}
