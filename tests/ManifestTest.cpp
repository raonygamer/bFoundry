#include "runtime/mods/lifecycle/ActivationPolicy.hpp"
#include "runtime/mods/manifest/DependencyOrder.hpp"
#include "runtime/mods/manifest/ModIndex.hpp"
#include <cassert>
#include <fstream>
#include <iostream>

// Pass a scratch filename. This exercises discovery inputs without loading a DLL.
int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::string id = "a0332a50-92a6-4709-92d7-0d0c47086453";
    auto parse = [&](const std::string& range)
    {
        std::ofstream(argv[1]) << R"({"schemaVersion":1,"apiVersion":1,"id":"06F806A5-BD7E-48D7-81FF-777FF93EA87B","name":"Test","author":"Test","description":"Test","version":"1.0.0","dependencies":[{"id":")"
                               << id << R"(","version":")" << range << R"("}]})";
        return mods::readManifest(argv[1]);
    };
    auto a = parse(">=1.2.0 <2.0.0 || ^0.0.4");
    assert(a.UUID == "06f806a5-bd7e-48d7-81ff-777ff93ea87b");
    auto check = [&](const char* v)
    {
        return mods::matches(a.Dependencies.front().Versions, semver::version::parse(v));
    };
    assert(check("1.10.0+custom") && check("0.0.4"));
    assert(!check("2.0.0") && !check("0.0.5") && !check("1.3.0-beta.1"));
    a = parse("~1.2.0-beta.2");
    assert(check("1.2.0-beta.10") && check("1.2.9") && !check("1.3.0") && !check("1.2.0-beta.1"));
    for (const auto* bad : { "", "^1", "=>1.0.0", "* ||", "1.02.0" })
    {
        bool rejected = false;
        try
        {
            parse(bad);
        }
        catch (const std::exception&)
        {
            rejected = true;
        }
        assert(rejected);
    }
    a = parse("^1.0.0");
    mods::Manifest b;
    b.UUID = id;
    b.Version = semver::version::parse("1.0.0");
    std::map<std::string, const mods::Manifest*> available{ { a.UUID, &a } };
    assert(mods::plan(available).Errors.contains(a.UUID));
    a.Dependencies[0].Optional = true;
    assert(mods::plan(available).Order == std::vector<std::string>{ a.UUID });
    available.emplace(b.UUID, &b);
    assert((mods::plan(available).Order == std::vector<std::string>{ b.UUID, a.UUID }));
    b.Dependencies.push_back(a.Dependencies[0]);
    b.Dependencies[0].Reference = a.UUID;
    b.Dependencies[0].Optional = false;
    assert((mods::plan(available).Order == std::vector<std::string>{ a.UUID, b.UUID }));
    a.Dependencies[0].Optional = false;
    auto cycle = mods::plan(available);
    assert(cycle.Order.empty() && cycle.Errors.size() == 2);
    std::ofstream(argv[1]) << R"({"schemaVersion":1,"apiVersion":2,"id":"blackout-ui","defaultEnabled":true,"requiresRestart":true,"uuid":"06f806a5-bd7e-48d7-81ff-777ff93ea87b","name":"UI","author":"Test","description":"Test","version":"1.2.0","dependencies":[{"id":"blackout-core","version":"^1.0.0"}]})";
    auto ui = mods::readManifest(argv[1]);
    assert(ui.ID == "blackout-ui" && ui.Dependencies[0].Reference == "blackout-core");
    b.ID = "blackout-core";
    b.Dependencies.clear();
    mods::ModIndex index;
    index.add(b);
    index.add(ui);
    index.resolveDependencies(ui);
    assert(ui.Dependencies[0].Reference == b.UUID);
    available[ui.UUID] = &ui;
    assert((mods::plan(available).Order == std::vector<std::string>{ b.UUID, ui.UUID }));
    assert(ui.DefaultEnabled && ui.RequiresRestart && !a.DefaultEnabled && !a.RequiresRestart);
    mods::ActivationPolicy active;
    active.initialize(mods::plan(available), available, { ui.UUID, b.UUID });
    assert(active.requiredFor(ui.UUID) == (std::set<std::string>{ ui.UUID, b.UUID }));
    assert(active.effective(ui.UUID, false) && active.effective(b.UUID, false));
    mods::ActivationPolicy pending;
    pending.initialize(mods::plan(available), available, {});
    assert(!pending.effective(ui.UUID, true) && pending.effective(b.UUID, true));
    // Even a saved disable for the provider cannot orphan an always-active consumer.
    assert(!ui.AlwaysActive);
    std::ifstream original(argv[1]);
    const std::string json((std::istreambuf_iterator<char>(original)), {});
    original.close();
    std::ofstream(argv[1]) << json.substr(0, 1) << R"("always_active":true,)" << json.substr(1);
    ui = mods::readManifest(argv[1]);
    assert(ui.AlwaysActive);
    index.resolveDependencies(ui);
    mods::ActivationPolicy pinned;
    pinned.initialize(mods::plan(available), available, {});
    assert(pinned.alwaysActive(ui.UUID) && pinned.alwaysActive(b.UUID));
    assert(pinned.effective(ui.UUID, false) && pinned.effective(b.UUID, false));
    ui.Dependencies.push_back(ui.Dependencies.front());
    ui.Dependencies.back().Reference = b.ID;
    bool rejected = false;
    try
    {
        index.resolveDependencies(ui);
    }
    catch (const std::exception&)
    {
        rejected = true;
    }
    assert(rejected);
    index.add(b);
    assert(index.ambiguous(b.ID) && index.resolve(b.ID) == b.ID);
    std::cout << "Manifest, range and dependency checks passed\n";
}
