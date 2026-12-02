#pragma once
#include <blackout/GPointer.hpp>
#include <optional>
#include <string_view>

namespace ui
{
    class MovieScript
    {
    public:
        MovieScript() = default;
        MovieScript(const MovieScript&) = delete;
        MovieScript& operator=(const MovieScript&) = delete;

        static float number(std::uint32_t value);
        static std::optional<int> integer(std::uint32_t value);
        static std::string_view text(std::uint32_t value);
        bool setString(std::string_view path, std::string_view value);
        bool setMemberString(X86Context& cpu, std::uint32_t clip, const char* key, const char* value);
        bool call(std::string_view path, std::string_view method);
        void release();

    private:
        bool prepare(std::string_view first, std::string_view second);
        blackout::GPointer<char> m_First, m_Second;
        std::size_t m_Capacity{};
    };
}
