#pragma once

#include <foundry/Export.hpp>

#include <foundry/ui/menus/MenuScene.hpp>

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace foundry::ui::menus
{
    // The virtual keyboard the profile's name is typed on, in place of its page: its keys,
    // in letters, symbols or accents, type into the name at the cursor, up to 19
    // characters; SPACE, BACKSPACE and the arrows edit it; DONE gives the game the name
    // (FE_KeyBoardDone), and Back goes back (MemcardSelectOption). The game shows the name
    // (FE_UpdateString), and the scene places the cursor after its first characters, as the
    // game measured them for the movie. The keyboard types too, as Blackout Legacy had it:
    // letters, digits and the symbols' keys, Space, Backspace, and Enter as DONE. See
    // docs/native-menus.md.
    class FOUNDRY_API VirtualKeyboardScene : public MenuScene
    {
    public:
        // The page it stands in for, as the front end loads it.
        static constexpr std::string_view Movie = "VirtualKeyboard";

        explicit VirtualKeyboardScene(PageScripts& scripts);

    protected:
        void prepare() override;
        void released() override;
        void inputTaken(const fixes::layout::FrontEnd& frontEnd) override;
        void step(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        // What the character keys show and type.
        enum class Mode : std::uint8_t
        {
            Alphabet,
            Symbols,
            Accents
        };

        // A character key, as the movie's KeyBoardChar: its text field, and what it shows in
        // each mode, a leading '_' keeping the next character from naming a string.
        struct Key
        {
            Button* Pressed = nullptr;
            std::string Text;
            std::string_view Alphabet;
            std::string_view Symbol;
            std::string_view Accent;
            std::string_view Shown;
        };

        // KeyPress: the focus's character, or typed, at the cursor.
        void type(std::string_view character);
        void backSpace();
        void moveCursor(int by);
        void setMode(Mode mode);
        // UpdateString: the game shows the name; the cursor goes after its first characters.
        void updateString();
        void placeCursor();
        // Characters of the name, which UTF-8 holds.
        std::size_t length() const noexcept;
        std::size_t byteOf(std::size_t character) const noexcept;

        std::vector<Key> m_Keys;
        std::string m_Name;
        std::size_t m_Cursor = 0;
        Mode m_Mode = Mode::Alphabet;
        float m_CursorOrigin = 0.f;
        // What the keyboard typed, taken a character an update.
        std::deque<char32_t> m_Typed;
    };
}
