#pragma once

#include <foundry/Export.hpp>

#include <foundry/events/EventBus.hpp>
#include <foundry/updates/UpdateService.hpp>

#include <functional>
#include <memory>

namespace foundry
{
    class Runtime;
    class Settings;
}

namespace black
{
    struct FrontEnd;
}

namespace foundry::host
{
    struct Context;
}

namespace foundry::ui
{
    class PageScene;
}

namespace foundry::ui::screens
{
    /// Manages one automatic check per launch and explicit checks from General.
    class FOUNDRY_API UpdatePrompt
    {
    public:
        /// Makes a fresh page with the current profile's title actions or General settings.
        using Destination = std::function<std::unique_ptr<PageScene>()>;

        /// @param runtime Native front end, settings and event bus.
        /// @param session Runner version, selected runtime and presentation lifetime.
        UpdatePrompt(Runtime& runtime, host::Context& session);

        /// Associates the current profile with the correct return page.
        /// @param make Builds the title menu, including all entries added by mods.
        /// @return Profile-specific title menu.
        std::unique_ptr<PageScene> Title(Destination make);

        /// @return Whether to offer new releases after Press Start.
        bool IsEnabled() const;
        /// @param enabled Whether automatic checks should run on later launches.
        void Enable(bool enabled);
        /// @param version Exact version to suppress, allowing later releases to show.
        void Skip(std::string_view version);
        /// @return Runner transfer service, owned until the front end shuts down.
        updates::UpdateService& GetService() noexcept;

    private:
        /// @param front Active title front end. Does not interrupt gameplay or submenus.
        void Tick(black::FrontEnd& front);
        /// Starts a user-requested check and returns to General when dismissed.
        void CheckNow();

        Runtime& owner;                         ///< Services borrowed for this runtime's lifetime.
        host::Context& host;                    ///< Presentation handles restarts on the host event loop.
        Settings& settings;                     ///< Preferences saved in bFoundry's settings file.
        updates::UpdateService service;         ///< Background I/O, never a title hook.
        events::EventBus::Subscription started; ///< Observes the accepted start prompt.
        Destination title;                      ///< Return page for the active profile.
        bool checked = false;                   ///< Never check twice automatically in one run.
        bool pending = false;                   ///< Automatic offer waiting for a title menu.
        bool exiting = false;                   ///< Restart or exit already dispatched.
    };
}
