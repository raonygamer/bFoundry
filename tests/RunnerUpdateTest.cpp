#include <foundry/platform/RunnerUpdate.hpp>
#include <foundry/updates/DesktopPackage.hpp>
#include <foundry/updates/UpdateService.hpp>
#include <miniz.h>
#include <nlohmann/json.hpp>
#include <runner/platform/SharedLibrary.hpp>
#include <runner/tests/Suite.hpp>

#include <chrono>
#include <cstdlib>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace
{
    namespace fs = std::filesystem;
    using namespace foundry::updates;
    using namespace std::chrono_literals;
    using Request = foundry::platform::HTTPSRequest;
    using JSON = nlohmann::json;

    /// @param operation Action expected to fail without modifying a live installation.
    template <class Operation>
    void Reject(Operation operation)
    {
        try
        {
            operation();
        }
        catch (const std::exception&)
        {
            return;
        }
        throw std::runtime_error("Invalid update was accepted");
    }

    /// @param path File to read in binary mode.
    /// @return File contents for identity checks.
    std::string Read(const fs::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return { std::istreambuf_iterator<char>(input), {} };
    }

    /// @param service Worker under test.
    /// @param expected Required completion state.
    void Wait(const UpdateService& service, Phase expected)
    {
        const auto end = std::chrono::steady_clock::now() + 15s;
        while (std::chrono::steady_clock::now() < end && service.GetPhase() != expected)
        {
            if (service.GetPhase() == Phase::Failed)
                break;
            std::this_thread::sleep_for(1ms);
        }
        if (service.GetPhase() != expected)
            throw std::runtime_error("Unexpected update state");
    }

    /// @param directory Isolated test directory.
    /// @param system Native executable format.
    /// @param unsafe Include an attempt to replace a player file.
    /// @return ZIP with the same layout as a desktop release.
    fs::path Package(const fs::path& directory, std::string_view system, bool unsafe)
    {
        const auto file = directory / (unsafe ? "unsafe.zip" : "runner.zip");
        const bool windows = system == "windows";
        mz_zip_archive archive{};
        if (!mz_zip_writer_init_file(&archive, file.string().c_str(), 0))
            throw std::runtime_error("Cannot create test ZIP");
        const auto add = [&](const std::string& name, std::string_view data = "new")
        {
            if (!mz_zip_writer_add_mem(&archive, name.c_str(), data.data(), data.size(), MZ_DEFAULT_COMPRESSION))
                throw std::runtime_error("Cannot add test entry");
        };
        add(windows ? "bRunner.exe" : "brunner");
        add("brunner.png");
        add("LICENSE");
        for (const char* stem : { "bRunnerCore", "bJIT", "bKRNL", "asmjit", "Zydis", "Zycore", "miniz" })
            add(windows ? std::format("{}.dll", stem) : std::format("lib{}.so", stem));
        const std::string bundle = "mods/bundled/bfoundry@1.1.3/";
        const auto native = std::format("lib/{}/amd64/", system);
        const auto library = native + (windows ? "bFoundry.dll" : "libbFoundry.so");
        add(bundle + library);
        add(bundle + native + (windows ? "SDL3.dll" : "libSDL3.so.0"));
        const JSON manifest{
            { "id", "bfoundry" }, { "namespace", "foundry" }, { "uuid", "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd" }, { "name", "bFoundry" }, { "version", "1.1.3" }, { "author", "Tests" }, { "description", "Test" }, { "schema_version", 1 }, { "is_runtime", true }, { "executables", { { system, library } } }
        };
        add(bundle + "mod.json", manifest.dump());
        if (unsafe)
            add("mods/data/bfoundry/settings.json", "changed");
        if (!mz_zip_writer_finalize_archive(&archive) || !mz_zip_writer_end(&archive))
            throw std::runtime_error("Cannot finalize ZIP");
        return file;
    }

    /// @param root Private workspace, empty at startup.
    void Exercise(const fs::path& root)
    {
        const std::string system(runner::platform::SharedLibrary::GetSystemName());
        const auto binary = root / (system == "windows" ? "bRunner.exe" : "brunner");
        const Target build{ "1.1.9", system, "amd64" };
        const auto asset = "bRunner-1.1.10-" + system + "-amd64.zip";
        const auto settings = root / "mods/data/bfoundry/settings.json";
        fs::create_directories(settings.parent_path());
        fs::create_directories(root / "storage");
        std::ofstream(binary) << "old";
        std::ofstream(settings) << "mine";
        std::ofstream(root / "mods/other.bpack") << "local";
        std::ofstream(root / "storage/Profile") << "save";
        std::ofstream(root / "game.iso") << "game";
        std::ofstream(root / "LICENSE") << "abc";
        const auto verifyPlayer = [&]
        {
            if (Read(settings) != "mine" || Read(root / "mods/other.bpack") != "local" ||
                Read(root / "storage/Profile") != "save" || Read(root / "game.iso") != "game" || fs::exists(root / ".brunner-update"))
                throw std::runtime_error("User data changed or staging files leaked");
        };
        if (foundry::platform::RunnerDigest(root / "LICENSE", {}, {}) != "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad")
            throw std::runtime_error("System SHA-256 failed known vector");

        Reject([&]
        {
            DesktopPackage bad(Package(root, system, true));
        });
        auto zip = Package(root, system, false);
        if (const auto* real = std::getenv("BRUNNER_TEST_UPDATE_ZIP"))
            zip = real;
        const auto body = Read(zip);
        const auto digest = "sha256:" + foundry::platform::RunnerDigest(zip, {}, {});
        JSON entry{ { "name", asset }, { "size", body.size() }, { "state", "uploaded" }, { "digest", digest } };
        JSON metadata{ { "tag_name", "v1.1.10" }, { "draft", false }, { "prerelease", false }, { "assets", JSON::array({ { { "name", "bRunner-1.1.10-mods.bpack" } }, entry }) } };
        std::string redirect = "https://release-assets.githubusercontent.com/package";
        std::atomic<int> transfers{ 0 };
        std::atomic<bool> block{ false };
        const ReleaseClient releases([&](Request& request) -> std::string
        {
            if (request.Host == "api.github.com" && request.Path == "/repos/raonygamer/bRunner/releases/latest")
            {
                const auto data = metadata.dump();
                if (!request.Write(data.data(), data.size()))
                    throw std::runtime_error("Metadata rejected");
                return {};
            }
            if (request.Host == "github.com" && request.Path == "/raonygamer/bRunner/releases/download/v1.1.10/" + asset)
                return redirect;
            if (request.Host != "release-assets.githubusercontent.com" || request.Path != "/package")
                throw std::runtime_error("Unexpected request");
            ++transfers;
            while (block && !request.Stop.stop_requested())
                std::this_thread::sleep_for(1ms);
            if (!request.Write(body.data(), body.size()))
                throw std::runtime_error("Transfer rejected");
            return {};
        });
        const auto current = releases.Check(build, {});
        if (!current || current->File != asset || transfers || releases.Check({ "1.1.10", system, "amd64" }, {}) || releases.Check({ "1.2.0", system, "amd64" }, {}))
            throw std::runtime_error("Incorrect release or premature transfer");
        metadata["tag_name"] = "v1.1.10/../../test";
        Reject([&]
        {
            releases.Check(build, {});
        });
        metadata["tag_name"] = "v1.1.10";
        metadata["assets"][1]["digest"] = nullptr;
        if (!releases.Check(build, {})->File.empty())
            throw std::runtime_error("Unverified asset offered");
        metadata["assets"][1] = entry;
        for (const char* invalid : { "http://release-assets.githubusercontent.com/x", "https://other.example/x", "https://release-assets.githubusercontent.com@attacker.invalid/x" })
        {
            redirect = invalid;
            std::ostringstream output;
            Reject([&]
            {
                releases.Download(*current, output, {});
            });
        }
        redirect = "https://release-assets.githubusercontent.com/package";
        Installation install{ build, binary, root / "mods", {} };
        for (const auto delta : { -1, 1, 0 })
        {
            metadata["assets"][1]["size"] = static_cast<std::int64_t>(body.size()) + delta;
            metadata["assets"][1]["digest"] = delta ? digest : "sha256:" + std::string(64, '0');
            UpdateService service(install, releases);
            service.Check();
            Wait(service, Phase::Available);
            service.Install();
            Wait(service, Phase::Failed);
            verifyPlayer();
            if (Read(binary) != "old")
                throw std::runtime_error("Invalid download changed runner");
        }
        metadata["assets"][1] = entry;
        UpdateService service(install, releases);
        service.Check();
        Wait(service, Phase::Available);
        block = true;
        service.Install();
        service.Cancel();
        Wait(service, Phase::Available);
        block = false;
        verifyPlayer();
#ifndef _WIN32
        fs::create_symlink(settings, root / "brunner.png");
        service.Install();
        Wait(service, Phase::Failed);
        fs::remove(root / "brunner.png");
        verifyPlayer();

        const DesktopPackage package(zip);
        const auto staged = root / "staged";
        package.Stage(staged, {});
        const auto locked = fs::directory_iterator(staged / "mods/bundled")->path();
        fs::permissions(locked, fs::perms::owner_read | fs::perms::owner_exec);
        std::error_code error;
        if (!fs::create_directory(locked / "probe", error) && error)
        {
            Reject([&]
            {
                package.Publish(staged, root, root / "backup");
            });
            if (fs::exists(staged / "LICENSE") || Read(root / "LICENSE") != "abc" || Read(binary) != "old" ||
                fs::exists(root / "backup") || fs::exists(root / "mods/bundled") || fs::exists(root / "brunner.png"))
                throw std::runtime_error("Inconsistent rollback");
        }
        fs::permissions(locked, fs::perms::owner_all);
        service.Check();
        Wait(service, Phase::Available);
        service.Install();
        Wait(service, Phase::Restart);
        if (Read(binary) == "old" || service.GetProgress() != 1.f || (fs::status(binary).permissions() & fs::perms::owner_exec) == fs::perms::none)
            throw std::runtime_error("Incomplete installation");
        verifyPlayer();
#endif
    }
}

static int Run()
{
    const auto directory = fs::temp_directory_path() / ("runner-update-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!fs::create_directory(directory))
        return 1;
    try
    {
        Exercise(directory);
    }
    catch (...)
    {
        std::error_code error;
        fs::remove_all(directory, error);
        throw;
    }
    fs::remove_all(directory);
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
