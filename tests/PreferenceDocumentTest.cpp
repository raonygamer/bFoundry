#include "runtime/mods/preferences/JSONDocument.hpp"
#include <array>
#include <barrier>
#include <cassert>
#include <fstream>
#include <thread>

int main(int argc, char** argv)
{
    using Document = mods::JSONDocument;
    using JSON = Document::JSON;
    using Result = Document::Result;
    assert(argc == 2);
    const auto path = std::filesystem::path(argv[1]) / "settings.json";
    assert(!std::filesystem::exists(path));
    std::array<JSON, 2> initial{ JSON{ { "fixture", 1 } }, JSON{ { "fixture", 2 } } };
    std::barrier firstLaunch(2);
    auto launch = [&](int id)
    {
        firstLaunch.arrive_and_wait();
        assert(Document::initialize(path, initial[id]) == Result::Success);
        firstLaunch.arrive_and_wait();
        assert(Document::update(path, [&](JSON& current)
        {
            current[std::to_string(id)] = true;
            return true;
        }) == Result::Success);
    };
    std::jthread second(launch, 1);
    launch(0);
    second.join();
    assert(initial[0] == initial[1]);
    JSON result;
    assert(Document::read(path, result) == Result::Success);
    assert(result.at("0") == true && result.at("1") == true && result.at("fixture") == initial[0].at("fixture"));

    assert(Document::update(path, [](JSON& current)
    {
        current = { { "s", std::string(1, char(0xff)) } };
        return true;
    }) == Result::InvalidData);
    JSON after;
    assert(Document::read(path, after) == Result::Success && after == result);
    std::ofstream(path) << "unreadable";
    assert(Document::initialize(path, after) == Result::InvalidData);
    assert(after == result);
    std::string bytes;
    std::ifstream(path) >> bytes;
    assert(bytes == "unreadable");
    const auto legacy = path.parent_path() / "legacy.json";
    const auto migrated = path.parent_path() / "mod" / "preferences.json";
    const auto mergeFirst = path.parent_path() / "second-mod" / "preferences.json";
    const JSON original = { { "custom", { { "enabled", false } } }, { "unknown", 42 } };
    std::ofstream(legacy) << original;
    assert(Document::readOrImport(migrated, legacy, after) == Result::Success && after == original);
    assert(!std::filesystem::equivalent(migrated, legacy));
    const auto change = [](JSON& value)
    {
        value["custom"]["enabled"] = true;
        return true;
    };
    assert(Document::update(mergeFirst, change, legacy) == Result::Success);
    std::ofstream(legacy) << "invalid";
    assert(Document::readOrImport(mergeFirst, legacy, after) == Result::Success && after.at("unknown") == 42 && after.at("custom").at("enabled") == true);
    const auto fresh = path.parent_path() / "fresh.json";
    assert(Document::readOrImport(fresh, legacy, after) == Result::InvalidData);
    assert(Document::update(fresh, change, legacy) == Result::InvalidData);
    assert(!std::filesystem::exists(fresh));
    std::filesystem::remove(legacy);
    assert(Document::readOrImport(fresh, legacy, after) == Result::Missing);
    assert(Document::update(fresh, change, legacy) == Result::Success);
}
