#include "GuestMemory.hpp"
#include <limits>

namespace core
{
    bool GuestMemory::read(std::uint32_t address, void* output, std::size_t size) const
    {
        return m_API.readGuest(address, output, size) != 0;
    }

    bool GuestMemory::readSymbol(const char* name, std::uint32_t offset, void* output, std::size_t size) const
    {
        auto symbol = m_API.findSymbol(name);
        if (!symbol || offset > std::numeric_limits<std::uint32_t>::max() - symbol->GuestAddress)
            return false;
        return read(symbol->GuestAddress + offset, output, size);
    }

    bool GuestMemory::publish(const blackout::ModAPI& api)
    {
        static const GuestMemory s_Memory(api);
        static constexpr blackout::Core s_Service{
            [](std::uint32_t address, void* out, std::size_t size)
        {
            return s_Memory.read(address, out, size);
        },
            [](const char* name, std::uint32_t offset, void* out, std::size_t size)
        {
            return s_Memory.readSymbol(name, offset, out, size);
        }
        };
        return api.publishService(blackout::CoreService, &s_Service);
    }
}
