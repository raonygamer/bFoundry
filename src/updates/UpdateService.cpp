#include <foundry/updates/UpdateService.hpp>

#include <foundry/updates/Installation.hpp>
#include <foundry/updates/Workspace.hpp>

#include <foundry/platform/RunnerUpdate.hpp>
#include <runner/Context.hpp>
#include <runner/Log.hpp>
#include <runner/runtime/RuntimePackage.hpp>

#include <algorithm>
#include <fstream>
#include <utility>

namespace foundry::updates
{
    namespace
    {
        /// Counts the bytes accepted by the staged file without filesystem polling.
        class DownloadBuffer final : public std::filebuf
        {
        public:
            /// @param progress Progress visible to the scene.
            explicit DownloadBuffer(std::atomic<std::uint64_t>& progress) :
                count(progress)
            {
            }

        private:
            /// @param data Bytes from the selected HTTPS response.
            /// @param length Available byte count.
            /// @return Bytes successfully written or buffered.
            std::streamsize xsputn(const char* data, std::streamsize length) override
            {
                const auto written = std::filebuf::xsputn(data, length);
                if (written > 0)
                    count.fetch_add(static_cast<std::uint64_t>(written), std::memory_order_relaxed);
                return written;
            }

            std::atomic<std::uint64_t>& count; ///< Borrowed until the stream is closed.
        };
    }

    Installation Installation::From(const runner::Launch& launch)
    {
        return {
            { std::string(launch.RunnerVersion), std::string(launch.System), std::string(launch.Architecture) },
            launch.Executable,
            launch.Options.Mods,
            launch.Package.Directory
        };
    }

    UpdateService::UpdateService(Installation installation, ReleaseClient client) :
        location(std::move(installation)),
        releases(std::move(client))
    {
    }

    UpdateService::~UpdateService() = default;

    Phase UpdateService::GetPhase() const noexcept
    {
        return phase.load();
    }

    float UpdateService::GetProgress() const noexcept
    {
        const auto length = size.load();
        if (length == 0)
            return 0.f;
        return std::min(1.f, static_cast<float>(received.load()) / static_cast<float>(length));
    }

    std::optional<Release> UpdateService::GetRelease() const
    {
        const std::scoped_lock lock(mutex);
        return offer;
    }

    std::string_view UpdateService::GetVersion() const noexcept
    {
        return location.Build.Version;
    }

    void UpdateService::Check()
    {
        switch (GetPhase())
        {
        case Phase::Idle:
        case Phase::Current:
        case Phase::Available:
        case Phase::Failed:
        case Phase::Permission:
        case Phase::Confirmation:
            break;
        default:
            return;
        }
        {
            const std::scoped_lock lock(mutex);
            offer.reset();
            phase = Phase::Checking;
        }
        try
        {
            worker = std::jthread([this](std::stop_token stop)
            {
                try
                {
                    auto latest = releases.Check(location.Build, stop);
                    const std::scoped_lock lock(mutex);
                    if (stop.stop_requested())
                    {
                        phase = Phase::Idle;
                        return;
                    }
                    offer = std::move(latest);
                    phase = offer ? Phase::Available : Phase::Current;
                }
                catch (const std::exception& error)
                {
                    if (!stop.stop_requested())
                        runner::LogLine("update: check failed: {}", error.what());
                    phase = stop.stop_requested() ? Phase::Idle : Phase::Failed;
                }
            });
        }
        catch (const std::system_error& error)
        {
            runner::LogLine("update: worker unavailable: {}", error.what());
            phase = Phase::Failed;
        }
    }

    void UpdateService::Install()
    {
        const auto release = GetRelease();
        if (GetPhase() != Phase::Available || !release || release->File.empty())
            return;
        received = 0;
        size = release->Size;
        phase = Phase::Downloading;
        try
        {
            worker = std::jthread([this, release = *release](std::stop_token stop)
            {
                try
                {
                    Transfer(release, stop);
                }
                catch (const std::exception& error)
                {
                    if (!stop.stop_requested())
                        runner::LogLine("update: installation failed: {}", error.what());
                    phase = stop.stop_requested() ? Phase::Available : Phase::Failed;
                }
            });
        }
        catch (const std::system_error& error)
        {
            runner::LogLine("update: worker unavailable: {}", error.what());
            phase = Phase::Failed;
        }
    }

    void UpdateService::Cancel() noexcept
    {
        const std::scoped_lock lock(mutex);
        if (phase == Phase::Checking || phase == Phase::Downloading || phase == Phase::Verifying)
            worker.request_stop();
    }

    void UpdateService::Commit(std::stop_token stop)
    {
        const std::scoped_lock lock(mutex);
        if (stop.stop_requested())
            throw std::runtime_error("Runner update cancelled");
        phase = Phase::Installing;
    }

    void UpdateService::Transfer(const Release& release, std::stop_token stop)
    {
#ifdef __ANDROID__
        if (!stop.stop_requested() && !PrepareAndroidInstallation())
        {
            phase = Phase::Permission;
            return;
        }
#endif
        Phase result;
        {
            Workspace area(GetUpdateDirectory(location));
            const auto download = area.GetDirectory() / release.File;
            DownloadBuffer buffer(received);
            if (!buffer.open(download, std::ios::out | std::ios::binary | std::ios::noreplace))
                throw std::runtime_error("Cannot create runner update file");
            std::ostream stream(&buffer);
            releases.Download(release, stream, stop);
            if (!buffer.close() || std::filesystem::file_size(download) != release.Size)
                throw std::runtime_error("Incomplete runner download");

            phase = Phase::Verifying;
            if (platform::RunnerDigest(download, location.Runtime, stop) != release.SHA256)
                throw std::runtime_error("Runner SHA-256 mismatch");
            result = Apply(area, release, stop, [this, stop]
            {
                Commit(stop);
            });
        }
        phase = result;
    }
}
