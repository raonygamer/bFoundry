#include <foundry/Mod.hpp>
#include <foundry/mods/LoadOrder.hpp>
#include <foundry/mods/ModDiscovery.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <foundry/mods/PackageImport.hpp>
#include <miniz.h>
#include <nlohmann/json.hpp>
#include <runner/package/Input.hpp>
#include <runner/platform/SharedLibrary.hpp>
#include <runner/tests/Suite.hpp>

#include <chrono>
#include <fstream>
#include <stdexcept>

static int Run()
{
    namespace fs = std::filesystem;
    using namespace foundry::mods;
    const auto mods = fs::temp_directory_path() / ("foundry-selection-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(mods))
        return 1;

    const std::string uuid = "6a1afe38-933e-4aa2-9efd-1cf263771839";
    const std::string system(runner::platform::SharedLibrary::GetSystemName());
    const auto install = [&](const fs::path& folder, const char* version)
    {
        fs::create_directories(folder);
        std::ofstream(folder / "example.so").put('x');
        std::ofstream(folder / "mod.json") << nlohmann::json{
            { "schema_version", 1 }, { "id", "example" }, { "namespace", "sample_mod" }, { "uuid", uuid }, { "name", "Example" }, { "author", "Tester" }, { "description", "Test mod" }, { "version", version }, { "executables", { { system, "example.so" } } }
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
        { "schema_version", 1 }, { "is_runtime", true }, { "always_active", true }, { "id", "bfoundry" }, { "namespace", "foundry" }, { "uuid", provider }, { "name", "bFoundry" }, { "author", "Tester" }, { "description", "Test runtime" }, { "version", "1.0.1" }, { "executables", { { system, "runtime.so" } } }
    };
    const auto bundled = mods / "bundled/runtime";
    fs::create_directories(bundled);
    std::ofstream(bundled / "mod.json") << manifest;
    std::ofstream(bundled / "runtime.so").put('a');
    const auto active = Manifest::Read(bundled / "mod.json").value();
    if (!Manifest::ReadDeclaredDependencies(bundled / "mod.json").empty())
        throw std::runtime_error("A legacy manifest acquired library labels");
    manifest["declared_dependencies"] = "invalid";
    std::ofstream(bundled / "mod.json") << manifest;
    if (!Manifest::Read(bundled / "mod.json") || !Manifest::ReadDeclaredDependencies(bundled / "mod.json").empty())
        throw std::runtime_error("Invalid display metadata interfered with a loose package");
    manifest["declared_dependencies"] = { "miniz", " unavailable-library ", "miniz", "", 42, " ", "bad\nlabel", nullptr };
    const std::vector<std::string> labels = { "miniz", "unavailable-library" };
    std::ofstream(bundled / "mod.json") << manifest;
    if (Manifest::ReadDeclaredDependencies(bundled / "mod.json") != labels)
        throw std::runtime_error("A loose manifest lost its ordered library labels");
    auto choices = preferences;
    const auto source = mods / "fixtures";
    fs::create_directory(source);
    const auto archive = source / "update.bmod";
    const auto write = [](const fs::path& path, const nlohmann::json& info)
    {
        const auto text = info.dump();
        mz_zip_archive zip = {};
        if (!mz_zip_writer_init_file(&zip, path.string().c_str(), 0))
            throw std::runtime_error("Cannot create test package");
        const bool written = mz_zip_writer_add_mem(&zip, "mod.json", text.data(), text.size(), 0) && mz_zip_writer_add_mem(&zip, "runtime.so", "b", 1, 0) && mz_zip_writer_finalize_archive(&zip);
        if (!mz_zip_writer_end(&zip) || !written)
            throw std::runtime_error("Cannot write test package");
    };
    const auto bytes = [](const fs::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto prepare = [&]
    {
        write(archive, manifest);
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
    const auto target = mods / (provider + "@1.0.3.bmod");
    {
        const auto packed = runner::package::Open(target).at(0) / "mod.json";
        if (Manifest::ReadDeclaredDependencies(packed) != labels || !Manifest::Read(packed).value().Dependencies.empty())
            throw std::runtime_error("Library labels became requirements in an imported runtime");
    }
    if (bytes(target) != bytes(archive) || runner::package::Input(runner::package::Open(target).at(0) / "runtime.so").get() != 'b' || std::ifstream(bundled / "runtime.so").get() != 'a' || choices != preferences)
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
    if (!rejected || fs::exists(mods / (provider + "@1.0.2.bmod")))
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
    // The child requires this pack's new provider, even if it occurs first in the archive.
    manifest["uuid"] = provider;
    auto dependent = manifest;
    dependent["id"] = "dependent";
    dependent["uuid"] = "d5b0624e-9a65-4dbe-862a-1bd451b97883";
    dependent["name"] = "Dependent";
    dependent["is_runtime"] = false;
    dependent["api_version"] = foundry::ModABIVersion.ToString();
    dependent["namespace"] = "dependent";
    dependent["dependencies"] = nlohmann::json::array({ { { "id", "bfoundry" }, { "version", "^1.0.4" } } });
    const auto child = source / "child.bmod";
    const auto pack = source / "both.bpack";
    const auto mixed = [&](bool first)
    {
        write(archive, manifest);
        write(child, dependent);
        mz_zip_archive zip = {};
        if (!mz_zip_writer_init_file(&zip, pack.string().c_str(), 0))
            throw std::runtime_error("Cannot create test pack");
        const auto add = [&](const fs::path& entry)
        {
            return mz_zip_writer_add_file(&zip, entry.filename().string().c_str(), entry.string().c_str(), nullptr, 0, 0);
        };
        const bool written = add(first ? archive : child) && add(first ? child : archive) && mz_zip_writer_finalize_archive(&zip);
        if (!mz_zip_writer_end(&zip) || !written)
            throw std::runtime_error("Cannot write test pack");
        return PackageImport::Prepare(pack, mods, active, choices);
    };
    for (const bool first : { false, true })
    {
        const std::string version = first ? "1.0.5" : "1.0.4";
        manifest["version"] = dependent["version"] = version;
        auto batch = mixed(first);
        if (!batch->NeedsConfirmation() || !batch->GetRuntimeUpdate().empty() || batch->Commit(choices) != 2 || batch->GetRuntimeUpdate() != version)
            throw std::runtime_error("Pack failed to install both the provider and its child");
        const auto installed = ModDiscovery::Find(mods, active);
        const auto& directory = installed.at(dependent["uuid"].get<std::string>()).Directory;
        const auto updated = Manifest::Read(runner::package::Open(archive).at(0) / "mod.json").value();
        const auto id = dependent["uuid"].get<std::string>();
        if (Manifest::ReadDeclaredDependencies(directory / "mod.json") != labels || installed.at(id).Info.Dependencies.size() != 1 ||
            !LoadOrder::Loads(LoadOrder::Plan(installed, updated, choices), id) || LoadOrder::Loads(LoadOrder::Plan(installed, active, choices), id))
            throw std::runtime_error("Only the real runtime version constraint should affect a packed mod");
        if (!directory.IsArchived() || bytes(directory.GetSource()) != bytes(pack) || directory.GetSource().extension() != ".bpack")
            throw std::runtime_error("Pack was not preserved byte for byte");
        if (installed.contains(provider) || installed.at(dependent["uuid"].get<std::string>()).Info.VersionText != version ||
            choices != preferences || mixed(!first)->Commit(choices) != 0)
            throw std::runtime_error("Pack changed preferences, installed twice or exposed the runtime as its own child");
    }
    manifest["version"] = "1.0.6";
    dependent["version"] = "1.0.6";
    auto blocked = mixed(false);
    const auto occupied = mods / "both-2.bpack";
    fs::create_directory(occupied);
    rejected = false;
    try
    {
        blocked->Commit(choices);
    }
    catch (const std::runtime_error&)
    {
        rejected = true;
    }
    if (!rejected || !blocked->GetRuntimeUpdate().empty() || ModDiscovery::Find(mods, active).at(dependent["uuid"].get<std::string>()).Info.VersionText == "1.0.6")
        throw std::runtime_error("Interrupted pack import installed only part of the update");
    fs::remove_all(mods);
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
