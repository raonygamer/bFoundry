#include <foundry/ui/menus/VirtualKeyboardScene.hpp>

#include <foundry/fixes/FrontEndLayout.hpp>
#include <foundry/ui/MenuFont.hpp>
#include <foundry/ui/PageScripts.hpp>
#include <foundry/ui/scene/SceneInput.hpp>
#include <foundry/ui/widgets/MovieClip.hpp>

#include <algorithm>
#include <array>
#include <variant>

namespace foundry::ui::menus
{
    namespace
    {
        // Apt's name for the movie.
        constexpr std::string_view MovieName = "virtualkeyboard";
        constexpr std::string_view Keyboard = "Main.Keyboard.";
        constexpr std::string_view Cursor = "Main.Keyboard.Cursor";
        constexpr std::string_view SymbolsText = "Main.Keyboard.T_symbols";
        constexpr std::string_view AccentsText = "Main.Keyboard.T_accents";
        constexpr std::string_view NameIn = "Str_KeyboardIn";
        constexpr std::string_view Selected = "FE_MemcardOptionSelected";
        constexpr std::string_view BackNative = "MemcardSelectOption";
        constexpr std::string_view UpdateNative = "FE_UpdateString";
        constexpr std::string_view DoneNative = "FE_KeyBoardDone";
        // Back's answer.
        constexpr std::int32_t BackOption = 1;
        constexpr std::size_t MaxLength = 19;
        // The size the name is shown and measured at, in Eurostile, the menus' font.
        constexpr std::int32_t NameSize = 20;
        // What the mode keys show: the mode they go to, or back to the letters.
        constexpr std::string_view ShowSymbols = "$FE_KEYBOARDSYMBOLS";
        constexpr std::string_view ShowAccents = "$FE_KEYBOARDACCENTS";
        constexpr std::string_view ShowAlphabet = "$FE_KEYBOARDALPHABET";
        // What the keyboard types, as Blackout Legacy took it: the keys' letters, digits and
        // symbols that are ASCII.
        constexpr std::string_view Typed = "abcdefghijklmnopqrstuvwxyz0123456789()&_^%\\/@#[]$;:'\"<>?!-*+={},.";

        // A character key: its name, as "a" for key_a and Text_a, and what it shows in each
        // mode, as the movie's KeyBoardChar holds them. The upper case is never shown.
        struct Character
        {
            std::string_view Name;
            std::string_view Alphabet;
            std::string_view Symbol;
            std::string_view Accent;
        };

        // The rows, top to bottom.
        constexpr std::array<Character, 10> TopRow = { {
            { "1", "1", "(", "1" },
            { "2", "2", ")", "2" },
            { "3", "3", "_&", "3" },
            { "4", "4", "__", "4" },
            { "5", "5", "^", "5" },
            { "6", "6", "%", "6" },
            { "7", "7", "\\", "7" },
            { "8", "8", "/", "8" },
            { "9", "9", "@", "9" },
            { "0", "0", "_#", "0" },
        } };
        constexpr std::array<Character, 10> MiddleTopRow = { {
            { "a", "a", "[", "à" },
            { "b", "b", "]", "á" },
            { "c", "c", "_$", "â" },
            { "d", "d", "£", "ä" },
            { "e", "e", "€", "è" },
            { "f", "f", "\\", "é" },
            { "g", "g", ";", "ê" },
            { "h", "h", ":", "ë" },
            { "i", "i", "'", "í" },
            { "j", "j", "\"", "í" },
        } };
        constexpr std::array<Character, 10> MiddleBottomRow = { {
            { "k", "k", "<", "î" },
            { "l", "l", ">", "ï" },
            { "m", "m", "?", "ò" },
            { "n", "n", "!", "ó" },
            { "o", "o", "¿", "ô" },
            { "p", "p", "¡", "ö" },
            { "q", "q", "-", "ù" },
            { "r", "r", "*", "ú" },
            { "s", "s", "+", "û" },
            { "t", "t", "=", "ü" },
        } };
        constexpr std::array<Character, 6> BottomRow = { {
            { "u", "u", "{", "ý" },
            { "v", "v", "}", "ÿ" },
            { "w", "w", "«", "ç" },
            { "x", "x", "»", "ß" },
            { "y", "y", ",", "ñ" },
            { "z", "z", ".", "æ" },
        } };
        constexpr std::size_t RowLength = TopRow.size();
        constexpr std::size_t BottomLength = BottomRow.size();
        // The middle bottom row's keys over the arrows, not over the bottom row's.
        constexpr std::size_t OverPrevious = 6;
        constexpr std::size_t OverNext = 8;

        std::string clipOf(std::string_view name)
        {
            return std::string(Keyboard) + std::string(name);
        }

        // The UTF-8 character text begins with.
        std::string_view firstCharacter(std::string_view text) noexcept
        {
            std::size_t end = text.empty() ? 0 : 1;
            while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
            {
                ++end;
            }
            return text.substr(0, end);
        }
    }

    VirtualKeyboardScene::VirtualKeyboardScene(PageScripts& scripts) :
        MenuScene(scripts, std::string(MovieName))
    {
    }

    void VirtualKeyboardScene::prepare()
    {
        const std::optional<PageScripts::Value> name = scripts().variable(NameIn);
        const auto* const text = name ? std::get_if<std::string>(&*name) : nullptr;
        m_Name = text ? *text : std::string();
        m_Cursor = length();
        if (const std::optional<scene::Point> at = clip().position(Cursor))
        {
            m_CursorOrigin = at->X;
        }
        setBackFunction([this]
        {
            scripts().setVariable(Selected, BackOption);
            scripts().call(BackNative);
        });

        // The character keys, row by row, each typing what it shows.
        const auto addRow = [this](const auto& row)
        {
            const std::size_t first = m_Keys.size();
            for (const Character& character : row)
            {
                Button& button = addButton(clipOf("key_" + std::string(character.Name)));
                m_Keys.push_back({ .Pressed = &button, .Text = clipOf("Text_" + std::string(character.Name)), .Alphabet = character.Alphabet, .Symbol = character.Symbol, .Accent = character.Accent, .Shown = character.Alphabet });
                clip().setVariable(m_Keys.back().Text, std::string(character.Alphabet));
                const std::size_t index = m_Keys.size() - 1;
                button.SelectFunction = [this, index]
                {
                    // A leading '_' keeps the character after it.
                    const std::string_view shown = m_Keys[index].Shown;
                    type(firstCharacter(shown.starts_with('_') && shown.size() > 1 ? shown.substr(1) : shown));
                };
            }
            return first;
        };
        const std::size_t top = addRow(TopRow);
        const std::size_t middleTop = addRow(MiddleTopRow);
        const std::size_t middleBottom = addRow(MiddleBottomRow);
        const std::size_t bottom = addRow(BottomRow);
        const auto key = [this](std::size_t row, std::size_t index) -> Button*
        {
            return m_Keys[row + index].Pressed;
        };

        Button& space = addButton(clipOf("key_space"));
        Button& done = addButton(clipOf("key_done"));
        Button& backspace = addButton(clipOf("key_backspace"));
        Button& previous = addButton(clipOf("key_previous"));
        Button& next = addButton(clipOf("key_next"));
        Button& accents = addButton(clipOf("key_accents"));
        Button& symbols = addButton(clipOf("key_symbols"));
        setFocus(done);

        // The rows go round through the keys beside them: DONE beside the top row, ACCENTS
        // the middle top, SYMBOLS the middle bottom, BACKSPACE and the arrows the bottom.
        for (std::size_t index = 0; index < RowLength; ++index)
        {
            Button& upper = *key(top, index);
            upper.Left = index == 0 ? &done : key(top, index - 1);
            upper.Right = index == RowLength - 1 ? &done : key(top, index + 1);
            upper.Up = &space;
            upper.Down = key(middleTop, index);

            Button& middle = *key(middleTop, index);
            middle.Left = index == 0 ? &accents : key(middleTop, index - 1);
            middle.Right = index == RowLength - 1 ? &accents : key(middleTop, index + 1);
            middle.Up = key(top, index);
            middle.Down = key(middleBottom, index);

            Button& lower = *key(middleBottom, index);
            lower.Left = index == 0 ? &symbols : key(middleBottom, index - 1);
            lower.Right = index == RowLength - 1 ? &symbols : key(middleBottom, index + 1);
            lower.Up = key(middleTop, index);
            lower.Down = index < BottomLength ? key(bottom, index) : index < OverNext ? &previous
                                                                                      : &next;
        }
        for (std::size_t index = 0; index < BottomLength; ++index)
        {
            Button& last = *key(bottom, index);
            last.Left = index == 0 ? &backspace : key(bottom, index - 1);
            last.Right = index == BottomLength - 1 ? &previous : key(bottom, index + 1);
            last.Up = key(middleBottom, index);
            last.Down = &space;
        }
        const auto link = [](Button& button, Button* up, Button* down, Button* left, Button* right)
        {
            button.Up = up;
            button.Down = down;
            button.Left = left;
            button.Right = right;
        };
        link(done, &space, &accents, key(top, RowLength - 1), key(top, 0));
        link(accents, &done, &symbols, key(middleTop, RowLength - 1), key(middleTop, 0));
        link(symbols, &accents, &backspace, key(middleBottom, RowLength - 1), key(middleBottom, 0));
        link(space, key(bottom, 0), key(top, 0), nullptr, nullptr);
        link(backspace, &symbols, &space, &next, key(bottom, 0));
        link(previous, key(middleBottom, OverPrevious), &space, key(bottom, BottomLength - 1), &next);
        link(next, key(middleBottom, OverNext), &space, &previous, &backspace);

        done.SelectFunction = [this]
        {
            scripts().call(DoneNative, { m_Name });
        };
        accents.SelectFunction = [this]
        {
            setMode(m_Mode == Mode::Accents ? Mode::Alphabet : Mode::Accents);
        };
        symbols.SelectFunction = [this]
        {
            setMode(m_Mode == Mode::Symbols ? Mode::Alphabet : Mode::Symbols);
        };
        backspace.SelectFunction = [this]
        {
            backSpace();
        };
        previous.SelectFunction = [this]
        {
            moveCursor(-1);
        };
        next.SelectFunction = [this]
        {
            moveCursor(1);
        };
        space.SelectFunction = [this]
        {
            type(" ");
        };
        updateString();
        setWantsText(true);
    }

    void VirtualKeyboardScene::released()
    {
        setWantsText(false);
        m_Typed.clear();
    }

    void VirtualKeyboardScene::step(const scene::FrameTime&, scene::SceneInput& input)
    {
        if (wantsText())
        {
            m_Typed.insert(m_Typed.end(), input.text().begin(), input.text().end());
        }
    }

    void VirtualKeyboardScene::inputTaken(const fixes::layout::FrontEnd&)
    {
        // A character an update, as the keys type them.
        if (m_Typed.empty())
        {
            return;
        }
        char32_t character = m_Typed.front();
        m_Typed.pop_front();
        switch (character)
        {
        case U'\b':
            backSpace();
            return;
        case U' ':
            type(" ");
            return;
        case U'\r':
            scripts().call(DoneNative, { m_Name });
            return;
        default:
            break;
        }
        if (character >= U'A' && character <= U'Z')
        {
            character += U'a' - U'A';
        }
        if (character < 0x80 && Typed.contains(static_cast<char>(character)))
        {
            const char typed = static_cast<char>(character);
            type(std::string_view(&typed, 1));
        }
    }

    void VirtualKeyboardScene::type(std::string_view character)
    {
        if (character.empty() || length() >= MaxLength)
        {
            return;
        }
        m_Name.insert(byteOf(m_Cursor), character);
        ++m_Cursor;
        updateString();
    }

    void VirtualKeyboardScene::backSpace()
    {
        if (m_Cursor == 0)
        {
            return;
        }
        const std::size_t from = byteOf(m_Cursor - 1);
        m_Name.erase(from, byteOf(m_Cursor) - from);
        --m_Cursor;
        updateString();
    }

    void VirtualKeyboardScene::moveCursor(int by)
    {
        if (by < 0 ? m_Cursor == 0 : m_Cursor >= length())
        {
            return;
        }
        m_Cursor = by < 0 ? m_Cursor - 1 : m_Cursor + 1;
        placeCursor();
    }

    void VirtualKeyboardScene::setMode(Mode mode)
    {
        // Each mode key shows the mode it goes to, or the letters while its mode is on.
        clip().setVariable(SymbolsText, std::string(mode == Mode::Symbols ? ShowAlphabet : ShowSymbols));
        clip().setVariable(AccentsText, std::string(mode == Mode::Accents ? ShowAlphabet : ShowAccents));
        m_Mode = mode;
        for (Key& key : m_Keys)
        {
            key.Shown = mode == Mode::Symbols ? key.Symbol : mode == Mode::Accents ? key.Accent
                                                                                   : key.Alphabet;
            clip().setVariable(key.Text, std::string(key.Shown));
        }
    }

    void VirtualKeyboardScene::updateString()
    {
        const std::string before = m_Name.substr(0, byteOf(m_Cursor));
        scripts().call(UpdateNative, { before, std::to_string(NameSize), m_Name });
        placeCursor();
    }

    void VirtualKeyboardScene::placeCursor()
    {
        // As the game's FE_UpdateCursor measured it for UpdateCursorCallBack: the name's
        // first characters in Eurostile at NameSize.
        const GPointer<const Font> font = menuFont();
        const float width = font ? measure(font, std::string_view(m_Name).substr(0, byteOf(m_Cursor))) * static_cast<float>(NameSize) : 0.f;
        if (const std::optional<scene::Point> at = clip().position(Cursor))
        {
            clip().moveTo(Cursor, { m_CursorOrigin + width, at->Y });
        }
    }

    std::size_t VirtualKeyboardScene::length() const noexcept
    {
        return static_cast<std::size_t>(std::ranges::count_if(m_Name, [](char byte)
        {
            return (static_cast<unsigned char>(byte) & 0xC0) != 0x80;
        }));
    }

    std::size_t VirtualKeyboardScene::byteOf(std::size_t character) const noexcept
    {
        std::size_t seen = 0;
        for (std::size_t index = 0; index < m_Name.size(); ++index)
        {
            if ((static_cast<unsigned char>(m_Name[index]) & 0xC0) != 0x80)
            {
                if (seen == character)
                {
                    return index;
                }
                ++seen;
            }
        }
        return m_Name.size();
    }
}
