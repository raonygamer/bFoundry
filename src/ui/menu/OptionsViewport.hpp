#pragma once
#include "../animation/ClipViewport.hpp"
#include <blackout/FlashClip.hpp>
#include <blackout/MenuPage.hpp>
#include <span>
#include <vector>

namespace ui
{
    class OptionsViewport
    {
        using Clip = blackout::movie::ClipHandle;

        struct Part
        {
            Clip Handle;
            float Offset;
        };

        struct Row
        {
            Clip Label;
            float Y, Height;
            std::vector<Part> Parts;
            bool Visible{ true };
            bool Inherited{};
        };

    public:
        bool bind(const blackout::MenuScript& script, Clip holder, bool title, std::span<const Clip> extra, std::size_t leading, std::span<const Clip> moved);
        void prepare(Clip destination);
        void place(Clip focus);

        std::span<const float> authoredRows() const
        {
            return m_AuthoredRows;
        }

        std::span<const Clip> visible() const
        {
            return m_Visible;
        }

    private:
        float offsetFor(const Row& row) const;
        ClipViewport m_Window;
        float m_Offset{}, m_Height{};
        Clip m_Anchor;
        std::vector<float> m_AuthoredRows;
        std::vector<Row> m_Rows;
        std::vector<Clip> m_Visible;
    };
}
