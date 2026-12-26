#pragma once

#include <foundry/input/controls/Chord.hpp>
#include <foundry/ui/PageScene.hpp>
#include <foundry/ui/controls/InputView.hpp>
#include <foundry/ui/options/OptionNavigator.hpp>

#include <foundry/host/Input.hpp>

#include <array>
#include <vector>

namespace foundry::input
{
    class InputMenus;
    class Controls;
}

namespace foundry::ui::screens
{
    /// Title and pause INPUT screen. Only an armed capture owns raw controls.
    class FOUNDRY_API InputScene final : public PageScene
    {
    public:
        /// @param menu Options menu that owns this visit.
        /// @param movie Whether to return through the native title movie.
        /// @param page Registered INPUT settings and extensions.
        /// @return Fullscreen controls editor or null when input is unavailable.
        static std::unique_ptr<PageScene> Make(options::OptionMenus menu, bool movie, options::OptionPage& page);

        /// Releases input reservation even if the title abandons the current movie.
        ~InputScene() override;
        /// @param frontEnd Current title or pause front end.
        void Prepare(black::FrontEnd& frontEnd) override;
        /// @param frontEnd Current page commands and movie transitions.
        void FrontEndUpdate(black::FrontEnd& frontEnd) override;
        bool Release() override;
        bool IsPlayedOut() const override;

    protected:
        /// @param time Stage animation clock.
        /// @param input Pointer events for the current stage.
        void Update(const scene::FrameTime& time, scene::SceneInput& input) override;

    private:
        /// Exclusive modes within a section.
        enum class Mode
        {
            List,     ///< Editing or moving between rows.
            Capture,  ///< Waiting for a complete chord.
            Conflict, ///< Confirm reassignment.
            Defaults, ///< Confirm reset of one device.
            Picker    ///< Select a secondary touchpad action.
        };

        /// @param parent Menu to reopen.
        /// @param native Whether the visit owns the title movie.
        /// @param service Available controls.
        /// @param model Assignment editor.
        InputScene(options::OptionMenus parent, bool native, input::Controls& service, input::InputMenus& model);

        /// @return Selected row for the current tab, subpage or gesture choice.
        std::size_t& Selection();
        /// @return Number of available items.
        std::size_t Count() const;
        /// @return Whether the current action accepts a second desktop assignment.
        bool HasAlternate() const;
        /// @return Each newly pressed command in footer and tab order.
        std::array<bool, 4> Pressed();
        /// Rebuild the visible indices of the current settings page.
        void Settings();
        /// Redraw on edits, navigation and device changes.
        void Refresh();
        /// @param row Absolute row.
        /// @return Row rendered in the current language.
        controls::InputRow Describe(std::size_t row);
        /// @return Context hint for the selected action.
        std::string Hint();
        /// @param page Settings actions used by the footer.
        void Prompts(const options::OptionPage* page);
        /// @param next Target tab.
        void Switch(controls::InputTab next);
        /// @param delta Signed row displacement.
        void Move(int delta);
        /// @param direction Signed adjustment or zero to confirm.
        void Edit(int direction);
        /// @param command First or second secondary action.
        void Shortcut(options::OptionCommand command);
        /// @param frontEnd Native owner of the title options movie.
        void Back(black::FrontEnd& frontEnd);
        /// @param mouse Latest pointer motion or click.
        /// @param shortcuts Commands mapped to footer clicks.
        /// @return Equivalent row command if any.
        black::MenuInput PointAt(const Pointer& mouse, std::array<bool, 4>& shortcuts);
        /// Poll a reserved input without feeding the same press to navigation.
        void Capture();
        /// @param replace Whether to release an existing conflicting assignment.
        void Assign(bool replace);
        /// @param accepted Whether to play the success or rejection cue.
        void Feedback(bool accepted);

        options::OptionMenus menu;                                                                 ///< Where Back returns.
        bool movie;                                                                                ///< Native title movie or internal page.
        input::Controls& devices;                                                                  ///< Input sampling.
        input::InputMenus& editor;                                                                 ///< Persisted bindings.
        controls::InputView view;                                                                  ///< Retained native presentation.
        options::OptionNavigator navigator;                                                        ///< Open settings path.
        std::vector<std::size_t> rows;                                                             ///< Rows after visibility checks.
        std::vector<std::size_t> path;                                                             ///< Selection before opening a subpage.
        std::array<std::size_t, static_cast<unsigned>(controls::InputTab::Count)> selections = {}; ///< Remembered position per tab.
        std::size_t picker = 0;                                                                    ///< Gesture target, beginning with unbound.
        std::size_t first = 0;                                                                     ///< First visible action.
        unsigned slot = 0;                                                                         ///< Keyboard column.
        controls::InputTab tab = controls::InputTab::Keyboard;                                     ///< Active section.
        Mode mode = Mode::List;                                                                    ///< Current interaction.
        input::KeyCapture keys;                                                                    ///< Desktop chord capture.
        input::ButtonCapture buttons;                                                              ///< Physical controller capture.
        input::ButtonMask candidate = 0;                                                           ///< Pressed buttons at the peak of capture.
        input::KeyChord chord;                                                                     ///< Most complete desktop chord.
        std::size_t conflict = 0;                                                                  ///< Existing owner of the attempted input.
        bool gestureConflict = false;                                                              ///< Existing shortcut would be masked by a primary assignment.
        unsigned occupied = 0;                                                                     ///< Existing desktop slot.
        std::string notice;                                                                        ///< One-shot error or confirmation.
        std::array<bool, 4> held = {};                                                             ///< Command edge detection.
        std::uint64_t language = 0;                                                                ///< Last language shown.
        foundry::host::ControllerFamily family = {};                                               ///< Controller labels in use.
        std::chrono::steady_clock::time_point showGestureUntil;                                    ///< Keep short swipes readable after release.
        input::ButtonMask gesture = 0;                                                             ///< Gesture feedback in the touchpad tab.
        bool leaving = false;                                                                      ///< Release transition.
        float opacity = 0.f;                                                                       ///< Current stage fade.
    };
}
