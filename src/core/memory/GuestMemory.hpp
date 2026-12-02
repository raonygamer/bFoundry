#pragma once
#include <blackout/Core.hpp>

namespace core
{
    class GuestMemory
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        explicit GuestMemory(const blackout::ModAPI& api) :
            m_API(api)
        {
        }

        bool read(std::uint32_t address, void* output, std::size_t size) const;
        bool readSymbol(const char* name, std::uint32_t offset, void* output, std::size_t size) const;
        const blackout::ModAPI& m_API;
    };
}
