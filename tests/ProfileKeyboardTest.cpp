#include <foundry/ui/screens/ProfileKeyboard.hpp>
#include <runner/tests/Suite.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>

namespace
{
    using black::MenuInput;
    using foundry::ui::screens::ProfileKeyboard;
    using Key = ProfileKeyboard::Key;

    /// Keeps failed checks visible in release builds.
    ///
    /// @param condition Expected keyboard behavior.
    /// @param message Description of the invariant.
    void Check(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "keyboard: %s\n", message);
            throw runner::tests::Failure{};
        }
    }
}

/// Checks the movie's focus graph and profile editor without an active title.
///
/// @return Success after every check passes.
static int Run()
{
    for (std::size_t key = 0; key < Key::Count; ++key)
    {
        for (const auto direction : { MenuInput::Down, MenuInput::Left, MenuInput::Right, MenuInput::Up })
        {
            Check(ProfileKeyboard::Neighbour(key, direction) < Key::Count, "all links stay on the grid");
        }
        const auto left = ProfileKeyboard::Neighbour(key, MenuInput::Left);
        Check(ProfileKeyboard::Neighbour(left, MenuInput::Right) == key, "horizontal wrap");
    }
    Check(ProfileKeyboard::Neighbour(Key::Space, MenuInput::Up) == Key::Backspace + 1, "Space to U");
    Check(ProfileKeyboard::Neighbour(Key::Space, MenuInput::Down) == 1, "Space to 1");
    Check(ProfileKeyboard::Neighbour(Key::Symbols + 8, MenuInput::Down) == Key::Previous, "R to previous");
    Check(ProfileKeyboard::Neighbour(Key::Next, MenuInput::Up) == Key::Symbols + 9, "next to S");
    ProfileKeyboard editor("Aé");
    Check(editor.Press(Key::Previous) && editor.Prefix() == u"A", "move over an entire accented character");
    Check(editor.Press(Key::Accents) && editor.Press(Key::Accents + 1) && editor.Name() == u"AÀé", "accent insertion");
    Check(editor.Press(Key::Symbols) && editor.Press(Key::Accents + 5) && editor.Name() == u"AÀ€é", "symbol insertion");
    Check(editor.Press(Key::Backspace) && editor.Press(Key::Next) && editor.Press(Key::Space) && editor.Name() == u"AÀé ", "edit in the middle");
    Check(editor.Press(Key::Symbols) && editor.Character(Key::Accents + 1) == u'A', "return to alphabet");
    Check(!editor.Press(Key::Next) && !editor.Press(Key::Done), "editor cannot submit or move beyond end");
    ProfileKeyboard full("1234567890123456789X");
    Check(full.Name().size() == ProfileKeyboard::Limit && !full.Press(Key::Space) && !full.Press(1), "name length limit");
    Check(full.Press(Key::Backspace) && full.Press(1), "reuse space after deletion");
    return EXIT_SUCCESS;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
