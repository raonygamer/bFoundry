#pragma once

#include <blackout/Export.hpp>

#include <blackout/apt/AptCharacter.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/ui/TextBindings.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace blackout::i18n
{
    class Captions;
}

namespace blackout::ui
{
    class MenuScript;
}

namespace blackout::ui::options
{
    struct OptionPage;

    // The runtime's rows on the title menu's CONTROLLER SETUP page, after its MANUALLY
    // CONFIGURE and in its ring of buttons, one for each link of page: copies of the stock
    // row, laid out under it as the stock rows are. A row's press goes to the title's
    // options page, for the page it links to to show over it.
    class BLACKOUT_API ControlSetup
    {
    public:
        // The game's page.
        static constexpr std::string_view Page = "ControllerSetup";

        // Adds the rows to the page shown, once, and lays them out; the index of the row
        // pressed, if one was.
        std::optional<std::size_t> update(MenuScript& script, TextBindings& texts, const i18n::Captions& captions, OptionPage& page, fixes::layout::MenuInput input);

        // The name of a row's button, in the movie's root, which its Back focuses again.
        static std::string_view buttonName(std::size_t index) noexcept;

    private:
        struct Row
        {
            GPointer<apt::CIH> Clip;
            TextBindings::Binding Caption;
        };

        bool bind(MenuScript& script, TextBindings& texts, OptionPage& page, GPointer<apt::CIH> holder);

        GPointer<apt::CIH> m_Holder;
        GPointer<apt::CIH> m_Anchor;
        float m_Pitch = 0.f;
        std::vector<Row> m_Rows;
    };
}
