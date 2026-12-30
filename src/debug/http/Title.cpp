#include <foundry/debug/http/Command.hpp>
#include <foundry/debug/http/ModCommand.hpp>

#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/black/AI.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/black/MissionObjects.hpp>
#include <foundry/black/ResourceKey.hpp>
#include <foundry/black/Weapon.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/fixes/UnitResidency.hpp>
#include <foundry/input/camera/CameraInput.hpp>
#include <foundry/ui/FrontEndPageRegistry.hpp>

#include <bjit/guest/Machine.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace foundry::debug::http
{
    namespace
    {

        /// @param value A JSON number.
        /// @return A finite single-precision measurement.
        float Scalar(const JSON& value)
        {
            if (!value.is_number() || !std::isfinite(value.get<float>()))
            {
                throw std::invalid_argument("measurement");
            }
            return value.get<float>();
        }

        /// @param value World coordinates or half dimensions.
        /// @return Three numbers in metres, in game axis order.
        black::Vector3 Vector(const JSON& value)
        {
            if (!value.is_array() || value.size() != 3)
                throw std::invalid_argument("vector");
            return { Scalar(value.at(0)), Scalar(value.at(1)), Scalar(value.at(2)) };
        }

        /// @param tools Active mission services.
        /// @return Mission, player and view at the same frame boundary.
        JSON Mission(MissionTools& tools)
        {
            const auto* game = black::Game::Get();
            if (!game)
                return { { "error", "game unavailable" } };
            constexpr std::array Steps = { "idle", "front_end", "loading", "placing", "ready", "failed" };
            const auto& scenario = tools.GetScenario();
            JSON result = {
                { "scenario", { { "step", Steps.at(std::to_underlying(scenario.GetStep())) }, { "reason", scenario.GetError() } } },
                { "mission", game->IsInMission() },
                { "front_end", game->IsInFrontEnd() },
                { "level", tools.GetLevels().Current() },
                { "resource_level", game->Level },
                { "ready", LevelRegistry::Ready() != nullptr },
                { "stage", game->Stage },
                { "difficulty", game->Difficulty },
                { "recording", tools.GetPhysics().IsRecording() },
                { "looping", tools.GetFilms().IsLooping() },
            };
            if (const auto* player = PlayerDirector::GetPlayer())
            {
                result["player"] = {
                    { "health", player->Health },
                    { "position", player->Position },
                    { "invulnerable", tools.GetPlayer().IsInvulnerable() },
                    { "endless", tools.GetPlayer().HasEndlessAmmo() },
                };
                const auto& inventory = player->Carried;
                result["player"]["switching"] = inventory.Busy || inventory.State != black::Inventory::Activity::None;
                if (const auto weapon = inventory.Weapon; weapon && weapon->Definition)
                    result["player"]["weapon"] = black::ResourceKey::Decode(weapon->Definition->Name);
            }
            if (const auto view = FreeCamera::GetView())
            {
                result["camera"] = {
                    { "position", view->Position },
                    { "forward", view->Forward },
                    { "heading", view->GetHeading() },
                    { "flying", tools.GetCamera().IsFlying() },
                    { "speed", tools.GetCamera().GetSpeed() },
                };
            }
            return result;
        }

        /// @param command Destination and overrides.
        /// @return Validated request with absent fields at their defaults.
        Scenario ReadScenario(const Command& command)
        {
            const auto& args = command.Arguments;
            const auto level = command.Number("level");
            const auto unit = args.contains("unit") ? command.Number("unit") : 1;
            if (level > UINT8_MAX || !unit || unit > UINT8_MAX || args.contains("position") != args.contains("heading"))
                throw std::invalid_argument("scenario");
            Scenario request;
            request.Level = static_cast<std::uint8_t>(level);
            request.Unit = static_cast<int>(unit);
            if (args.contains("difficulty"))
                request.Difficulty = command.Number("difficulty");
            if (args.contains("position"))
            {
                request.Feet = Vector(args.at("position"));
                request.Heading = Scalar(args.at("heading"));
            }
            if (args.contains("pitch"))
            {
                request.Pitch = Scalar(args.at("pitch"));
                if (std::abs(*request.Pitch) > 1.5f)
                    throw std::invalid_argument("pitch");
            }
            request.HideHUD = !args.value("hud", true);
            request.HideViewmodel = !args.value("viewmodel", true);
            request.RemoveEnemies = !args.value("enemies", true);
            request.FreezeEnemies = args.value("freeze", false);
            request.IgnorePlayer = args.value("ignore", false);
            request.Invulnerable = args.value("invulnerable", false);
            request.EndlessAmmo = args.value("endless", false);
            request.Restart = args.value("restart", false);
            return request;
        }

        /// @param director AI controls for this mission.
        /// @return Occupied AI slots and their current targets.
        JSON Enemies(const EnemyDirector& director)
        {
            JSON result = { { "frozen", director.IsAllFrozen() }, { "ignore_player", director.IsIgnoringPlayer() }, { "spawns_blocked", director.AreSpawnsBlocked() }, { "actors", JSON::array() } };
            for (std::uint32_t slot = 0; slot < EnemyDirector::BrainCount; ++slot)
            {
                if (const auto* brain = EnemyDirector::Brain(slot))
                {
                    result["actors"].push_back({
                        { "slot", slot },
                        { "type", brain->Type },
                        { "name", EnemyDirector::CharacterName(brain->Type) },
                        { "health", brain->Body->Health },
                        { "position", brain->Body->Position },
                        { "frozen", director.IsFrozen(slot) },
                        { "target", EnemyDirector::Target(*brain) },
                        { "forced_target", director.ForcedTarget(slot) },
                        { "firing", EnemyDirector::Firing(*brain) },
                    });
                }
            }
            return result;
        }

        /// @param command Requested action and validated slot or spawn preset.
        /// @param director Mission-owned AI service.
        /// @return Action result, including the allocated slot for spawn requests.
        JSON ChangeEnemy(const Command& command, EnemyDirector& director)
        {
            const auto& args = command.Arguments;
            const auto action = args.at("action").get<std::string>();
            if (action == "spawn")
            {
                const auto source = command.Number("source");
                const auto result = args.contains("position") ? director.SpawnAt(source, Vector(args.at("position")), Scalar(args.at("heading"))) : director.Spawn(source);
                if (!result)
                    return { { "error", "spawn refused" } };
                return { { "ok", true }, { "slot", *result } };
            }
            if (action == "ignore" || action == "freeze_all" || action == "block_spawns")
            {
                const bool enabled = args.at("enabled").get<bool>();
                if (action == "ignore")
                    director.SetIgnoringPlayer(enabled);
                else if (action == "block_spawns")
                    director.SetSpawnsBlocked(enabled);
                else
                    director.SetFrozenAll(enabled);
                return { { "ok", true } };
            }
            if (action == "release")
                return { { "ok", director.SetCarried(std::nullopt) } };
            const auto slot = command.Number("slot");
            if (slot >= EnemyDirector::BrainCount)
                throw std::invalid_argument("slot");
            if (action == "move")
                return { { "ok", director.Move(slot, Vector(args.at("position")), Scalar(args.at("heading"))) } };
            if (action == "remove")
                return { { "ok", director.Remove(slot) } };
            if (action == "bring")
                return { { "ok", director.Bring(slot) } };
            if (action == "visit")
                return { { "ok", director.Visit(slot) } };
            if (action == "heal")
                return { { "ok", director.Heal(slot) } };
            if (action == "carry")
                return { { "ok", director.SetCarried(slot) } };
            if (action == "freeze")
                return { { "ok", director.SetFrozen(slot, args.at("enabled").get<bool>()) } };
            if (action == "target")
            {
                const auto& target = args.at("target");
                if (!target.is_number_integer() || target < EnemyDirector::PlayerTarget || target >= black::CharacterPool::Limit ||
                    (target >= EnemyDirector::BrainCount && !EnemyDirector::TargetBrain(target.get<std::uint32_t>())))
                {
                    throw std::invalid_argument("target");
                }
                return { { "ok", director.SetTarget(slot, target.get<std::int32_t>()) } };
            }
            throw std::invalid_argument("enemy action");
        }

        /// @param command Box operation or platform command.
        /// @param tools Live level and experiment services.
        /// @return Action result or new session ID.
        JSON Experiment(const Command& command, MissionTools& tools)
        {
            auto& scene = tools.GetScene();
            const auto& args = command.Arguments;
            const auto action = args.at("action").get<std::string>();
            if (action == "load" || action == "unload" || action == "travel" || action == "teleport")
            {
                auto& units = tools.GetUnits();
                const auto id = command.Number("unit");
                if (id > UINT8_MAX)
                    throw std::invalid_argument("unit");
                const auto unit = static_cast<int>(id);
                if (action == "travel")
                    return { { "ok", units.Travel(unit) } };
                if (action == "teleport")
                    return { { "ok", units.Teleport(unit) } };
                return { { "ok", units.Stream(unit, action == "load") } };
            }
            if (action == "prop")
                return { { "ok", tools.GetLevels().PlaceProp(command.Number("model"), Vector(args.at("position"))) } };
            if (action == "clear_props")
            {
                tools.GetLevels().ClearProps();
                return { { "ok", true } };
            }
            if (action == "pickup")
                return { { "ok", tools.GetLevels().Spawn({ command.Number("kind"), command.Number("variant"), Vector(args.at("position")) }) } };
            if (action == "start")
                return { { "ok", scene.Start() } };
            if (action == "reset")
                return { { "ok", scene.Reset() } };
            if (action == "clear")
            {
                tools.GetLevels().ClearProps();
                scene.ClearExperiment();
                return { { "ok", true } };
            }
            if (action == "add")
            {
                const auto id = scene.Add(Vector(args.at("position")), Vector(args.at("half")), args.value("fixed", false), args.contains("heading") ? Scalar(args.at("heading")) : 0.f);
                return { { "ok", id != 0 }, { "id", id } };
            }
            if (action == "remove")
                return { { "ok", scene.Remove(command.Number("id")) } };
            if (action == "move")
                return { { "ok", scene.Move(command.Number("id"), Vector(args.at("position"))) } };
            throw std::invalid_argument("experiment action");
        }
    }

    JSON Command::Title() const
    {
        if (ModCommand::IsRoute(Name))
        {
            return ModCommand::Run(*this);
        }
        auto& tools = Owner.GetMissionTools();
        if (Name == "mission")
            return Mission(tools);
        if (Name == "settings" || Name == "option")
            return Options();
        if (Name == "missions")
        {
            auto result = JSON::array();
            for (std::size_t index = 0; index < black::Mission::Count; ++index)
            {
                const auto level = MissionTools::GetLevel(index);
                result.push_back({ { "level", level }, { "name", MissionTools::GetLevelName(level) }, { "ready", tools.CheckMission(level) == MissionStatus::Ready } });
            }
            for (const auto& [id, level] : tools.GetLevels().Entries())
            {
                result.push_back({ { "level", id }, { "name", level.Name }, { "resource_level", level.Resources }, { "ready", tools.CheckMission(id) == MissionStatus::Ready } });
            }
            return result;
        }
        if (Name == "films")
        {
            auto result = JSON::array();
            const auto* state = black::FrontEnd::Get() ? black::FrontEndState::Get() : nullptr;
            for (std::uint32_t film = 1; film < black::FrontEnd::FilmCount; ++film)
            {
                result.push_back({
                    { "id", film },
                    { "name", FilmControl::GetName(film) },
                    { "playing", state && state->StartedFilm == film && FilmControl::IsPlaying(state->Films) },
                });
            }
            return result;
        }
        if (Name == "hooks")
        {
            auto hooks = JSON::array();
            for (const auto& hook : GetRunner().Machine->GetHookManager().GetHooks())
            {
                const auto owner = Owner.GetMods().GetHookOwner(hook.ID);
                hooks.push_back({
                    { "id", std::to_underlying(hook.ID) },
                    { "address", hook.Address },
                    { "instruction", hook.Instruction },
                    { "enabled", hook.Enabled },
                    { "owner", owner.value_or("internal") },
                    { "editable", owner.has_value() },
                });
            }
            return hooks;
        }
        if (Name == "hook")
        {
            return { { "ok", Owner.GetMods().SetHookEnabled(static_cast<bjit::hook::ID>(Number("id")), Arguments.at("enabled").get<bool>()) } };
        }
        if (Name == "pages" || Name == "page")
        {
            auto* front = black::FrontEnd::Get();
            if (!front || !front->Ready)
                return { { "error", "front end unavailable" } };
            const auto loaded = front->GetLoadedPages();
            if (Name == "pages")
                return { { "current", front->GetPage() }, { "loaded", loaded }, { "bypassed", Owner.GetPages().IsBypassed() } };
            if (Arguments.contains("bypassed"))
            {
                Owner.GetPages().SetBypassed(Arguments.at("bypassed").get<bool>());
                return { { "ok", true } };
            }
            const auto page = Arguments.at("name").get<std::string>();
            return { { "ok", std::ranges::contains(loaded, page) && front->Open(page) } };
        }
        if (Name == "start")
        {
            const auto level = Number("level");
            if (level > UINT8_MAX || tools.CheckMission(static_cast<std::uint8_t>(level)) != MissionStatus::Ready)
                return { { "error", "mission unavailable" } };
            if (Arguments.contains("difficulty") && !tools.SetDifficulty(Number("difficulty")))
                throw std::invalid_argument("difficulty");
            return { { "ok", tools.StartMission(static_cast<std::uint8_t>(level)) == MissionStatus::Ready } };
        }
        if (Name == "scenario")
            return { { "ok", tools.GetScenario().Begin(ReadScenario(*this)) } };
        if (Name == "record")
        {
            if (Arguments.at("enabled").get<bool>())
            {
                if (Arguments.value("capture", false))
                    return { { "ok", tools.GetPhysics().ArmCapture(Arguments.contains("min_joints") ? Number("min_joints") : 0) } };
                return { { "ok", tools.GetPhysics().Start() } };
            }
            tools.GetPhysics().Stop();
            return { { "ok", true } };
        }
        if (Name == "scene")
        {
            JSON result = { { "active", tools.GetScene().IsActive() }, { "boxes", JSON::array() } };
            if (const auto* world = LevelRegistry::Ready())
            {
                result["available_props"] = { tools.GetLevels().AvailableProps(0), tools.GetLevels().AvailableProps(1) };
                result["unit"] = world->Unit;
                result["units"] = world->Definition->UnitCount;
                result["retention"] = fixes::UnitResidency::IsEnabled(*world);
                result["retained"] = JSON::array();
                const auto units = fixes::UnitResidency::Capture(*world);
                for (std::size_t i = world->Slots.size(); i < units.GetSize(); ++i)
                {
                    const auto& slot = units[i];
                    result["retained"].push_back({
                        { "resident", slot.Resident },
                        { "generation", units.GetGeneration(i) },
                        { "sectors", slot.Geometry.As<black::UnitFile>()->SectorCount },
                        { "props", slot.CompactCount + slot.CompoundCount },
                    });
                }
                for (std::size_t i = 0; i < world->Slots.size(); ++i)
                {
                    const auto& slot = units[i];
                    result["slots"].push_back({ { "resident", slot.Resident }, { "requested", slot.Requested }, { "active", slot.Active != 0 }, { "settled", slot.IsSettled() }, { "generation", units.GetGeneration(i) } });
                }
            }
            for (const auto& box : tools.GetScene().GetBoxes())
            {
                result["boxes"].push_back({
                    { "id", box.ID },
                    { "position", box.Position },
                    { "orientation", box.Orientation },
                    { "half", box.Half },
                    { "fixed", box.Fixed },
                    { "floor", box.Floor },
                });
            }
            return result;
        }
        if (Name == "experiment")
            return Experiment(*this, tools);
        if (Name == "spawns")
        {
            auto result = JSON::array();
            for (const auto& spawn : EnemyDirector::GetSpawns())
            {
                result.push_back({ { "source", spawn.Source }, { "type", spawn.Type }, { "name", EnemyDirector::CharacterName(spawn.Type) } });
            }
            return result;
        }
        if (Name == "enemies")
            return Enemies(tools.GetEnemies());
        if (Name == "enemy")
            return ChangeEnemy(*this, tools.GetEnemies());
        if (Name == "camera")
        {
            auto& camera = tools.GetCamera();
            if (Arguments.contains("flying"))
                return { { "ok", camera.SetFlying(Arguments.at("flying").get<bool>()) } };
            if (Arguments.contains("spin"))
            {
                input::CameraInput::Spin(Scalar(Arguments.at("spin")));
                return { { "ok", true } };
            }
            camera.SetSpeed(Scalar(Arguments.at("speed")));
            return { { "ok", true }, { "speed", camera.GetSpeed() } };
        }
        const auto action = Arguments.at("action").get<std::string>();
        if (Name == "film")
        {
            auto& films = tools.GetFilms();
            if (action == "play")
                return { { "ok", films.Play(Number("id")) } };
            if (action == "skip")
                return { { "ok", films.Skip() } };
            if (action == "restart")
                return { { "ok", films.Restart() } };
            if (action == "stop")
                return { { "ok", films.Stop() } };
            if (action == "loop")
                return { { "ok", films.SetLooping(Arguments.at("enabled").get<bool>()) } };
        }
        if (Name == "player")
        {
            auto& player = tools.GetPlayer();
            if (action == "weapon")
            {
                const auto name = black::ResourceKey::Encode(Arguments.at("weapon").get<std::string>());
                const auto rounds = Arguments.contains("rounds") ? Number("rounds") : 30u;
                if (!name || rounds == 0 || rounds > 65535)
                    throw std::invalid_argument("weapon or rounds");
                auto* character = LevelRegistry::Ready() ? PlayerDirector::GetPlayer() : nullptr;
                return { { "ok", character && tools.GetLevels().GetEquipment().Equip(*character, *name, static_cast<std::uint16_t>(rounds)) } };
            }
            if (action == "heal")
                return { { "ok", player.Heal() } };
            if (action == "health")
                return { { "ok", player.SetHealth(Scalar(Arguments.at("fraction"))) } };
            if (action == "mark")
                return { { "ok", player.Mark() } };
            if (action == "recall")
                return { { "ok", player.Recall() } };
            if (action == "move")
                return { { "ok", player.Move(Vector(Arguments.at("position")), Scalar(Arguments.at("heading"))) } };
            if (action == "move_to_camera")
                return { { "ok", player.MoveToCamera() } };
            const bool enabled = Arguments.at("enabled").get<bool>();
            if (action == "invulnerable")
                player.SetInvulnerable(enabled);
            else if (action == "endless")
                player.SetEndlessAmmo(enabled);
            else if (action == "viewmodel")
                tools.GetCamera().SetViewmodelHidden(!enabled);
            else
                throw std::invalid_argument("player action");
            return { { "ok", true } };
        }
        throw std::invalid_argument("title action");
    }
}
