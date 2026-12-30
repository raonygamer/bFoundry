#pragma once

#include <foundry/Export.hpp>

#include <foundry/assets/Loader.hpp>
#include <foundry/debug/CharacterPlacement.hpp>
#include <foundry/debug/CollisionScene.hpp>
#include <foundry/debug/EnemyDirector.hpp>
#include <foundry/debug/FilmControl.hpp>
#include <foundry/debug/FreeCamera.hpp>
#include <foundry/debug/LevelRegistry.hpp>
#include <foundry/debug/PhysicsTrace.hpp>
#include <foundry/debug/PlayerDirector.hpp>
#include <foundry/debug/PropDirector.hpp>
#include <foundry/debug/ScenarioDirector.hpp>
#include <foundry/debug/UnitDirector.hpp>
#include <foundry/debug/WeaponSupply.hpp>
#include <foundry/hooks/OwnedHookGroup.hpp>

#include <functional>
#include <string_view>

/// Translation and execution services supplied by the host machine.
namespace bjit::guest
{
    class Machine;
}

namespace foundry::ui
{
    class FrameEnd;
}

namespace foundry::debug
{
    /// Readiness of a request to start a campaign level.
    enum class MissionStatus
    {
        Ready,        ///< Dispatch is permitted.
        Unavailable,  ///< Required title services are absent.
        InvalidLevel, ///< No such campaign mission.
        NoPlayer,     ///< Awaiting player selection.
        ChangingPage, ///< The front end is in transition.
        Loading       ///< A game state is loading.
    };

    /// Owns the title's camera, playback and mission commands.
    ///
    /// @note Updates run at frame end on the title thread. Stop dispatch before destroying the tools.
    class FOUNDRY_API MissionTools
    {
    public:
        /// @param index Zero-based position in the campaign.
        /// @return Title level ID, or UINT8_MAX past the last mission.
        static std::uint8_t GetLevel(std::size_t index) noexcept;
        /// @param level Title level ID.
        /// @return Static campaign name, or a question mark for unknown levels.
        static std::string_view GetLevelName(std::uint8_t level) noexcept;

        /// Installs camera and AI hooks and schedules all frame updates.
        ///
        /// @note The machine, dispatcher and any input services must outlive the tools.
        /// @param machine Guest machine receiving the hooks.
        /// @param frameEnd Frame dispatcher retaining the update callback.
        /// @param input Optional keyboard input for flight.
        /// @param controls Optional input capture and mouse source.
        /// @param held Predicate reporting when a scene needs input.
        MissionTools(bjit::guest::Machine& machine, ui::FrameEnd& frameEnd, foundry::host::Input* input, input::Controls* controls, std::function<bool()> held);
        /// Keeps the frame callback bound to a single instance.
        MissionTools(const MissionTools&) = delete;
        /// Keeps the frame callback bound to a single instance.
        MissionTools& operator=(const MissionTools&) = delete;

        /// Checks readiness without changing the game.
        ///
        /// @param level Level ID from black::Mission::Levels.
        /// @return Ready or the reason the request would be declined.
        MissionStatus CheckMission(std::uint8_t level) const;

        /// Starts a level through the front end or a mission restart.
        ///
        /// @param level Campaign level ID. Starting it discards the current run.
        /// @param stage One-based stage.
        /// @param film Whether a start from the front end plays the opening film.
        /// @return Ready after dispatch, otherwise the reason it did not start.
        MissionStatus StartMission(std::uint8_t level, int stage = 1, bool film = true);

        /// Selects the difficulty for the next launch.
        ///
        /// @param difficulty Index from easy (0) through Black Ops (3).
        /// @return False if the setting is invalid or the game is unavailable.
        bool SetDifficulty(std::uint32_t difficulty);

        /// Gives access to playback commands on the title thread.
        ///
        /// @return The runtime's film controller.
        FilmControl& GetFilms() noexcept
        {
            return films;
        }

        /// Gives access to the mission view.
        ///
        /// @return The owned flight controller.
        FreeCamera& GetCamera() noexcept
        {
            return camera;
        }

        /// Gives access to local character commands.
        ///
        /// @return The owned player controller.
        PlayerDirector& GetPlayer() noexcept
        {
            return player;
        }

        /// Gives access to commands for squad and enemy characters.
        ///
        /// @return The owned AI controller.
        EnemyDirector& GetEnemies() noexcept
        {
            return enemies;
        }

        /// @return Registry of playable levels outside the disc campaign.
        LevelRegistry& GetLevels() noexcept
        {
            return levels;
        }

        /// @return The props added to the current mission and the changes to its own.
        PropDirector& GetProps() noexcept
        {
            return props;
        }

        /// @return Shared mounted asset service, available without opening the debugger.
        assets::Loader& GetAssets() noexcept
        {
            return assets;
        }

        /// @return The weapons of other levels, for the current one's characters and pickups.
        WeaponSupply& GetWeapons() noexcept
        {
            return weapons;
        }

        /// @return Streaming controls for the current mission.
        UnitDirector& GetUnits() noexcept
        {
            return units;
        }

        /// @return Editable collision fixtures in the current mission.
        CollisionScene& GetScene() noexcept
        {
            return scene;
        }

        /// @return Recorder of actual contact and joint solver inputs.
        PhysicsTrace& GetPhysics() noexcept
        {
            return *physics;
        }

        /// @return Automated route to a requested test position.
        ScenarioDirector& GetScenario() noexcept
        {
            return scenario;
        }

    private:
        LevelRegistry levels;         ///< Disc-backed procedural missions.
        FilmControl films;            ///< Keeps a pending film restart alive across scene changes.
        CharacterPlacement placement; ///< Shared placement block for player and AI commands.
        CollisionScene scene;         ///< Test bodies and the flat scene.
        UnitDirector units;           ///< Resident stage operations.
        FreeCamera camera;            ///< Controls the world view independently of the player.
        PlayerDirector player;        ///< Applies player overrides at frame end.
        EnemyDirector enemies;        ///< Maintains overrides for active AI slots.
        /// Last, so that the hooks go before what they run.
        hooks::OwnedHookGroup hooks;
        std::unique_ptr<PhysicsTrace> physics; ///< Optional dynamics observer.
        /// Uses no hooks. It follows the members whose inline accessors built mods use.
        ScenarioDirector scenario;
        PropDirector props;    ///< Props added, moved and taken away. New members go from here, for the same reason.
        WeaponSupply weapons;  ///< Other levels' weapons.
        assets::Loader assets; ///< Keeps imported packages alive after script callbacks return.
        /// The hooks of the members since scenario, after them for the same reason as hooks.
        hooks::OwnedHookGroup laterHooks;
    };
}
