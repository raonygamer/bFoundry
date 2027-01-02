#include <foundry/Mod.hpp>
#include <foundry/ModIdentity.hpp>
#include <foundry/mods/LoadOrder.hpp>
#include <foundry/mods/ModPreferences.hpp>
#include <runner/tests/Suite.hpp>

#include <chrono>
#include <fstream>
#include <stdexcept>

namespace
{
    using namespace foundry;
    using namespace foundry::mods;

    constexpr Identifier State("example", "player_state"); ///< Independent FNV-1a reference vector.
    static_assert(State.Value == 0x917a185e2e65178aull);
    static_assert(State == Identifier("example:player_state"));
    static_assert(std::hash<Identifier>()(State) == static_cast<std::size_t>(State.Value));
    static_assert(!Identifier("example:") && !Identifier(":state") && !Identifier("example:other:state"));
    static_assert(!Identifier("state") && !Identifier("example", "other:state"));

    /// @return Zero after validating names, manifest errors and namespace ownership.
    int Run()
    {
        namespace fs = std::filesystem;
        const auto path = fs::temp_directory_path() / ("foundry-identifier-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        const auto read = [&](std::string_view field)
        {
            std::ofstream(path) << R"({"schema_version":1, "api_version":")" << ModABIVersion.ToString() << '"' << field
                                << R"(, "id":"test-mod","uuid":"6a1afe38-933e-4aa2-9efd-1cf263771839","name":"Test","description":"Test","author":"Tests","version":"1.0.0"})";
            auto result = Manifest::Read(path);
            fs::remove(path);
            return result;
        };
        if (read("") || read(R"(, "namespace":false)"))
            throw std::runtime_error("Accepted a missing or non-string namespace");
        for (const auto* invalid : { "", "bad-", "a:b", "x.y", "Space", "3first", "a__b", "_start", "end_", "a b", "test-mod", "has\\u0000nul" })
            if (read(std::string(", \"namespace\":\"") + invalid + "\""))
                throw std::runtime_error("Accepted a malformed namespace");
        if (!Identifier::IsName(std::string(64, 'a')) || Identifier::IsName(std::string(65, 'a')))
            throw std::runtime_error("Invalid namespace length limit");
        auto manifest = read(R"(, "namespace":"example")").value();
        const ModIdentity self = { manifest.ID, manifest.UUID, manifest.Namespace };
        if (self.Identify("player_state") != State || self.Identify("x:other") || Identifier("other", "player_state") == State)
            throw std::runtime_error("Loaded namespace differs from its constant");

        Manifest runtime;
        runtime.Namespace = "foundry";
        ModPreferences enabled;
        std::map<std::string, InstalledMod> installed;
        manifest.DefaultEnabled = true;
        const auto first = manifest.UUID;
        installed[first].Info = manifest;
        manifest.ID = "another";
        manifest.UUID = "bc225b64-c69f-4a36-99d3-446b4e431fce";
        installed[manifest.UUID].Info = manifest;
        const auto both = LoadOrder::Plan(installed, runtime, enabled);
        if (both.Order.size() != 1 || !both.Problems.contains(manifest.UUID))
            throw std::runtime_error("Two packages claimed the same namespace");
        enabled.SetEnabled(first, false);
        if (!LoadOrder::Loads(LoadOrder::Plan(installed, runtime, enabled), manifest.UUID))
            throw std::runtime_error("Disabled owner retained its name");
        installed[manifest.UUID].Info.Namespace = runtime.Namespace;
        if (!LoadOrder::Plan(installed, runtime, enabled).Order.empty())
            throw std::runtime_error("Runtime namespace was shadowed");
        return 0;
    }

    const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run); ///< Registered identifier coverage.
}
