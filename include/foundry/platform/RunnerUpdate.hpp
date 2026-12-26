#pragma once

#include <foundry/Export.hpp>
#include <runner/package/Path.hpp>

#include <filesystem>
#include <stop_token>
#include <string>
#include <string_view>

namespace foundry::platform
{
    /// Hashes the complete staged installer with the system digest API on a worker.
    /// @param file Downloaded application archive or APK.
    /// @param runtime Read-only runtime package containing any fallback libraries.
    /// @param stop Interrupt before installation when the application closes.
    /// @return Lowercase SHA-256, throwing on a short read or missing provider.
    FOUNDRY_API std::string RunnerDigest(const std::filesystem::path& file, const runner::package::Path& runtime, std::stop_token stop);

    /// Opens the official bRunner release page on the SDL event thread.
    /// @param url A GitHub release URL constructed from a validated tag.
    /// @return Whether the event was queued.
    FOUNDRY_API bool OpenRunnerRelease(std::string_view url);
}
