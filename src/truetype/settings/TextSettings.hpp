#pragma once
#include <blackout/ModAPI.hpp>

namespace fonts
{
    class TextSettings
    {
    public:
        static bool publish(const blackout::ModAPI& api);

    private:
        enum class Control
        {
            Reconstruction,
            AAStrength,
            GlyphSpacing
        };

        static bool enabled(int control);
        static void value(int control, int step, char* text, std::size_t size);
        static void reset();
        void apply() const;
        void save() const;
        static TextSettings s_Instance;
        const blackout::ModAPI* m_API{};
        bool m_Reconstruction{ true }, m_Spacing{ true };
        int m_AA{ 100 };
    };
}
