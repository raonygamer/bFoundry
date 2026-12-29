#include <foundry/updates/Installation.hpp>
#include <foundry/updates/Workspace.hpp>
#include <foundry/updates/windows/RunnerInstallation.hpp>

#include <foundry/platform/RunnerUpdate.hpp>
#include <foundry/updates/DesktopPackage.hpp>
#include <runner/Context.hpp>
#include <runner/Log.hpp>

#include <windows.h>

#include <charconv>
#include <chrono>
#include <format>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace foundry::updates
{
    namespace
    {
        namespace fs = std::filesystem;
        using Handle = std::unique_ptr<void, decltype(&CloseHandle)>; ///< Owner of one Win32 process or event reference.
        constexpr std::string_view Switch = "--apply-runner-update="; ///< Private launch request from an active runner.
        constexpr wchar_t Cleanup[] = L"BFOUNDRY_FINISHED_UPDATE";    ///< Passed only to the successor of the staged process.
        constexpr DWORD Timeout = 90000;                              ///< Bound the handshake and orderly shutdown waits in milliseconds.

        /// Starts a runner without a command interpreter or inherited handles.
        /// @param executable Absolute executable under the authenticated distribution.
        /// @param arguments Complete command line including argv[0].
        /// @return Handle for detecting early exit.
        Handle Start(const fs::path& executable, std::wstring arguments)
        {
            STARTUPINFOW startup = {};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION child = {};
            if (!CreateProcessW(executable.c_str(), arguments.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &child))
                throw std::runtime_error(std::format("Cannot start runner, Windows error {}", GetLastError()));
            CloseHandle(child.hThread);
            return Handle(child.hProcess, CloseHandle);
        }

        /// @param pid Current process being updated.
        /// @return User-session-local readiness event name.
        std::wstring EventName(DWORD pid)
        {
            return std::format(L"Local\\bFoundryUpdate-{}", pid);
        }

        /// @param directory Verified new distribution containing a complete runner.
        /// @param pid Current runner PID.
        /// @param hash Expected SHA-256 of the downloaded archive.
        /// @return Extra arguments removed before replaying the original command line.
        std::wstring Suffix(const fs::path& directory, DWORD pid, std::string_view hash)
        {
            return std::format(L" --mods=\"{}\" --apply-runner-update={}-{}", (directory / "mods").native(), pid, std::wstring(hash.begin(), hash.end()));
        }

        /// @param pid Process to wait for.
        /// @param executable Only the intended runner may request the next step.
        /// @return A waitable process handle. Empty when the process has already gone.
        Handle Peer(DWORD pid, const fs::path& executable)
        {
            Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid), CloseHandle);
            if (!process)
            {
                if (GetLastError() == ERROR_INVALID_PARAMETER)
                    return process;
                throw std::runtime_error("Cannot open update process");
            }
            // The peer can have exited while the successor loaded its DLLs.
            // A process object can outlive the image name it used to expose.
            if (WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0)
                return Handle(nullptr, CloseHandle);
            std::wstring path(32768, L'\0');
            DWORD length = static_cast<DWORD>(path.size());
            if (!QueryFullProcessImageNameW(process.get(), 0, path.data(), &length))
            {
                const auto error = GetLastError();
                if (WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0)
                    return Handle(nullptr, CloseHandle);
                throw std::runtime_error(std::format("Cannot identify update process, Windows error {}", error));
            }
            path.resize(length);
            if (!fs::equivalent(path, executable))
                throw std::runtime_error("Unexpected update process");
            return process;
        }

        /// Only the newly launched runner can delete the staged runner's mapped DLLs.
        /// @param root Executable directory of the new process.
        void Clean(const fs::path& root)
        {
            wchar_t text[16]{};
            const auto count = GetEnvironmentVariableW(Cleanup, text, 16);
            if (!count)
                return;
            SetEnvironmentVariableW(Cleanup, nullptr);
            if (count >= 16 || std::wstring_view(text).find_first_not_of(L"0123456789") != std::wstring_view::npos)
                return;
            const auto area = root / ".brunner-update";
            const auto agent = area / "agent" / "bRunner.exe";
            try
            {
                if (!fs::is_directory(fs::symlink_status(area)) || fs::canonical(area) != area)
                    throw std::runtime_error("Unexpected staging directory");
                if (!fs::is_regular_file(fs::symlink_status(area / (L"finished-" + std::wstring(text)))))
                    throw std::runtime_error("Missing completion marker");
                const auto pid = std::stoul(text);
                if (auto process = Peer(pid, agent); process && WaitForSingleObject(process.get(), 10000) != WAIT_OBJECT_0)
                    throw std::runtime_error("Staged runner did not exit");
                // A signalled process can still have image sections pending release.
                for (unsigned retry = 0;; ++retry)
                {
                    std::error_code error;
                    fs::remove_all(area, error);
                    if (!error)
                        return;
                    if (retry == 40 || (error.value() != ERROR_SHARING_VIOLATION && error.value() != ERROR_ACCESS_DENIED &&
                                        error.value() != ERROR_DIR_NOT_EMPTY))
                        throw fs::filesystem_error("Cannot remove the staging directory", area, error);
                    std::this_thread::sleep_for(std::chrono::milliseconds(25));
                }
            }
            catch (const std::exception& error)
            {
                runner::LogLine("update: cleanup failed: {}", error.what());
            }
        }

        /// @param root Original installation root.
        /// @param command Original invocation, preserving the title and profile options.
        void Relaunch(const fs::path& root, const std::wstring& command)
        {
            const auto pid = std::to_wstring(GetCurrentProcessId());
            const auto marker = root / ".brunner-update" / (L"finished-" + pid);
            if (!std::ofstream(marker, std::ios::noreplace) || !SetEnvironmentVariableW(Cleanup, pid.c_str()))
                throw std::runtime_error("Cannot register update cleanup");
            try
            {
                Start(root / "bRunner.exe", command);
            }
            catch (...)
            {
                std::error_code error;
                fs::remove(marker, error);
                throw;
            }
        }
    }

    Phase Apply(Workspace& area, const Release& release, std::stop_token stop, const std::function<void()>& commit)
    {
        const auto agent = area.GetDirectory() / "agent";
        DesktopPackage(area.GetDirectory() / release.File).Stage(agent, stop);
        const DWORD pid = GetCurrentProcessId();
        Handle ready(CreateEventW(nullptr, TRUE, FALSE, EventName(pid).c_str()), CloseHandle);
        if (!ready || GetLastError() == ERROR_ALREADY_EXISTS)
            throw std::runtime_error("Cannot create runner update event");
        commit();
        const auto child = Start(agent / "bRunner.exe", GetCommandLineW() + Suffix(agent, pid, release.SHA256));
        const HANDLE handles[] = { ready.get(), child.get() };
        if (WaitForMultipleObjects(2, handles, FALSE, Timeout) != WAIT_OBJECT_0)
            throw std::runtime_error("Staged runner failed to start");
        area.HandOff();
        return Phase::Exit;
    }

    bool FinishWindowsUpdate(const runner::Launch& launch)
    {
        if (launch.RuntimeArguments.empty() || !launch.RuntimeArguments.back().starts_with(Switch))
        {
            if (GetEnvironmentVariableW(Cleanup, nullptr, 0))
                Clean(fs::canonical(launch.Executable.parent_path()));
            return false;
        }
        const auto agent = fs::canonical(launch.Executable.parent_path());
        const auto directory = agent.parent_path();
        const auto root = directory.parent_path();
        auto value = launch.RuntimeArguments.back().substr(Switch.size());
        DWORD pid = 0;
        const auto split = std::from_chars(value.data(), value.data() + value.size(), pid);
        if (agent.filename() != "agent" || directory.filename() != ".brunner-update" ||
            split.ec != std::errc{} || split.ptr == value.data() + value.size() || *split.ptr != '-' ||
            !pid || pid == GetCurrentProcessId() || !fs::equivalent(agent / "mods", launch.Options.Mods))
            throw std::runtime_error("Invalid runner update request");
        value.remove_prefix(static_cast<std::size_t>(split.ptr - value.data()) + 1);
        const auto suffix = Suffix(agent, pid, value);
        std::wstring command = GetCommandLineW();
        if (value.size() != 64 || !command.ends_with(suffix))
            throw std::runtime_error("Invalid runner update arguments");
        command.resize(command.size() - suffix.size());
        const auto parent = Peer(pid, root / "bRunner.exe");
        Handle ready(OpenEventW(EVENT_MODIFY_STATE, FALSE, EventName(pid).c_str()), CloseHandle);
        if (!parent || !ready)
            throw std::runtime_error("No active runner update");

        // Validate and stage before asking the game to exit. The agent's own
        // executable and DLLs stay mapped in a separate private directory.
        const auto download = directory / std::format("bRunner-{}-windows-amd64.zip", launch.RunnerVersion);
        if (platform::RunnerDigest(download, {}, {}) != value)
            throw std::runtime_error("Runner archive changed during handoff");
        const DesktopPackage package(download);
        const auto payload = directory / "payload";
        package.Stage(payload, {});
        if (!SetEvent(ready.get()) || WaitForSingleObject(parent.get(), Timeout) != WAIT_OBJECT_0)
            throw std::runtime_error("Runner did not exit for installation");
        const auto backup = directory / "backup";
        try
        {
            package.Publish(payload, root, backup, [&]
            {
                Relaunch(root, command);
            });
        }
        catch (...)
        {
            if (!fs::exists(backup))
                Relaunch(root, command);
            throw;
        }
        return true;
    }
}
