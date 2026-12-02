#pragma once
#include <filesystem>
#include <semver/semver.hpp>
#include <string>
#include <vector>

namespace mods
{
    struct Constraint
    {
        std::string Operator;
        semver::version Bound;
        bool matches(const semver::version& version) const;
    };

    using Range = std::vector<std::vector<Constraint>>;

    struct Dependency
    {
        std::string Reference, Expression;
        Range Versions;
        bool Optional;
    };

    struct Manifest
    {
        std::string ID;
        std::string UUID, Name, Author, Description, VersionText;
        semver::version Version;
        std::vector<Dependency> Dependencies;
        std::vector<std::string> Supersedes;
        bool IsRuntime = false;
        bool AlwaysActive = false;
        bool DefaultEnabled = false;
        bool RequiresRestart = false;
        unsigned APIVersion = 1;
        std::string Activation = "always";
    };

    Manifest readManifest(const std::filesystem::path& path);
    bool matches(const Range& range, const semver::version& version);
}
