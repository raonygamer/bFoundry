#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <foundry/mods/PackageImport.hpp>
#include <foundry/platform/SharedLibrary.hpp>
#include <miniz.h>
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
    // The active runtime is absent from the child catalog, even after staging its replacement.
    const std::string provider = "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd";
    nlohmann::json manifest = {
        { "schema_version", 1 }, { "is_runtime", true }, { "always_active", true }, { "id", "bfoundry" }, { "uuid", provider }, { "name", "bFoundry" }, { "author", "Tester" }, { "description", "Test runtime" }, { "version", "1.0.1" }, { "executables", { { system, "runtime.so" } } }
    };
    const auto bundled = mods / "bundled/runtime";
    fs::create_directories(bundled);
    std::ofstream(bundled / "mod.json") << manifest;
    std::ofstream(bundled / "runtime.so").put('a');
    const auto active = Manifest::Read(bundled / "mod.json").value();
    auto choices = preferences;
    const auto archive = mods / "update.bmod";
    const auto prepare = [&]
    {
        const auto text = manifest.dump();
        mz_zip_archive zip = {};
        if (!mz_zip_writer_init_file(&zip, archive.string().c_str(), 0))
            throw std::runtime_error("Cannot create test package");
        const bool written = mz_zip_writer_add_mem(&zip, "mod.json", text.data(), text.size(), 0) && mz_zip_writer_add_mem(&zip, "runtime.so", "b", 1, 0) && mz_zip_writer_finalize_archive(&zip);
        if (!mz_zip_writer_end(&zip) || !written)
            throw std::runtime_error("Cannot write test package");
        return PackageImport::Prepare(archive, mods, active, choices);
    };
    if (!prepare()->GetSummary().empty())
        throw std::runtime_error("Active version was offered as an update");
    manifest["version"] = "1.0.2";
    auto stale = prepare();
    manifest["version"] = "1.0.3";
    auto update = prepare();
    if (!update->NeedsConfirmation() || update->GetSummary().empty() || update->Commit(choices) != 1 || update->Commit(choices) != 0)
        throw std::runtime_error("Expected one confirmed runtime update");
    const auto target = mods / (provider + "@1.0.3");
    if (std::ifstream(target / "runtime.so").get() != 'b' || std::ifstream(bundled / "runtime.so").get() != 'a' || choices != preferences)
        throw std::runtime_error("Runtime update damaged existing files or preferences");
    if (ModDiscovery::Find(mods, active).contains(provider) || prepare()->Commit(choices) != 0)
        throw std::runtime_error("Pending runtime was treated as a child or installed twice");
    bool rejected = false;
    try
    {
        stale->Commit(choices);
    }
    catch (const std::runtime_error&)
    {
        rejected = true;
    }
    if (!rejected || fs::exists(mods / (provider + "@1.0.2")))
        throw std::runtime_error("Stale runtime preview allowed a downgrade");
    manifest["version"] = "1.0.4";
    manifest["uuid"] = uuid;
    rejected = false;
    try
    {
        prepare();
    }
    catch (const std::runtime_error&)
    {
        rejected = true;
    }
    if (!rejected)
        throw std::runtime_error("A different runtime claimed the active ID");
    fs::remove_all(mods);
}
