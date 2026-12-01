#include "runtime/mods/manifest/ModDiscovery.hpp"
#include "runtime/mods/import/PackageImporter.hpp"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <miniz.h>
#include <stdexcept>

namespace
{
    namespace fs = std::filesystem;
    constexpr char s_UUID[] = "db5efc64-3f1a-42ee-b179-6010dfb740de";

    std::string manifest(std::string version, const char* id = "test-ui")
    {
        return std::string(R"({"schemaVersion":1,"apiVersion":2,"uuid":")") + s_UUID + R"(","id":")" + id +
               R"(","name":"UI","author":"Test","description":"UI","version":")" + version + R"(","dependencies":[]})";
    }

    void writeArchive(const fs::path& path, const std::string& manifest)
    {
        mz_zip_archive zip{};
        auto name = path.string();
        assert(mz_zip_writer_init_file(&zip, name.c_str(), 0));
        assert(mz_zip_writer_add_mem(&zip, "mod.json", manifest.data(), manifest.size(), 0));
        assert(mz_zip_writer_add_mem(&zip, "mod.dll", "update", 6, 0));
        assert(mz_zip_writer_finalize_archive(&zip));
        assert(mz_zip_writer_end(&zip));
    }
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    const fs::path root = argv[1], user = root / "mods", base = user / "bundled";
    fs::create_directories(user);
    assert(fs::create_directory(base));
    mods::ModPreferences preferences;
    preferences.load(user);
    const auto prepare = [&](const fs::path& archive)
    {
        return mods::PackageImport::prepare(archive, user, preferences);
    };
    const auto discover = [&]
    {
        return mods::ModDiscovery::discover(base, user, [](const fs::path&, const std::string&)
        {
        }, preferences.versions());
    };
    assert(discover().empty());
    fs::create_directory(base / "package");
    auto bundled = manifest("1.9.0");
    bundled.insert(1, R"("always_active":true,)");
    std::ofstream(base / "package/mod.json") << bundled;
    std::ofstream(base / "package/mod.dll") << "base";
    const auto selected = [&]
    {
        return discover().at(s_UUID);
    };
    assert(selected().Directory == base / "package");
    for (const auto* version : { "1.10.0-beta.1", "1.10.0" })
    {
        auto archive = root / (std::string(version) + ".bmod");
        writeArchive(archive, manifest(version));
        auto pending = prepare(archive);
        assert(pending->needsConfirmation() && selected().Info.VersionText != version);
        assert(pending->commit(preferences) == 1);
        auto current = selected();
        assert(current.Info.AlwaysActive);
        assert(current.Error.empty() && current.Info.VersionText == version && current.Directory.parent_path() == user);
        assert(discover().size() == 1);
    }
    // Enhanced-style packs include already bundled packages alongside new ones.
    const auto pack = root / "collection.bpack";
    auto extra = manifest("1.0.0", "extra");
    extra.replace(extra.find(s_UUID), sizeof(s_UUID) - 1, "26483140-be14-43e6-9d7a-f67d8b61afcc");
    writeArchive(root / "extra.bmod", extra);
    mz_zip_archive collection{};
    assert(mz_zip_writer_init_file(&collection, pack.string().c_str(), 0));
    for (const char* file : { "1.10.0.bmod", "extra.bmod" })
        assert(mz_zip_writer_add_file(&collection, file, (root / file).string().c_str(), nullptr, 0, 0));
    assert(mz_zip_writer_finalize_archive(&collection));
    assert(mz_zip_writer_end(&collection));
    assert(prepare(pack)->commit(preferences) == 1);
    auto equal = prepare(pack);
    assert(!equal->needsConfirmation() && equal->commit(preferences) == 0);
    assert(discover().size() == 2);
    const auto rejected = [&](const std::string& manifest)
    {
        const auto archive = root / "reject.bmod";
        writeArchive(archive, manifest);
        try
        {
            prepare(archive);
        }
        catch (const std::exception&)
        {
            return true;
        }
        return false;
    };
    assert(rejected(manifest("2.0.0", "other-id")));
    auto client = extra;
    const auto array = client.find("[]");
    client.replace(array, 2, R"([{"id":"test-ui","version":">=1.10.0"}])");
    client.insert(1, R"("defaultEnabled":true,)");
    std::ofstream(discover().at("26483140-be14-43e6-9d7a-f67d8b61afcc").Directory / "mod.json") << client;
    const auto lower = root / "lower.bmod";
    writeArchive(lower, manifest("1.8.0"));
    {
        auto cancel = prepare(lower);
        assert(cancel->needsConfirmation() && std::ranges::find(cancel->summary(), "Will disable UI") != cancel->summary().end());
    }
    assert(selected().Info.VersionText == "1.10.0");
    assert(prepare(lower)->commit(preferences) == 1);
    preferences.load(user);
    assert(selected().Info.VersionText == "1.8.0" && selected().Info.AlwaysActive);
    assert(!preferences.requested("26483140-be14-43e6-9d7a-f67d8b61afcc", true));
    assert(prepare(root / "1.10.0.bmod")->commit(preferences) == 1);
    assert(selected().Info.VersionText == "1.10.0");
    // Removing each override exposes the preceding release without touching its DLL.
    fs::remove_all(selected().Directory);
    assert(selected().Info.VersionText == "1.10.0-beta.1");
    fs::remove_all(selected().Directory);
    assert(selected().Directory == base / "package");
    auto manual = user / "manual";
    fs::create_directory(manual);
    std::ofstream(manual / "mod.dll") << "manual";
    std::ofstream(manual / "mod.json") << manifest("1.9.0+repacked");
    assert(selected().Directory == base / "package");
    std::ofstream(manual / "mod.json") << manifest("2.0.0", "conflicting-id");
    assert(selected().Directory == base / "package");
    std::ofstream(manual / "mod.json") << manifest("2.0.0");
    fs::remove(manual / "mod.dll");
    assert(selected().Directory == base / "package");
}
