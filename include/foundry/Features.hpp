#pragma once

#include <runner/package/Path.hpp>

#include <foundry/Export.hpp>

#include <foundry/display/DisplaySettings.hpp>
#include <foundry/display/PostProcessSampling.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>
#include <foundry/i18n/LanguageSetting.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/input/settings/InputMenus.hpp>
#include <foundry/interface/ColourVision.hpp>
#include <foundry/interface/FrameCounter.hpp>
#include <foundry/interface/Interface.hpp>
#include <foundry/interface/artwork/IconFiltering.hpp>
#include <foundry/interface/artwork/PromptAtlas.hpp>
#include <foundry/interface/prompts/InlinePrompts.hpp>
#include <foundry/interface/prompts/OptionPrompts.hpp>
#include <foundry/settings/Settings.hpp>
#include <foundry/text/NativeFont.hpp>
#include <foundry/text/ScalableFonts.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

#include <foundry/host/Sound.hpp>

namespace foundry::host
{
    class Input;
    class Presentation;
}

namespace foundry::fixes
{
    class FilmUpdate;
}

namespace foundry::ui
{
    class FrameEnd;
    class FrontEndUpdate;
}

namespace foundry::ui::options
{
    class OptionCatalog;
    struct OptionPage;
}

/// Language selection, translated messages and localized title resources.
namespace foundry::i18n
{
    class Internationalization;
}

namespace foundry
{
    /// Optional features installed before the title runs and removed at shutdown.
    ///
    /// The runtime checks the game code at each hook site and skips incompatible changes. Players can adjust
    /// available features through the options menu, which saves settings when a page closes.
    class FOUNDRY_API Features
    {
    public:
        /// Loads settings, supplies missing defaults and connects the features to the options pages.
        ///
        /// The menu callbacks refer to this object, which must outlive the active menu.
        ///
        /// @param machine Title machine that outlives the installed hooks.
        /// @param presenter Optional bRunner service for frame presentation.
        /// @param soundOutput Optional bRunner service for audio output.
        /// @param input Optional bRunner input service.
        /// @param frontEnd Dispatcher for title menu input and prompt updates.
        /// @param frameEnd Dispatcher for drawing over completed frames.
        /// @param films Movie playback hooks used to enable intro skipping.
        /// @param localization Text service borrowing the language preference until feature shutdown.
        /// @param settingsPath Runtime settings file to load and update.
        /// @param assets Assets directory of the runtime package.
        /// @param options Catalog receiving pages and callbacks for the available features.
        Features(bjit::guest::Machine& machine, foundry::host::Presentation* presenter, foundry::host::Sound* soundOutput, foundry::host::Input* input, ui::FrontEndUpdate& frontEnd, ui::FrameEnd& frameEnd, fixes::FilmUpdate& films, i18n::Internationalization& localization, const std::filesystem::path& settingsPath, const runner::package::Path& assets, ui::options::OptionCatalog& options);
        /// Detaches the language selection before dismantling hooks and feature state.
        ~Features();

        /// Accesses the runtime's drawing and interface services.
        ///
        /// @return Interface owned by this feature set.
        interface::Interface& GetInterface() noexcept
        {
            return interface;
        }

        /// Inspects the runtime's drawing and interface services.
        ///
        /// @return Read-only view of the owned interface.
        const interface::Interface& GetInterface() const noexcept
        {
            return interface;
        }

        /// Retrieves the keyboard, mouse and controller mappings used by the game.
        ///
        /// @return Borrowed controls, or null without an input service.
        input::Controls* GetControls() noexcept
        {
            return controls ? &*controls : nullptr;
        }

        /// @return Binding editor and settings for INPUT, if the host provides controls.
        input::InputMenus* GetInputMenus() noexcept
        {
            return inputMenus ? &*inputMenus : nullptr;
        }

        /// Retrieves the controls and labels for commands on options pages.
        ///
        /// @return Borrowed prompt handler, or null without controls.
        interface::OptionPrompts* GetOptionPrompts() noexcept
        {
            return optionPrompts ? &*optionPrompts : nullptr;
        }

        /// Accesses presentation and display configuration.
        ///
        /// @return Borrowed settings, or null without a presenter.
        display::DisplaySettings* GetDisplay() noexcept
        {
            return display ? &*display : nullptr;
        }

        /// Shares the glyphs used in input prompts.
        ///
        /// @return Atlas owned by this feature set.
        interface::PromptAtlas& GetAtlas() noexcept
        {
            return atlas;
        }

        /// Retrieves JetBrains Mono for the runtime's developer tools.
        ///
        /// @return Borrowed font, or null if the asset could not be read.
        text::NativeFont* GetDeveloperFont() noexcept
        {
            return developerFont.get();
        }

        /// Accesses the runtime's persistent options.
        ///
        /// @return Settings owned by this feature set.
        Settings& GetSettings() noexcept
        {
            return settings;
        }

    private:
        friend class BackgroundActivity;

        /// Applies the current option when no title-thread service needs the background.
        void ApplyFocusPolicy() const noexcept;
        /// Records the focus-loss policy and applies it to the presenter when available.
        ///
        /// @param pausing True to pause when the window loses focus.
        void SetPauseUnfocused(bool pausing);
        /// Adds the TEXT branch and its scalable font controls under INTERFACE.
        ///
        /// @param options Catalog containing the shared options branches.
        /// @param page Page receiving the text controls.
        void AddTextRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        /// Adds the ICONS branch and its filtering controls under INTERFACE.
        ///
        /// @param options Catalog containing the shared options branches.
        /// @param page Page receiving the icon controls.
        void AddIconRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page);
        /// Stores the speaker configuration and passes it to the audio service when present.
        ///
        /// @param mode Requested output layout or automatic selection.
        void SetSpeakerMode(foundry::host::SpeakerMode mode);

        Settings settings;                         ///< Runtime settings persisted when an options page closes.
        i18n::Internationalization& texts;         ///< Localization service borrowing the selected language until destruction.
        i18n::LanguageSetting language;            ///< Language preference shared by the options page and the text catalog.
        foundry::host::Presentation* presentation; ///< Borrowed presentation service, null without display output.
        foundry::host::Sound* sound;               ///< Borrowed audio service, null without sound output.
        /// Requested speaker layout retained even without audio output.
        foundry::host::SpeakerMode speakerMode = foundry::host::SpeakerMode::Automatic;
        /// Monitor, window and rendering settings for the active presenter.
        std::optional<display::DisplaySettings> display;
        /// Sampling adjustments for the title's post-processing passes.
        std::optional<display::PostProcessSampling> sampling;
        std::optional<text::ScalableFonts> fonts; ///< Scalable replacement fonts and their rendering controls.
        bool pauseUnfocused = true;               ///< Player's focus-loss preference, also while activities are running.
        std::uint32_t backgroundActivities = 0;   ///< Live services that require frames while unfocused.
        interface::ColourVision colourVision;     ///< Color vision adjustment applied to the presented image.
        interface::FrameCounter frameCounter;     ///< Optional frame rate readout drawn at the end of a frame.
        interface::PromptAtlas atlas;             ///< Artwork shared by interface legends, prompts and icon filtering.
        /// Developer font kept alive until the interface scenes are gone.
        std::unique_ptr<text::NativeFont> developerFont;
        /// Icon filter destroyed before the atlas it uses.
        std::optional<interface::IconFiltering> icons;
        interface::Interface interface;                        ///< Interface canvas and title menu integration.
        std::optional<input::Controls> controls;               ///< Input mapping and active device state.
        std::optional<input::InputMenus> inputMenus;           ///< Options pages that update the installed controls.
        std::optional<interface::InlinePrompts> prompts;       ///< Prompts inserted into the game's localized text.
        std::optional<interface::OptionPrompts> optionPrompts; ///< Navigation commands and legends for options pages.
        /// Hooks removed before any of the feature objects they reference.
        hooks::OwnedHookGroup hooks;
    };

    /// Keeps the title running across focus changes for the lifetime of a service.
    ///
    /// @note Construct and release on the title thread or during mod startup and shutdown.
    /// The last release applies the latest player preference. Manual pause is unaffected.
    class FOUNDRY_API BackgroundActivity
    {
    public:
        /// @param owner Runtime feature set that outlives this activity.
        explicit BackgroundActivity(Features& owner) noexcept;
        /// Releases this service's requirement for continued frames.
        ~BackgroundActivity();

        BackgroundActivity(const BackgroundActivity&) = delete;
        BackgroundActivity& operator=(const BackgroundActivity&) = delete;

    private:
        Features& features; ///< Borrowed until the activity ends.
    };
}
