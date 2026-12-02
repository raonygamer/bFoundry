#pragma once
#include <array>
#include <atomic>
#include <blackout/GPointer.hpp>
#include <forward_list>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace localization
{
    class RetailText
    {
    public:
        static RetailText& instance();
        bool start(const blackout::ModAPI& api);
        bool bind(std::uint32_t stringID, const char* key);
        bool bindLiteral(std::uint32_t stringID, const char* literal);

        blackout::GPointer<char> bindBuffer(std::uint32_t id, const char* name, std::size_t capacity);

        struct Substitution
        {
            std::string_view (*Argument)(std::uint32_t id);
            std::string (*Format)(std::string_view original, std::string_view argument);
        };

        bool bindSubstitution(std::span<const std::uint32_t> ids, Substitution substitution);
        void stop();

    private:
        struct Buffer
        {
            std::uint32_t ID;
            std::string Name;
            std::size_t Capacity;
            blackout::GPointer<char> Text;
            const Buffer* Next;
        };

        std::forward_list<Buffer> m_Buffers;
        std::array<std::atomic<const Buffer*>, 256> m_Buckets{};

        struct BoundSubstitution
        {
            Substitution Rule;
            std::string Source, Argument;
            std::uint32_t Address{};
            std::uint64_t Revision{};
        };

        struct Row
        {
            std::optional<BoundSubstitution> Expansion;
            const char* Key{};
            const char* Literal{};
            std::atomic<std::uint64_t> Revision{};
            std::atomic<std::uint32_t> Address{};
        };

        std::uint32_t substitute(std::uint32_t id, BoundSubstitution& row, blackout::GPointer<const char> original);
        std::uint32_t store(const std::string& value);
        static void lookup(X86Context* cpu, std::uint8_t* base);
        std::uint32_t address(Row& row);
        blackout::GuestFunction m_Lookup{};
        std::map<std::uint32_t, Row> m_Rows;
        std::mutex m_Mutex;
        std::map<std::string, blackout::GPointer<char>, std::less<>> m_Strings;
    };
}
