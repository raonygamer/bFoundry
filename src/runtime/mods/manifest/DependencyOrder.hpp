#pragma once
#include "runtime/mods/manifest/Manifest.hpp"
#include <map>
#include <set>

namespace mods
{
    struct LoadPlan
    {
        std::vector<std::string> Order;
        std::map<std::string, std::string> Errors;
    };

    LoadPlan plan(const std::map<std::string, const Manifest*>& available, const std::string& runtime = {}, const std::set<std::string>& bundles = {});
}
