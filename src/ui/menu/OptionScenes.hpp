#pragma once
#include "OptionFooter.hpp"
#include "OptionList.hpp"
#include <atomic>
#include <string>
#include <vector>

namespace ui
{
    class OptionScenes
    {
    public:
        static void commit(const blackout::MenuFrame& frame);
        static bool layout(const blackout::MenuFrame& frame, RowReveal& reveal);
        static void release();
        static bool active();
        static void releaseInput();
        static bool inputReserved();
        static const blackout::MenuFont* fontMetrics();
        static bool openSetup(const char* provider, const char* parent, const char* button);
        static bool publish(const blackout::ModAPI& api);
        // whether a page of options that sits under DISPLAY or GRAPHICS lets the preview window open beside it
        static bool previewAllowed(const char* service);
        // the service of the DISPLAY page, which in the title menu is the game's own picture setup
        static const char* displayScreen();

    private:
        static bool open(const char* provider, std::size_t initialFocus);
        static bool openFrom(const char* provider, const char* parent);

        struct Location
        {
            std::string Service;
            std::size_t Focus{};
        };

        void select(Location location);
        // whether the page shown has the preview window
        bool previews(const std::string& source) const;
        bool begin(const char* provider, const OptionLayout& layout, const char* parent, std::size_t initialFocus = 0);
        static blackout::SceneResult tick(const char* page, const blackout::MenuScript& script);
        blackout::SceneResult update(const char* page, const blackout::MenuScript& script, bool& reserved);
        static OptionScenes s_Instance;
        std::atomic<bool> m_InputReserved{};
        std::string m_Reservation;
        const blackout::ModAPI* m_API{};
        std::string m_Source, m_RetailRows, m_Widgets, m_Commands, m_Links, m_BackPage, m_BackButton;
        std::vector<Location> m_Parents;
        Location m_Pending;
        std::uint32_t m_OutboundMain{};
        std::size_t m_ScreenCount{};
        bool m_Entered{}, m_ReturnFocus{};
        const OptionLayout* m_Layout{};
        OptionList m_List;
        OptionFooter m_Footer;
        std::string m_Actions;
    };
}
