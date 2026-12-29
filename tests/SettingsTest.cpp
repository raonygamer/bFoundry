#include <foundry/settings/Settings.hpp>
#include <runner/tests/Suite.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{
    /// A save without a filename must never truncate an unrelated .new file.
    ///
    /// @return Zero when edits remain in memory and an ordinary settings file still persists.
    int Run()
    {
        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() / ("foundry-settings-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!fs::create_directory(root))
            return 1;
        const auto sentinel = root / ".new";
        std::ofstream(sentinel) << "preserve";
        foundry::Settings memory(root / "");
        memory.SetFlag("controls", "invert", true);
        memory.Save();
        std::string contents;
        std::ifstream(sentinel) >> contents;

        const auto path = root / "settings.json";
        foundry::Settings saved(path);
        saved.SetFlag("controls", "invert", true);
        saved.Save();
        foundry::Settings loaded(path);
        fs::remove_all(root);
        return contents == "preserve" && memory.Flag("controls", "invert", false) && loaded.Flag("controls", "invert", false) ? 0 : 1;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
}
