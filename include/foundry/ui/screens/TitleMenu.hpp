#pragma once

#include <foundry/events/Event.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace foundry::fixes::layout
{
    struct FrontEnd;
}

// The title menu, the runtime's in place of the front end's blacktitlemenu and
// blacktitlemenu2 movies: a column of buttons, which mods may add to, take from and reorder
// as it is made (TitleMenuBuilding). See docs/front-end-pages.md.
namespace foundry::ui::screens
{
    // What a button reads.
    struct MenuLabel
    {
        enum class Source : std::uint8_t
        {
            // A game string by its "$" name, as "$FE_OPTIONS", asked of the game's string
            // lookup again as the language changes.
            GameString,
            // A runtime or mod text by its I18n key, as "my-mod/extras".
            Text,
            // Text shown as it is.
            Literal,
        };

        Source From = Source::Literal;
        std::string Value;
        // A game string's ID, where its name is not known: the game's lookup is asked for it
        // where Value is empty.
        std::uint32_t ID = 0;

        static MenuLabel gameString(std::string name)
        {
            return { Source::GameString, std::move(name), 0 };
        }

        static MenuLabel gameString(std::uint32_t id)
        {
            return { Source::GameString, {}, id };
        }

        static MenuLabel text(std::string key)
        {
            return { Source::Text, std::move(key), 0 };
        }

        static MenuLabel literal(std::string text)
        {
            return { Source::Literal, std::move(text), 0 };
        }
    };

    // Opens a page of the front end, as a movie's button's actionSelectPage does.
    struct OpenPage
    {
        std::string Page;
    };

    // Runs on the title's thread as the button is confirmed, and calls the game through its
    // named functions (black::); returns whether it acted, which the confirm sound says.
    using MenuCallback = std::function<bool(fixes::layout::FrontEnd&)>;

    // What confirming a button does; nothing, with the cancel sound, where it is empty.
    using MenuAction = std::variant<std::monostate, OpenPage, MenuCallback>;

    struct MenuButton
    {
        // What a mod finds it by: the runtime's are "continue-mission", "start-mission",
        // "options" and "operator-profile"; a mod's start with its ID.
        std::string ID;
        MenuLabel Label;
        MenuAction Action;
    };

    // Which of the game's two title menus: blacktitlemenu, for a profile that has played, or
    // blacktitlemenu2, for a new one.
    enum class TitleMenuSet : std::uint8_t
    {
        Continue,
        NewProfile,
    };

    // Published on the title's thread as a title menu is made, each time the front end loads
    // it, with its buttons, top to bottom, which handlers may change: Up and Down move
    // through them in this order, wrapping, and Focus is the one focused as it opens,
    // clamped to them. A menu left without buttons shows none and takes no confirm.
    class TitleMenuBuilding final : public events::EventOf<TitleMenuBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.title-menu.building";

        TitleMenuBuilding(TitleMenuSet set, std::vector<MenuButton>& buttons) noexcept :
            Set(set),
            Buttons(buttons)
        {
        }

        // The button whose ID is id, or null.
        MenuButton* find(std::string_view id) noexcept
        {
            for (MenuButton& button : Buttons)
            {
                if (button.ID == id)
                {
                    return &button;
                }
            }
            return nullptr;
        }

        const TitleMenuSet Set;
        std::vector<MenuButton>& Buttons;
        std::size_t Focus = 0;
    };
}
