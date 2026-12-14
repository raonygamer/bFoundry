#pragma once

#include <foundry/events/Event.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace black
{
    struct FrontEnd;
}

namespace foundry::ui::screens
{
    /// What a button, a title or a text of a menu page reads.
    struct MenuLabel
    {
        /// Where the label's text comes from.
        enum class Source : std::uint8_t
        {
            /// A game string by its "$" name, as "$FE_OPTIONS", asked of the game's string
            /// lookup again as the language changes.
            GameString,
            /// A runtime or mod text by its I18n key, as "my-mod/extras".
            Text,
            Caption, ///< Translation key or translatable plain caption in menu capitals.
            /// Text shown as it is.
            Literal,
        };

        Source From = Source::Literal; ///< Where Value is looked up.
        /// The game string's "$" name, the I18n key or the text itself, as From says.
        std::string Value;
        /// A game string's ID, where its name is not known: the game's lookup is asked for it
        /// where Value is empty.
        std::uint32_t ID = 0;

        /// Selects the appropriate binding for an option caption.
        ///
        /// @param caption Game string starting with $, translation key or English text.
        /// @return Label following the language used for the menu.
        static MenuLabel Caption(std::string caption)
        {
            if (caption.starts_with('$'))
            {
                return GameString(std::move(caption));
            }
            return { Source::Caption, std::move(caption), 0 };
        }

        /// A game string by its "$" name.
        ///
        /// @param name The name, as "$FE_OPTIONS".
        /// @return The label.
        static MenuLabel GameString(std::string name)
        {
            return { Source::GameString, std::move(name), 0 };
        }

        /// A game string by its ID, where its name is not known.
        ///
        /// @param id The string's ID in the game's lookup.
        /// @return The label.
        static MenuLabel GameString(std::uint32_t id)
        {
            return { Source::GameString, {}, id };
        }

        /// A runtime or mod text by its I18n key.
        ///
        /// @param key The key, as "my-mod/extras".
        /// @return The label.
        static MenuLabel Text(std::string key)
        {
            return { Source::Text, std::move(key), 0 };
        }

        /// Text shown as it is.
        ///
        /// @param text The text.
        /// @return The label.
        static MenuLabel Literal(std::string text)
        {
            return { Source::Literal, std::move(text), 0 };
        }
    };

    /// Opens a page of the front end, as a movie's button's actionSelectPage does.
    struct OpenPage
    {
        std::string Page; ///< The page's name, as the front end knows it.
    };

    /// What a button does as it is confirmed: calls the game through its named functions
    /// (black::) and returns whether it acted, which the confirm sound says.
    ///
    /// @note Runs on the title's thread.
    using MenuCallback = std::function<bool(black::FrontEnd&)>;

    /// What confirming a button does; nothing, with the cancel sound, where it is empty.
    using MenuAction = std::variant<std::monostate, OpenPage, MenuCallback>;

    /// A button of the title menu, the runtime's in place of the front end's blacktitlemenu and
    /// blacktitlemenu2 movies: a column of buttons, which mods may add to, take from and
    /// reorder as it is made (TitleMenuBuilding). See docs/front-end-pages.md.
    struct MenuButton
    {
        /// What a mod finds it by: the runtime's are "continue-mission", "start-mission",
        /// "options", "operator-profile" and "quit"; a mod's start with its ID.
        std::string ID;
        MenuLabel Label;   ///< What it reads.
        MenuAction Action; ///< What confirming it does.
    };

    /// Which of the game's two title menus: blacktitlemenu, for a profile that has played, or
    /// blacktitlemenu2, for a new one.
    enum class TitleMenuSet : std::uint8_t
    {
        Continue,   ///< blacktitlemenu: CONTINUE MISSION, OPTIONS, OPERATOR PROFILE, QUIT.
        NewProfile, ///< blacktitlemenu2: START MISSION, OPTIONS, QUIT.
    };

    /// Published as a title menu is made, each time the front end loads it, with its buttons,
    /// top to bottom, which handlers may change.
    ///
    /// Up and Down move through the buttons in this order, wrapping, and Focus is the one
    /// focused as it opens, clamped to them. A menu left without buttons shows none and takes
    /// no confirm.
    ///
    /// @note Published on the title's thread.
    class TitleMenuBuilding final : public events::EventOf<TitleMenuBuilding>
    {
    public:
        static constexpr std::string_view Name = "foundry.title-menu.building"; ///< The event's name.

        /// The event for a menu being made.
        ///
        /// @param set Which of the two menus it is.
        /// @param buttons Its buttons, which the event refers to and handlers change in place.
        TitleMenuBuilding(TitleMenuSet set, std::vector<MenuButton>& buttons) noexcept :
            Set(set),
            Buttons(buttons)
        {
        }

        /// Finds a button by its ID.
        ///
        /// @param id The button's ID.
        /// @return The button, or null where none has @p id.
        MenuButton* Find(std::string_view id) noexcept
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

        const TitleMenuSet Set;           ///< Which of the two menus is being made.
        std::vector<MenuButton>& Buttons; ///< The menu's buttons, top to bottom.
        std::size_t Focus = 0;            ///< The button focused as the menu opens.
    };
}
