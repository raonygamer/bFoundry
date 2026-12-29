#include <foundry/debug/http/ModCommand.hpp>
#include <runner/tests/Suite.hpp>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace foundry::debug::http;

namespace
{
    /// @param passed Expectation.
    /// @param what Text printed before a failing exit.
    void Expect(bool passed, const char* what)
    {
        if (!passed)
        {
            std::cerr << "failed: " << what << '\n';
            throw runner::tests::Failure{};
        }
    }

    /// @param mod Owning mod's ID.
    /// @param name Command name.
    /// @param handler Reply.
    /// @return Whether the registration was refused.
    bool Refuses(const char* mod, const char* name, ModCommand::Handler handler)
    {
        try
        {
            const ModCommand command(mod, name, ModCommand::Effect::Read, "", std::move(handler));
            return false;
        }
        catch (const std::invalid_argument&)
        {
            return true;
        }
    }
}

static int Run()
{
    // The handlers under test never use the owner.
    alignas(std::max_align_t) static std::byte storage[1];
    auto& owner = *reinterpret_cast<foundry::Runtime*>(storage);
    const auto echo = [](const Command& command)
    {
        return JSON{ { "value", command.Number("value") } };
    };
    auto read = std::make_unique<ModCommand>("my-mod", "echo", ModCommand::Effect::Read, "Returns value", echo);
    const ModCommand change("my-mod", "set", ModCommand::Effect::Change, "", echo);

    const Command request = { owner, "my-mod.echo", { { "value", 7u } } };
    Expect(request.OnTitle(), "runs on the title thread");
    Expect(request.ReadOnly(), "read without a grant");
    Expect(ModCommand::Run(request).at("value") == 7, "handler reply");
    Expect(!Command{ owner, "my-mod.set", JSON::object() }.ReadOnly(), "change needs a grant");
    Expect(!Command{ owner, "my-mod.missing", JSON::object() }.ReadOnly(), "unknown needs a grant");
    Expect(ModCommand::Run({ owner, "my-mod.missing", JSON::object() }).contains("error"), "unknown route");

    const auto list = ModCommand::Describe();
    Expect(list.size() == 2 && list[0].at("name") == "my-mod.echo" && list[0].at("reads") == true && list[1].at("reads") == false, "listing");

    Expect(Refuses("my-mod", "echo", echo), "taken name");
    Expect(Refuses("my-mod", "", echo) && Refuses("", "echo", echo) && Refuses("my-mod", "a.b", echo) && Refuses("my-mod", "Echo", echo), "bad name");
    Expect(Refuses("my-mod", "empty", {}), "empty handler");
    Expect(ModCommand::Describe().size() == 2, "refusals leave the registry alone");

    read.reset();
    Expect(ModCommand::Run(request).contains("error"), "withdrawn command");
    Expect(!Refuses("my-mod", "echo", echo), "name free again");
    return 0;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
