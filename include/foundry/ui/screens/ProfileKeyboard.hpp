#pragma once

#include <foundry/Export.hpp>
#include <foundry/black/FrontEnd.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace foundry::ui::screens
{
    /// Editing state and directional links of VirtualKeyboard, independent of presentation.
    class FOUNDRY_API ProfileKeyboard
    {
    public:
        /// Actions are numbered in reading order, including character keys between them.
        enum Key : std::size_t
        {
            Done = 0,       ///< Submit the name.
            Accents = 11,   ///< Toggle accented characters.
            Symbols = 22,   ///< Toggle punctuation.
            Backspace = 33, ///< Delete before the insertion point.
            Previous = 40,  ///< Move the insertion point left.
            Next = 41,      ///< Move the insertion point right.
            Space = 42,     ///< Insert a blank.
            Count = 43,     ///< Total number of buttons.
        };

        /// The three character sets offered by BLACK.
        enum class Mode
        {
            Alphabet, ///< Digits and unaccented letters.
            Accents,  ///< Digits and accented letters.
            Symbols,  ///< Punctuation and symbols.
        };

        static constexpr std::size_t Limit = 19; ///< VirtualKeyboard.PagePrepare stringMaxLength.

        /// Reads Str_KeyboardIn and starts with the caret after the last character.
        ///
        /// @param initial UTF-8 name, bounded to the keyboard's character repertoire and limit.
        explicit ProfileKeyboard(std::string_view initial);

        /// @return The complete operator name.
        std::u16string_view Name() const noexcept
        {
            return name;
        }

        /// @return Characters to the left of the caret.
        std::u16string_view Prefix() const noexcept
        {
            return Name().substr(0, cursor);
        }

        /// @return Currently displayed character set.
        Mode GetMode() const noexcept
        {
            return mode;
        }

        /// Looks up a character in the displayed set.
        ///
        /// @param key Reading order index.
        /// @return Character or zero for an action key.
        char16_t Character(std::size_t key) const noexcept;

        /// Follows the directional links in SetupButton and Setup*Chars.
        ///
        /// @param key Current key.
        /// @param input Directional input.
        /// @return Destination key or the original when there is no neighbour.
        static std::size_t Neighbour(std::size_t key, black::MenuInput input) noexcept;

        /// Performs a local edit or layout switch.
        ///
        /// @param key Reading order index. The scene separately handles Done and cancellation.
        /// @return Whether the operation changed the name, cursor or layout.
        bool Press(std::size_t key);

    private:
        std::u16string name;        ///< Single code unit per character in the game's three key sets.
        std::size_t cursor = 0;     ///< Insertion point in name.
        Mode mode = Mode::Alphabet; ///< Current layer.
    };
}
