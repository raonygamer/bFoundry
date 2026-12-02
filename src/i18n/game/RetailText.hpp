#pragma once
#include <atomic>
#include <blackout/GPointer.hpp>
#include <map>
#include <mutex>
#include <string>

namespace localization
{
    class RetailText
    {
    public:
        static RetailText& instance();
        bool start(const blackout::ModAPI& api);
        bool bind(std::uint32_t stringID, const char* key);
        bool bindLiteral(std::uint32_t stringID, const char* literal);
        void stop();

    private:
        struct Row
        {
            const char* Key{};
            const char* Literal{};
            std::atomic<std::uint64_t> Revision{};
            std::atomic<std::uint32_t> Address{};
        };

        static void lookup(X86Context* cpu, std::uint8_t* base);
        std::uint32_t address(Row& row);
        blackout::GuestFunction m_Lookup{};
        std::map<std::uint32_t, Row> m_Rows;
        std::mutex m_Mutex;
        std::map<std::string, blackout::GPointer<char>, std::less<>> m_Strings;
    };
}
