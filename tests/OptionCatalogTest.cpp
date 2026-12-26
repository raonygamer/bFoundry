#include <foundry/events/EventBus.hpp>
#include <foundry/ui/options/OptionEvents.hpp>
#include <foundry/ui/options/OptionNavigator.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/OptionsMenu.hpp>
#include <runner/tests/Suite.hpp>

#include <cstdio>
#include <cstdlib>
#include <utility>

/// Exercises mod registration and navigation without a running title.
namespace
{
    using namespace foundry::ui::options;
    using namespace foundry::ui::screens;

    /// Reports the first violated menu contract, including in release builds.
    ///
    /// @param condition Relationship being tested.
    /// @param message Description of the expected behavior.
    void Check(bool condition, const char* message)
    {
        if (!condition)
        {
            std::fprintf(stderr, "options: %s\n", message);
            throw runner::tests::Failure{};
        }
    }

    /// Two contributors can populate the same branch even after an early catalog read.
    void SharedPages()
    {
        foundry::events::EventBus events;
        bool enabled = false;
        bool allowed = true;
        OptionCatalog catalog(&events);
        auto display = catalog.Page("display", "DISPLAY", 1);
        catalog.Branch("display", "graphics", "GRAPHICS", 2);
        Check(catalog.GetEntries().empty(), "empty branches stay hidden");
        auto contributor = events.Subscribe<OptionCatalogBuilding>([&](OptionCatalogBuilding& event)
        {
            auto graphics = event.Catalog.Page("graphics", "GRAPHICS");
            auto toggle = OptionRow::Toggle("EFFECT", [&]
            {
                return enabled;
            }, [&](bool value)
            {
                enabled = value;
            });
            toggle.SetAvailable([&]
            {
                return allowed;
            });
            graphics->Add(std::move(toggle), 2);
            graphics->Actions[static_cast<std::size_t>(OptionCommand::Apply)] = { "APPLY", [&]
            {
                return enabled;
            }, []
            {
                return true;
            } };
        });
        auto other = events.Subscribe<OptionCatalogBuilding>([](OptionCatalogBuilding& event)
        {
            event.Catalog.Branch("display", "graphics", "GRAPHICS", 2);
            auto action = OptionRow::Action("SETUP", []
            {
            });
            action.Menus = OptionMenus::Title;
            event.Catalog.Page("graphics", "GRAPHICS")->Add(std::move(action), 1);
        });
        OptionCatalogBuilding building(catalog);
        events.Publish(building);
        catalog.Refresh();
        catalog.Refresh();
        Check(catalog.GetEntries().size() == 1 && catalog.GetEntries().front() == display.get(), "one display entry");
        auto* page = catalog.Find("graphics");
        Check(page && display->Rows.size() == 1 && display->Rows.front().GetLinked() == page, "one link to the shared graphics page");
        Check(page->Rows.size() == 2 && !page->Rows[0].IsVisible(OptionMenus::Pause) && page->Rows[1].IsVisible(OptionMenus::Pause), "pause visibility preserves priorities");
        Check(catalog.GetID(*page) == "graphics", "stable page identity");
        std::vector<std::size_t> visible = { 0, 1 };
        auto filter = events.Subscribe<OptionPageBuilding>([](OptionPageBuilding& event)
        {
            event.Rows.erase(event.Rows.begin());
        });
        OptionPageBuilding visit(OptionMenus::Title, *page, visible, 0);
        events.Publish(visit);
        Check(visible.size() == 1 && visible.front() == 1 && page->Rows.size() == 2, "a presentation filter leaves the catalog intact");
        int changes = 0;
        auto observed = events.Subscribe<OptionActivated>([&](OptionActivated& event)
        {
            Check(&event.Page == page, "events identify the originating page");
            if (changes++ == 0)
            {
                Check(enabled && event.Row == 1 && !event.Command && event.Direction == 1, "notification follows the write at its catalog index");
            }
            else
            {
                Check(!event.Row && event.Command == OptionCommand::Apply, "footer action is distinct from a row");
            }
        });
        OptionNavigator navigator(catalog);
        Check(navigator.Open(display.get()) && navigator.Change(0, 0), "open child through its link");
        Check(!navigator.Run(OptionCommand::Apply) && changes == 0, "navigation and refused commands do not publish edits");
        Check(navigator.Change(visible.front(), 1) && navigator.Run(OptionCommand::Apply), "step and apply a mod setting");
        allowed = false;
        Check(!navigator.Change(1, 0) && changes == 2, "disabled settings cannot be changed");
        Check(navigator.Back() && navigator.GetPage() == display.get(), "back restores the parent");
    }

    /// Removing one owner's settings must invalidate its open path and leave other owners alone.
    void ModTabs()
    {
        OptionCatalog catalog;
        auto first = catalog.ModTab("first", "audio", "AUDIO");
        auto second = catalog.ModTab("second", "audio", "AUDIO");
        auto* root = catalog.Find(pages::ModSettings.ID);
        Check(root && root->IsVisible(OptionMenus::Title) && !root->HasRows(OptionMenus::Title), "empty tabs leave a visible inactive entry");
        first->Add(OptionRow::Action("TEST", []
        {
        }),
                   0);
        second->Add(OptionRow::Action("TEST", []
        {
        }),
                    0);
        catalog.Refresh();
        first->Rows[0].Menus = OptionMenus::Title;
        second->Menus = OptionMenus::Title;
        Check(root->HasRows(OptionMenus::Title) && !root->HasRows(OptionMenus::Pause), "check both tab and row visibility");
        Check(root && root->Rows.size() == 2, "same tab name is scoped to each mod");
        OptionNavigator navigator(catalog);
        Check(navigator.Open(root) && navigator.Open(first.get()), "open the first mod");
        catalog.RemoveModTabs("first");
        first.reset();
        Check(!navigator.GetPage() && !navigator.Change(0, 0), "discard the path to a removed tab");
        Check(root->Rows.size() == 1 && root->Rows[0].GetLinked() == second.get(), "keep other contributions");
        catalog.RemoveModTabs("second");
        Check(catalog.GetEntries().size() == 1 && !root->HasRows(OptionMenus::Title) && !navigator.Open(root), "empty persistent entry has no destination");
    }
}

/// Runs the options integration checks.
///
/// @return Success after every check passes.
static int Run()
{
    SharedPages();
    ModTabs();
    return EXIT_SUCCESS;
}

static const runner::tests::Suite Test(BRUNNER_TEST_NAME, Run);
