#pragma once
#include <blackout/GPointer.hpp>

namespace ui
{
    class MovieMembers
    {
    public:
        static std::uint32_t table(X86Context&, std::uint32_t object);
        static std::uint32_t find(std::uint32_t table, const char* key);
        static std::uint32_t get(X86Context&, std::uint32_t object, const char* key);
        static std::uint32_t method(X86Context& cpu, std::uint32_t object, const char* key);
        static bool set(X86Context&, std::uint32_t object, const char* key, std::uint32_t value);
        static std::uint32_t duplicate(X86Context&, std::uint32_t parent, const char* path, const char* name, const char* depth);
        static blackout::GPointer<const char> literal(const char* value);
        static void release();
    };
}
