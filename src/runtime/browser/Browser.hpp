#pragma once
#include "../menu/BrowserView.hpp"
#include "ModCatalog.hpp"
#include <array>
#include <blackout/GamepadBindings.hpp>
#include <blackout/InputPolling.hpp>
#include <blackout/KeyboardBindings.hpp>
#include <blackout/ModImport.hpp>
#include <blackout/PointerInput.hpp>
#include <blackout/ServiceDirectory.hpp>

namespace runtime
{
    class Browser
    {
    public:
        static bool publish(const blackout::ModAPI&);

    private:
        static Browser s_Instance;
        const blackout::ModsMenu* m_Manager{};
        const blackout::ModImport* m_Import{};
        const blackout::ServiceDirectory* m_Directory{};
        const blackout::NativeStage* m_Stage{};
        const blackout::MenuFont* m_Font{};
        const blackout::MenuGlyphs* m_Glyphs{};
        const blackout::KeyboardHardware* m_Keyboard{};
        const blackout::GamepadHardware* m_Controller{};
        const blackout::InputPolling* m_Ports{};
        const blackout::PointerInput* m_Pointer{};
        BrowserView m_View;
        ModCatalog m_Catalog;
        enum class Dialog
        {
            None,
            Import,
            Restart
        };
        Dialog m_Dialog{};
        bool m_Actions{}, m_Pending{}, m_Refresh{}, m_ConfirmRelease{};
        std::array<bool, 3> m_Held{};
        std::size_t m_Top{}, m_Index{}, m_ActionSlot{}, m_Scroll{}, m_PreviewPage{};
        std::uint64_t m_Revision{};
        std::vector<std::string> m_Lines, m_Preview;
        std::string m_Message;
        void refresh();
        void focus(std::size_t);
        bool open(const blackout::FullscreenMovie&, const blackout::MenuScript&);
        bool tick(const blackout::MenuScript&);
        bool navigate(const blackout::MenuScript&, std::size_t slot, bool quick);
        bool confirm(const blackout::MenuScript&, std::uint32_t focused);
        void render(const blackout::MenuScript&);
        const char* icon(const char* key, int pad) const;
        static void write(void*, const char*);
    };
}
