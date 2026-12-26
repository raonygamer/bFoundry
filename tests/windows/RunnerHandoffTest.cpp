#include <foundry/platform/RunnerUpdate.hpp>
#include <foundry/updates/UpdateService.hpp>
#include <foundry/updates/windows/RunnerInstallation.hpp>
#include <miniz.h>
#include <nlohmann/json.hpp>
#include <runner/Context.hpp>
#include <runner/platform/Paths.hpp>
#include <runner/runtime/RuntimePackage.hpp>
#include <runner/tests/Suite.hpp>

#include <windows.h>

#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
    namespace fs = std::filesystem;
    using namespace foundry::updates;
    using namespace std::chrono_literals;

    /// The fixture maps the real SDK DLLs while playing both sides of the upgrade.
    /// @param root Temporary old installation. The player's runner is never a participant.
    /// @param tests Directory of the native test driver and its runtime DLLs.
    void Build(const fs::path& root, const fs::path& tests)
    {
        fs::create_directories(root / "mods");
        std::ofstream(root / "LICENSE") << "old";
        std::ofstream(root / "mods/enabled.json") << "{}";
        const auto source = root / "source.zip";
        mz_zip_archive archive{};
        if (!mz_zip_writer_init_file(&archive, source.string().c_str(), 0))
            throw std::runtime_error("Cannot create handoff package");
        const auto literal = [&](const char* name, std::string_view value)
        {
            if (!mz_zip_writer_add_mem(&archive, name, value.data(), value.size(), 0))
                throw std::runtime_error("Cannot add metadata");
        };
        const auto file = [&](const char* name, const fs::path& input)
        {
            if (!mz_zip_writer_add_file(&archive, name, input.string().c_str(), nullptr, 0, 0))
                throw std::runtime_error("Cannot add native binary");
        };
        literal("LICENSE", "updated");
        literal("brunner.png", "icon");
        file("bRunner.exe", tests / "brunner-tests.exe");
        fs::copy_file(tests / "brunner-tests.exe", root / "bRunner.exe");
        for (const auto* dll : { "bRunnerCore.dll", "bJIT.dll", "bKRNL.dll", "asmjit.dll", "Zydis.dll", "Zycore.dll", "miniz.dll" })
        {
            file(dll, tests / dll);
            fs::copy_file(tests / dll, root / dll);
        }
        const nlohmann::json runtime{
            { "id", "bfoundry" }, { "namespace", "foundry" }, { "uuid", "7c37cc81-34cb-4d7f-a735-c9ff2c4ae7fd" }, { "name", "bFoundry" }, { "version", "1.2.2" }, { "author", "Tests" }, { "description", "Test host" }, { "schema_version", 1 }, { "is_runtime", true }, { "executables", { { "windows", "lib/windows/amd64/bFoundry.dll" } } }
        };
        literal("mods/bundled/bfoundry@1.2.2/mod.json", runtime.dump());
        file("mods/bundled/bfoundry@1.2.2/lib/windows/amd64/bFoundry.dll", tests / "bFoundry.dll");
        file("mods/bundled/bfoundry@1.2.2/lib/windows/amd64/SDL3.dll", tests / "SDL3.dll");
        if (!mz_zip_writer_finalize_archive(&archive) || !mz_zip_writer_end(&archive))
            throw std::runtime_error("Cannot finalize handoff package");
    }

    /// @param root Installation currently running the test driver under the launcher's name.
    /// @return Success only once the incoming process is ready to take over.
    int Send(const fs::path& root)
    {
        const auto zip = root / "source.zip";
        const auto digest = foundry::platform::RunnerDigest(zip, {}, {});
        const nlohmann::json asset{
            { "name", "bRunner-1.1.2-windows-amd64.zip" }, { "state", "uploaded" }, { "size", fs::file_size(zip) }, { "digest", "sha256:" + digest }
        };
        const nlohmann::json metadata{
            { "tag_name", "v1.1.2" }, { "draft", false }, { "prerelease", false }, { "assets", nlohmann::json::array({ asset }) }
        };
        const ReleaseClient source([&](foundry::platform::HTTPSRequest& request) -> std::string
        {
            if (request.Host == "api.github.com")
            {
                const auto data = metadata.dump();
                if (!request.Write(data.data(), data.size()))
                    throw std::runtime_error("Failed to read test metadata");
                return {};
            }
            std::ifstream input(zip, std::ios::binary);
            std::array<char, 65536> buffer;
            while (input)
            {
                input.read(buffer.data(), buffer.size());
                if (input.gcount() && !request.Write(buffer.data(), static_cast<std::size_t>(input.gcount())))
                    throw std::runtime_error("Failed to transfer test ZIP");
            }
            return {};
        });
        UpdateService update({ { "1.1.1", "windows", "amd64" }, root / "bRunner.exe", root / "mods", {} }, source);
        update.Check();
        const auto end = std::chrono::steady_clock::now() + 100s;
        while (std::chrono::steady_clock::now() < end)
        {
            if (update.GetPhase() == Phase::Available)
                update.Install();
            if (update.GetPhase() == Phase::Exit)
                return 0;
            if (update.GetPhase() == Phase::Failed)
                return 1;
            std::this_thread::sleep_for(10ms);
        }
        return 1;
    }

    /// @param tests Driver directory used as the search location for test-only dependencies.
    /// @return Success after the installed runner re-enters the test with the original arguments.
    int Observe(const fs::path& tests)
    {
        const auto root = fs::temp_directory_path() / ("Runner handoff " + std::to_string(GetCurrentProcessId()));
        if (!fs::create_directory(root))
            return 1;
        Build(root, tests);
        const auto exe = root / "bRunner.exe";
        std::wstring command = L"\"" + exe.native() + L"\" --suite foundry-runner-handoff -- preserved";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION child{};
        if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, tests.c_str(), &startup, &child))
            throw std::runtime_error("Cannot start handoff test");
        CloseHandle(child.hThread);
        DWORD status = 1;
        if (WaitForSingleObject(child.hProcess, 105000) == WAIT_OBJECT_0)
            GetExitCodeProcess(child.hProcess, &status);
        CloseHandle(child.hProcess);
        const auto end = std::chrono::steady_clock::now() + 20s;
        while (!status && !fs::exists(root / "complete") && std::chrono::steady_clock::now() < end)
            std::this_thread::sleep_for(20ms);
        const bool passed = !status && fs::exists(root / "complete") && !fs::exists(root / ".brunner-update") && fs::file_size(root / "mods/enabled.json") == 2;
        if (!passed)
            std::cerr << "Handoff parent exit " << status << ", completed " << fs::exists(root / "complete")
                      << ", staging present " << fs::exists(root / ".brunner-update") << ", license bytes " << fs::file_size(root / "LICENSE") << '\n';
        std::error_code error;
        for (int retry = 0; retry < 100; ++retry)
        {
            fs::remove_all(root, error);
            if (!error)
                break;
            std::this_thread::sleep_for(20ms);
        }
        return passed && !error ? 0 : 1;
    }
}

static int Run(int argc, char** argv)
{
    const auto program = runner::platform::GetExecutablePath();
    const auto root = program.parent_path();
    if (program.filename() != "bRunner.exe")
        return Observe(root);
    if (argc < 2 || std::string_view(argv[1]) != "preserved")
        throw std::runtime_error("The update lost the original command line");
    std::vector<std::string_view> options(argv + 1, argv + argc);
    const runner::runtime::RuntimePackage package{};
    runner::Launch launch{ .RunnerVersion = "1.1.2", .Executable = program, .Package = package, .RuntimeArguments = options };
    launch.Options.Mods = root / "mods";
    if (FinishWindowsUpdate(launch))
        return 0;
    if (fs::file_size(root / "LICENSE") == 3)
        return Send(root);
    if (fs::file_size(root / "LICENSE") != 7)
        throw std::runtime_error("Relaunch did not use the new installation");
    if (fs::exists(root / ".brunner-update"))
        throw std::runtime_error("Relaunch left the staging directory behind");
    return std::ofstream(root / "complete").good() ? 0 : 1;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
