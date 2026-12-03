#pragma once
#include <blackout/ModSettingsMenu.hpp>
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
        // a row Confirm runs, such as a button
        static bool isAction(const blackout::OptionScreen& screen, std::size_t index);
        // 0 to 1, negative for a row without a bar
        static float progress(const blackout::OptionScreen& screen, std::size_t index);
        // whether any row of the screen has a page of its own settings
        static bool hasDetails(const blackout::OptionScreen& screen);
        // that page, for a row that is enabled, or null
        static const char* details(const blackout::OptionScreen& screen, std::size_t index);
        static const blackout::OptionScreen* open(const char* service, bool entering = false);
        // a category that exists and has nothing to show yet
        static bool empty(const char* service);

    private:
        struct Row
        {
            std::string ID, Label, Provider, Availability;
            int Control, Order;
            std::string Target;
            std::string Actions, Progress; // companions of the provider, empty without one
            std::string Details{};         // the category holding the row's own settings, empty without one
        };

        struct Category
        {
            std::string Title;
            int Order;
            std::vector<Row> Rows;
            std::vector<std::string> Contributors;
            bool Nested{};
            bool Persistent{}; // listed even without rows
        };

        void refresh();
        void attachBranch(const char* name);
        void attachDetails();
        void collect(const char* name);
        void collectTab(const char* name);
        void collectRows(Category& category, const char* title, const blackout::SharedOptions& fragment);
        static void visit(void* context, blackout::OptionCategories::Visitor visitor, bool attached);
        static blackout::OptionRow row(std::size_t index);
        static bool activate(std::size_t index, blackout::OptionAction action);
        static thread_local SharedCategories s_Instance;
        static const blackout::ModAPI* s_API;
        std::map<std::string, Category, std::less<>> m_Categories;
        std::uint64_t m_Revision{};
        const Category* m_Selected{};
        std::string m_SelectedID;
        blackout::OptionScreen m_Screen{};
    };
}
