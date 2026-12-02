#pragma once
#include <cstdint>

namespace blackout
{
    struct GuestThreadSample
    {
        std::uint32_t ID, StackLimit, StackTop;
        std::uint32_t EAX, ECX, EDX, EBX, ESP, EBP, ESI, EDI;
    };

    // Samples running Xbox threads without pausing them. A callback receives a copy of the
    // registers and guest stack bounds. Stack memory can change independently after sampling.
    struct GuestInspection
    {
        using Visitor = void (*)(void*, const GuestThreadSample&);
        void (*VisitThreads)(void*, Visitor);
        bool (*IsCodeAddress)(std::uint32_t);

        void visitThreads(void* context, Visitor visitor) const
        {
            VisitThreads(context, visitor);
        }

        bool isCodeAddress(std::uint32_t address) const
        {
            return IsCodeAddress(address);
        }
    };

    inline constexpr char GuestInspectionService[] = "guest.inspection.1";
}
