#pragma once
#include <blackout/ModAPI.hpp>

namespace blackout
{
    inline constexpr std::uint32_t RuntimeABIVersion = 7;

    struct RuntimeGuest
    {
        const char* ImageSHA1;
        std::uint8_t* Base;
        using SymbolVisitor = void (*)(void*, const char*, std::uint32_t, GuestFunction);
        void (*VisitSymbols)(void*, SymbolVisitor);
        bool (*Accessible)(std::uint32_t, std::size_t);
        int (*Read)(std::uint32_t, void*, std::size_t);
        std::uint32_t (*Allocate)(std::uint32_t);
        bool (*Free)(std::uint32_t);
        std::uint32_t (*Reallocate)(std::uint32_t, std::uint32_t);
        bool (*Invoke)(GuestFunction, const std::uint32_t*, std::size_t, GuestCallResult*, const GuestRegisterArgument*, std::size_t);
    };

    struct RuntimeServices
    {
        // Publish consumes the lifetime token even when the name is occupied.
        bool (*Publish)(void* owner, bool (*active)(const void*), const char* name, const void* value, void* token, void (*release)(void*));
        ServiceLease (*Acquire)(const char*, const void* caller);
        void (*Release)(ServiceLease);
        void (*Remove)(void* owner);
        bool (*HasClient)(const void* owner);
        bool (*Suspend)(const void* owner);
        void (*Resume)(const void* owner);
        void (*Changed)();
    };

    using RuntimeGuestEntry = void (*)(X86Context&, std::uint8_t*);

    struct RuntimeHost
    {
        std::uint32_t Version, Size;
        RuntimeGuest Guest;
        RuntimeServices Services;
        void (*Log)(const char*);
        void* (*Window)();
        bool (*Restart)();
        // The dispatcher retains entries through process exit. Only expose resident runtime code.
        std::uint32_t (*ExposeGuestEntry)(RuntimeGuestEntry);
        // Optional XNet directed system-link search endpoint, copied during configuration.
        void (*SetSystemLinkEndpoint)(const char*);
    };

    struct Runtime
    {
        std::uint32_t Version, Size;
        // All paths are absolute UTF-8. The selected DLL stays mapped through process exit.
        bool (*Start)(const RuntimeHost*, const char* modsDirectory, const char* ownDirectory);
        void (*Shutdown)();
        bool (*WindowMessage)(void* window, std::uint32_t message, std::uintptr_t wParam, std::intptr_t lParam, std::intptr_t* result);
        // Optional, side-effect-free package validation before Start. A rejected DLL can be unmapped.
        using Report = void (*)(const char*);
        bool (*AcceptsPackage)(const char* directory, Report report){};

        bool compatible(std::uint32_t version) const
        {
            return Version == version && Size >= offsetof(Runtime, AcceptsPackage) && Start && Shutdown;
        }

        bool acceptsPackage(const char* directory, Report report) const
        {
            return Size < offsetof(Runtime, AcceptsPackage) + sizeof(AcceptsPackage) || !AcceptsPackage || AcceptsPackage(directory, report);
        }

        bool start(const RuntimeHost& host, const char* modsDirectory, const char* ownDirectory) const
        {
            return Start(&host, modsDirectory, ownDirectory);
        }

        void shutdown() const
        {
            Shutdown();
        }

        bool windowMessage(void* window, std::uint32_t message, std::uintptr_t wParam, std::intptr_t lParam, std::intptr_t* result) const
        {
            return WindowMessage && WindowMessage(window, message, wParam, lParam, result);
        }
    };

    using QueryRuntime = const Runtime* (*)(std::uint32_t);
}
