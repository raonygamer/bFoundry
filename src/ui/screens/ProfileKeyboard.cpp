#include <foundry/ui/screens/ProfileKeyboard.hpp>

#include <foundry/text/UTF8.hpp>

#include <array>

namespace foundry::ui::screens
{
    namespace
    {
        constexpr std::size_t Columns = 11; ///< Action key followed by ten character positions.
        constexpr std::array<std::u16string_view, 3> Layers = {
            u"1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ",
            u"1234567890ÀÁÂÄÈÉÊËÌÍÎÏÒÓÔÖÙÚÛÜÝŸÇßÑÆ",
            u"()&_^%\\/@#[]$£€\\;:'\"<>?!¿¡-*+={}«»,."
        }; ///< KeyBoardChar mappings in VirtualKeyboard.PagePrepare.
        static_assert(Layers[0].size() == 36 && Layers[1].size() == 36 && Layers[2].size() == 36);
    }

    ProfileKeyboard::ProfileKeyboard(std::string_view initial)
    {
        name.reserve(Limit);
        while (!initial.empty() && name.size() < Limit)
        {
            const auto code = text::NextCodePoint(initial);
            if (code && code <= 0xFFFF && code != text::Replacement && (code < 0xD800 || code > 0xDFFF))
            {
                name.push_back(static_cast<char16_t>(code));
            }
        }
        cursor = name.size();
    }

    char16_t ProfileKeyboard::Character(std::size_t key) const noexcept
    {
        if (key >= Previous || key % Columns == 0)
        {
            return 0;
        }
        return Layers[static_cast<std::size_t>(mode)][key - key / Columns - 1];
    }

    std::size_t ProfileKeyboard::Neighbour(std::size_t key, black::MenuInput input) noexcept
    {
        using black::MenuInput;
        if (key == Space)
        {
            if (input == MenuInput::Up)
            {
                return Backspace + 1;
            }
            return input == MenuInput::Down ? Done + 1 : key;
        }
        if (key >= Count)
        {
            return Done;
        }
        const auto row = key / Columns * Columns;
        const auto last = row == Backspace ? static_cast<std::size_t>(Next) : row + Columns - 1;
        switch (input)
        {
        case MenuInput::Left:
            return key == row ? last : key - 1;
        case MenuInput::Right:
            return key == last ? row : key + 1;
        case MenuInput::Up:
            if (key == Next)
            {
                return Symbols + 9;
            }
            return key < Columns ? static_cast<std::size_t>(Space) : key - Columns;
        case MenuInput::Down:
            if (key >= Backspace)
            {
                return Space;
            }
            if (key >= Symbols + 7)
            {
                return key < Symbols + 9 ? Previous : Next;
            }
            return key + Columns;
        default:
            return key;
        }
    }

    bool ProfileKeyboard::Press(std::size_t key)
    {
        switch (key)
        {
        case Accents:
            mode = mode == Mode::Accents ? Mode::Alphabet : Mode::Accents;
            return true;
        case Symbols:
            mode = mode == Mode::Symbols ? Mode::Alphabet : Mode::Symbols;
            return true;
        case Previous:
            if (!cursor)
            {
                return false;
            }
            --cursor;
            return true;
        case Next:
            if (cursor >= name.size())
            {
                return false;
            }
            ++cursor;
            return true;
        case Backspace:
            if (!cursor)
            {
                return false;
            }
            name.erase(--cursor, 1);
            return true;
        default:
            const char16_t character = key == Space ? u' ' : Character(key);
            if (!character || name.size() >= Limit)
            {
                return false;
            }
            name.insert(cursor++, 1, character);
            return true;
        }
    }
}
