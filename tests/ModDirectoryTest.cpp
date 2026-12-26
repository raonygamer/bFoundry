#include <foundry/mods/ModDirectory.hpp>
#include <foundry/mods/PackageImport.hpp>
#include <foundry/platform/HTTPS.hpp>
#include <foundry/ui/mods/ModBrowserView.hpp>
#include <miniz.h>
#include <nlohmann/json.hpp>
#include <runner/platform/SharedLibrary.hpp>
#include <runner/tests/Suite.hpp>

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
    /// Requires an operation to reject its input.
    ///
    /// @tparam Operation Callable under test.
    /// @param run Operation that must fail.
    template <class Operation>
    void Reject(Operation run)
    {
        try
        {
            run();
        }
        catch (const std::runtime_error&)
        {
            return;
        }
        throw std::runtime_error("Unsafe or stale release was accepted");
    }
}

static int Run()
{
    using namespace foundry::mods;
    using foundry::ui::mods::ModBrowserView;
    namespace fs = std::filesystem;
    using JSON = nlohmann::json;
    static_assert(ModBrowserView::Adjacent(0, 0, true, true) == 0);
    static_assert(ModBrowserView::Adjacent(0, 5, false, true) == 1);
    static_assert(ModBrowserView::Adjacent(1, 5, false, true) == 1);
    static_assert(ModBrowserView::Adjacent(3, 5, true, true) == 4);
    static_assert(ModBrowserView::Adjacent(4, 5, true, false) == 2);
    static_assert(ModBrowserView::FirstVisible(0, 4, 5) == 2);
    static_assert(ModBrowserView::FirstVisible(2, 1, 5) == 0);
    static_assert(ModBrowserView::FirstVisible(8, 3, 4) == 0);
    for (const auto* address : { "http://cdn.mod.io/file", "https://cdn.mod.io@localhost/file", "https://cdn.mod.io:8080/file", "https://mod.io.invalid/file", "https://other.example/path/cdn.mod.io/", "https://.mod.io/file", "https://mod.io/\nHeader" })
        if (ModDirectory::IsAllowed(address))
            throw std::runtime_error("Invalid file host");
    if (!ModDirectory::IsAllowed("https://g-42.modapi.io/v1/games/42/mods") || !ModDirectory::IsAllowed("https://file.modcdn.io/file.zip?token=x"))
        throw std::runtime_error("Valid host rejected");
    std::ostringstream limited;
    std::stop_source stop;
    foundry::platform::HTTPSRequest request = { "host", "/", limited, 4, stop.get_token() };
    if (!request.Write("abc", 3) || request.Write("def", 3))
        throw std::runtime_error("Failed to enforce transfer limit");
    stop.request_stop();
    if (request.Write("d", 1) || limited.view() != "abc")
        throw std::runtime_error("Failed to cancel transfer");

    const auto mods = fs::temp_directory_path() / ("foundry-directory-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(mods))
        return 1;
    const auto assets = mods / "assets";
    fs::create_directory(assets);
    Reject([&]
    {
        ModDirectory::Open(mods, assets);
    });
    const std::string uuid = "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd";
    const std::string system(runner::platform::SharedLibrary::GetSystemName());
    const JSON config = { { "game_id", 42 }, { "api_key", std::string(32, 'a') }, { "sources", { { uuid, 51 } } } };
    std::ofstream(assets / "modio.json") << config;
    const auto live = mods / "bundled/runtime";
    fs::create_directories(live);
    JSON manifest = {
        { "schema_version", 1 }, { "is_runtime", true }, { "always_active", true }, { "id", "bfoundry" }, { "namespace", "foundry" }, { "uuid", uuid }, { "name", "bFoundry" }, { "author", "Publisher" }, { "description", "Test" }, { "version", "1.0.0" }, { "executables", { { system, "runtime.so" } } }
    };
    std::ofstream(live / "mod.json") << manifest;
    std::ofstream(live / "runtime.so").put('a');
    const auto runtime = Manifest::Read(live / "mod.json").value();
    manifest["version"] = "1.0.1";
    const auto text = manifest.dump();
    const auto file = mods / "source.zip";
    mz_zip_archive zip = {};
    if (!mz_zip_writer_init_file(&zip, file.string().c_str(), 0) || !mz_zip_writer_add_mem(&zip, "mod.json", text.data(), text.size(), 0) || !mz_zip_writer_add_mem(&zip, "runtime.so", "b", 1, 0) || !mz_zip_writer_finalize_archive(&zip) || !mz_zip_writer_end(&zip))
        throw std::runtime_error("Cannot create fixture");
    JSON profile = {
        { "id", 51 },
        { "game_id", 42 },
        { "status", 1 },
        { "visible", 1 },
        { "name", "bFoundry" },
        { "summary", "Example" },
        { "description_plaintext", "Long description\n\nSecond paragraph." },
        { "description", "<p>Unused markup</p>" },
        { "submitted_by", { { "username", "Publisher" } } },
        { "modfile", { { "id", 200 }, { "mod_id", 51 }, { "version", "1.0.1" }, { "virus_status", 1 }, { "virus_positive", 0 }, { "filesize", fs::file_size(file) }, { "download", { { "binary_url", "https://cdn.mod.io/package" } } } } },
    };
    const std::string host = system.starts_with("linux") ? "linux" : system;
    auto& active = profile["modfile"];
    active["platforms"] = JSON::array({ { { "platform", host }, { "status", 1 } }, { { "platform", "mac" }, { "status", 2 } } });
    active["filename"] = "bfoundry.bmod";
    active["date_added"] = 1735689600;
    auto previous = active;
    previous["id"] = 199;
    previous["version"] = "1.0.0";
    previous["platforms"] = JSON::array();
    auto foreign = previous;
    foreign["mod_id"] = 67;
    foreign["id"] = 211;
    auto hidden = profile;
    hidden["visible"] = 0;
    auto flagged = profile;
    flagged["modfile"]["virus_positive"] = 1;
    bool truncated = false;
    const auto transfer = [&](std::string url, std::ostream& sink, std::uint64_t, std::stop_token)
    {
        if (url == "https://cdn.mod.io/package")
        {
            if (!truncated)
                sink << std::ifstream(file, std::ios::binary).rdbuf();
            return;
        }
        if (!url.starts_with("https://g-42.modapi.io/v1/games/42/mods") || !url.contains("api_key="))
            throw std::logic_error("Wrong endpoint");
        if (url.contains("/mods/51/files?"))
        {
            if (!url.contains("_sort=-date_added"))
                throw std::logic_error("File history lost publication order");
            if (url.ends_with("_offset=0"))
                sink << JSON{ { "data", JSON::array({ active, foreign, flagged["modfile"] }) }, { "result_total", 5 }, { "result_offset", 0 } };
            else if (url.ends_with("_offset=3"))
                sink << JSON{ { "data", JSON::array({ active, previous }) }, { "result_total", 5 }, { "result_offset", 3 } };
            return;
        }
        if (url.ends_with("_offset=0"))
            sink << JSON{ { "data", JSON::array({ hidden, flagged }) }, { "result_total", 3 }, { "result_offset", 0 } };
        else if (url.ends_with("_offset=2"))
            sink << JSON{ { "data", JSON::array({ profile }) }, { "result_total", 3 }, { "result_offset", 2 } };
        else if (url.contains("/mods/51?"))
            sink << profile;
        else
            throw std::logic_error("Unknown request");
    };
    const auto directory = ModDirectory::Open(mods, assets, transfer);
    const std::string other = "6a1afe38-933e-4aa2-9efd-1cf263771839";
    if (!directory.Accepts(51, uuid) || !directory.Accepts(52, other) || directory.Accepts(52, uuid) || directory.Accepts(51, other))
        throw std::runtime_error("A profile could claim a reserved identity");
    const auto releases = directory.Browse({});
    if (releases.size() != 1 || releases.front().UUID != uuid)
        throw std::runtime_error("Catalogue filtering or paging failed");
    const auto& details = *releases.front().Details;
    if (details.Description != "Long description\n\nSecond paragraph." || details.Active.Platforms != host || !details.Active.Compatible)
        throw std::runtime_error("Incorrect description or platform support");
    const auto history = directory.Files(51, {});
    if (history.size() != 2 || history.front().ID != 200 || history[1].ID != 199 || history.front().Date != "2025-01-01" || history.front().Name != "bfoundry.bmod" || !history[1].Platforms.empty())
        throw std::runtime_error("File history lost published metadata or exposed unrelated revisions");
    using namespace foundry::ui::mods;
    ModCatalog catalog;
    catalog.Select(ModTab::Browse, releases, {});
    const auto overview = catalog.Details(0);
    const auto rows = ModCatalog::Files({ history, {} }, 200);
    if (overview.back().Text != details.Description || !rows.front().Text.contains("Current") || rows.back().Text != "Platforms not listed")
        throw std::runtime_error("Incorrect profile presentation");
    Reject([&]
    {
        directory.Files(51, stop.get_token());
    });
    auto choices = ModPreferences::Load(mods);
    const auto prepare = [&]
    {
        return PackageImport::PrepareOnline(directory, releases.front(), mods, runtime, choices, {});
    };
    Reject([&]
    {
        directory.Browse(stop.get_token());
    });
    profile["platforms"] = JSON::array({ { { "platform", host }, { "modfile_live", 199 } }, { { "platform", "mac" }, { "modfile_live", 200 } } });
    const auto restricted = directory.Browse({});
    if (restricted.front().Details->Active.Compatible || restricted.front().Details->Active.Platforms != "mac")
        throw std::runtime_error("Incorrect live file for platform");
    Reject(prepare);
    profile.erase("platforms");
    profile["modfile"]["id"] = 201;
    Reject(prepare);
    profile["modfile"]["id"] = 200;
    profile["modfile"]["download"]["binary_url"] = "https://unrelated.example/file";
    Reject(prepare);
    profile["modfile"]["download"]["binary_url"] = "https://cdn.mod.io/package";
    truncated = true;
    Reject(prepare);
    truncated = false;
    const auto local = mods / "data/bfoundry";
    fs::create_directories(local);
    auto untrusted = config;
    untrusted.erase("sources");
    std::ofstream(local / "modio.json") << untrusted;
    const auto community = ModDirectory::Open(mods, assets, transfer);
    const auto listing = community.Browse({}).at(0);
    Reject([&]
    {
        PackageImport::PrepareOnline(community, listing, mods, runtime, choices, {});
    });
    Reject([&]
    {
        PackageImport::PrepareOnline(community, releases.front(), mods, runtime, choices, {});
    });
    const auto target = mods / (uuid + "@1.0.1.bmod");
    if (!prepare()->NeedsConfirmation() || fs::exists(target))
        throw std::runtime_error("Missing mandatory review");
    auto update = prepare();
    if (!update->GetRuntimeUpdate().empty() || update->Commit(choices) != 1 || update->GetRuntimeUpdate() != "1.0.1" || !fs::is_regular_file(target) || fs::file_size(target) != fs::file_size(file) || !prepare()->GetSummary().empty())
        throw std::runtime_error("Approved update was not installed exactly once");
    update.reset();
    for (const auto& entry : fs::directory_iterator(mods))
        if (entry.path().filename().string().starts_with(".import-"))
            throw std::runtime_error("Download left staging files");
    fs::remove_all(mods);
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
