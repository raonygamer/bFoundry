#pragma once
#include "../animation/RowReveal.hpp"
#include "OptionLayout.hpp"
#include "OptionsEntries.hpp"
#include "OptionsViewport.hpp"

namespace ui
{
    class RootOptions
    {
        using Clip = blackout::movie::ClipHandle;

    public:
        static void commit(const blackout::MenuFrame& frame);
        static bool publish(const blackout::ModAPI& api);
        static bool layout(const blackout::MenuFrame& frame, RowReveal& reveal);

    private:
        bool tick(const blackout::MenuScript& script, const OptionLayout& layout);
        bool bind(const blackout::MenuScript& script, Clip holder, Clip anchor, const OptionLayout& layout);
        bool current(const blackout::MenuFrame& frame) const;
        void place(const blackout::MenuFrame& frame);
        static RootOptions s_Instance;
        const blackout::ModAPI* m_API{};
        const OptionLayout* m_Layout{};
        Clip m_Holder, m_Anchor;
        std::vector<OptionsLink> m_Links;
        std::vector<Clip> m_Buttons;
        OptionsViewport m_Viewport;
        std::uint64_t m_Revision{};
        std::string m_Return, m_RetailReturn;
    };
}
