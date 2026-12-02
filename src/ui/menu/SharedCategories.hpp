#pragma once
#include <blackout/OptionCategories.hpp>
#include <blackout/OptionGroup.hpp>
#include <blackout/OptionScreen.hpp>
#include <blackout/SharedOptions.hpp>
#include <map>
#include <string>
#include <vector>

namespace ui
{
    class SharedCategories
    {
    public:
        static bool publish(const blackout::ModAPI& api);
        static const blackout::OptionLinks* links(const blackout::OptionScreen& screen);
        static bool enabled(const blackout::OptionScreen& screen, std::size_t index);
        static const blackout::OptionScreen* open(const char* service, bool entering = false);

    private:
        struct Row
        {
            std::string ID, Label, Provider, Availability;
            int Control, Order;
            std::string Target;
        };

        struct Category
        {
            std::string Title;
            int Order;
            std::vector<Row> Rows;
            std::vector<std::string> Contributors;
            bool Nested{};
        };

        void refresh();
        void collect(const char* name);
        static void visit(void* context, blackout::OptionCategories::Visitor visitor, bool attached);
        static blackout::OptionRow row(std::size_t index);
        static bool activate(std::size_t index, blackout::OptionAction action);
        static thread_local SharedCategories s_Instance;
        static const blackout::ModAPI* s_API;
        std::map<std::string, Category, std::less<>> m_Categories;
        std::uint64_t m_Revision{};
        const Category* m_Selected{};
        blackout::OptionScreen m_Screen{};
    };
}
