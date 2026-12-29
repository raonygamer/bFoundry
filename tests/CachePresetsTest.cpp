#include <chrono>
#include <format>
#include <foundry/mods/CachePresets.hpp>
#include <foundry/mods/GenerationTime.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <fstream>
#include <runner/tests/Suite.hpp>
#include <thread>

namespace
{
    /// @param value Required invariant in release builds too.
    void Check(bool value)
    {
        if (!value)
            throw std::runtime_error("Preset check failed");
    }

    /// @param presets Transfer to complete.
    /// @param expected Resulting caption.
    void Wait(foundry::mods::CachePresets& presets, std::string_view expected)
    {
        for (int i = 0; i < 500 && presets.IsBusy(); ++i)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        if (presets.IsBusy() || presets.GetStatus() != expected)
            throw std::runtime_error("Unexpected transfer result " + presets.GetStatus());
    }
}

/// Exercises a multi-block ZIP64 transfer, filtering, validation, merging and menu selection.
/// @return Zero when the exported archive round-trips without replacing local data.
static int Run()
{
    using namespace std::chrono_literals;
    foundry::mods::GenerationTime estimate;
    const auto origin = std::chrono::steady_clock::now();
    estimate.Record(0, origin);
    estimate.Record(1000, origin + 10s);
    Check(estimate.Estimate(200) == "ESTIMATING");
    estimate.Record(8, origin + 14s);
    Check(estimate.Estimate(200) == "1M 40S");
    estimate.Record(0, origin + 30s);
    estimate.Record(8000, origin + 31s);
    Check(estimate.Estimate(7202) == "1H 01M");
    Check(estimate.Estimate(16) == "8S" && estimate.Estimate(0) == "0S");
    namespace fs = std::filesystem;
    const auto root = fs::temp_directory_path() / std::format("foundry-test-{}", std::chrono::steady_clock::now().time_since_epoch().count());
    const auto cache = root / "cache";
    const auto source = cache / "v1-example";
    const auto zip = root / "exports/v1-example.zip";
    const auto first = source / "0123456789abcdef.pcm";
    const auto second = source / "fedcba9876543210.pcm";
    fs::create_directories(source);
    std::ofstream(first, std::ios::binary) << std::string(250000, 'a');
    std::ofstream(second) << "short";
    std::ofstream(source / "other.part") << "incomplete";
    bool selected = false;
    bool valid = true;
    foundry::mods::CachePresets presets({
        .Root = cache,
        .Exports = root / "exports",
        .Extension = ".pcm",
        .MaxBytes = 500000,
        .Accepts = [](std::string_view name)
    {
        return name == "v1-example";
    },
        .Validate = [&](const fs::path&, std::string_view)
    {
        return valid;
    },
        .Busy = []
    {
        return false;
    },
        .Current = []
    {
        return "v1-example";
    },
        .Apply = [&](std::string_view name)
    {
        selected = name == "v1-example";
    },
    });
    foundry::ui::options::OptionPage page;
    presets.Attach(page, 0);
    Check(page.Rows.size() == 3 && page.Rows[1].Press());
    Wait(presets, "SAVED IN EXPORTS");
    using namespace foundry::ui::options;
    OptionPage basic;
    auto advanced = std::make_shared<OptionPage>();
    presets.Attach(basic, 10, OptionRow::Link("ADVANCED", advanced));
    Check(basic.Rows.size() == 3 && basic.Rows[0].GetLabel() == "IMPORT PRESET" && basic.Rows[1].GetLabel() == "PRESETS");
    Check(basic.Rows[2].GetLinked() == advanced.get());
    Check(advanced->Rows.size() == 1 && advanced->Rows[0].GetLabel() == "EXPORT CACHE");
#if defined(__ANDROID__) || (!defined(_WIN32) && !defined(__linux__))
    Check(!basic.Rows[2].IsAvailable());
#else
    Check(basic.Rows[2].IsAvailable());
#endif
    Check(fs::file_size(zip) > 250000);
    fs::remove_all(source);
    valid = false;
    presets.Import(zip);
    Wait(presets, "INVALID DATA");
    Check(!fs::exists(source));
    valid = true;
    presets.Import(zip);
    Wait(presets, "IMPORTED");
    Check(fs::file_size(first) == 250000 && fs::file_size(second) == 5 && !fs::exists(source / "other.part"));
    std::ofstream(first) << "existing";
    fs::remove(second);
    presets.Import(zip);
    Wait(presets, "IMPORTED");
    Check(fs::file_size(first) == 8 && fs::file_size(second) == 5);
    auto* list = page.Rows[2].GetLinked();
    Check(list && list->Opened);
    list->Opened();
    Check(list->Rows.size() == 1 && list->Rows[0].GetLabel() == "v1-example");
    Check(list->Rows[0].Press() && selected);
    fs::remove_all(root);
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
