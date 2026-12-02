#pragma once
#include <blackout/ModImport.hpp>
#include <string>
#include <vector>

namespace mods
{
    class ModManagement
    {
    public:
        static const blackout::ModsMenu& service();
        static const blackout::ModImport& imports();

    private:
        static void chooseImport();
        static bool pollImport(std::string& message);
        static std::vector<std::string> preview();
        static void finishImport(bool accept, std::string& message);
    };
}
