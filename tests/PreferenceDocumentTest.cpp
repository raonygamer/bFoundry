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
}
