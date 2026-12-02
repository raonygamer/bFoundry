#pragma once
#include "InlineFont.hpp"
#include <blackout/ModAPI.hpp>
#include <memory>
#include <mutex>

namespace presentation
{
    class InlineRenderer
    {
    public:
        static bool start(const blackout::ModAPI& api);
        static void stop();

    private:
        static void text(X86Context* cpu, std::uint8_t* base);
        static void layout(X86Context* cpu, std::uint8_t* base);
        static void quads(X86Context* cpu, std::uint8_t* base);
        static void renderText(X86Context* cpu, std::uint8_t* base, bool pickup);
        static InlineRenderer s_Instance;
        std::mutex m_Mutex;
        std::vector<std::unique_ptr<InlineFont>> m_Fonts;
        blackout::GuestFunction m_Text{}, m_Layout{}, m_Quads{};
    };
}
