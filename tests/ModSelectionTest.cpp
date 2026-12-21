#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <foundry/platform/SharedLibrary.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <fstream>
#include <stdexcept>

int main()
{
    namespace fs = std::filesystem;
    using namespace foundry::mods;
    const auto mods = fs::temp_directory_path() / ("foundry-selection-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(mods))
        return 1;

    const std::string uuid = "6a1afe38-933e-4aa2-9efd-1cf263771839";
    const std::string system(foundry::platform::SharedLibrary::GetSystemName());
    const auto install = [&](const fs::path& folder, const char* version)
    {
        fs::create_directories(folder);
        std::ofstream(folder / "example.so").put('x');
        std::ofstream(folder / "mod.json") << nlohmann::json{
            { "schema_version", 1 }, { "id", "example" }, { "uuid", uuid }, { "name", "Example" }, { "author", "Tester" }, { "description", "Test mod" }, { "version", version }, { "executables", { { system, "example.so" } } }
        };
    };
    const nlohmann::json enabled = { { "enabled", { { uuid, false } } } };
    auto legacy = enabled;
    legacy["versions"][uuid] = "1.0.9";
    std::ofstream(mods / "enabled.json") << legacy;
    const auto preferences = ModPreferences::Load(mods);
    if (preferences.IsEnabled(uuid, true) || !preferences.Save(mods) || nlohmann::json::parse(std::ifstream(mods / "enabled.json")) != enabled)
        throw std::runtime_error("Expected only the disabled UUID to survive the save");

    const Manifest runtime;
    install(mods / "old", "1.0.9");
    install(mods / "bundled/current", "1.0.10");
    if (!ModDiscovery::Find(mods, runtime).at(uuid).Bundled)
        throw std::runtime_error("An older version overrode the bundled update");
    install(mods / "external", "1.0.10");
    if (ModDiscovery::Find(mods, runtime).at(uuid).Directory != mods / "external")
        throw std::runtime_error("External copy lost a version tie");
    fs::remove_all(mods);
}
