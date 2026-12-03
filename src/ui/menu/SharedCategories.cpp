#include "SharedCategories.hpp"
#include <algorithm>
#include <blackout/OptionBranch.hpp>
#include <blackout/Preferences.hpp>
#include <blackout/ServiceDirectory.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SettingActions.hpp>
#include <blackout/SettingAvailability.hpp>
#include <blackout/SettingDetails.hpp>
#include <blackout/SettingProgress.hpp>
#include <blackout/SettingValues.hpp>
#include <blackout/SetupOptions.hpp>
#include <cstring>
#include <tuple>

namespace ui
{
    namespace
    {
        constexpr char s_ModSettings[] = "menu.shared.mod-settings";
        constexpr int s_ModSettingsOrder = 900; // below the game's own groups, above MODS
    }

    thread_local SharedCategories SharedCategories::s_Instance;
    const blackout::ModAPI* SharedCategories::s_API{};

    bool SharedCategories::publish(const blackout::ModAPI& api)
    {
        s_API = &api;
        static constexpr blackout::OptionCategories s_Categories{ [](void* context, blackout::OptionCategories::Visitor visitor)
        {
            visit(context, visitor, false);
        } };
        static constexpr blackout::OptionCategories s_Pause{ [](void* context, blackout::OptionCategories::Visitor visitor)
        {
            visit(context, visitor, true);
        } };
        static constexpr blackout::ModSettingsMenu s_Menu{ [](const blackout::ModAPI* owner, const blackout::SharedOptions* tab)
        {
            if (!owner || !owner->ID || !tab || !tab->ID || !*tab->ID || !tab->Title || !*tab->Title || (tab->Count && !tab->Rows))
                return false;
            return owner->publishService((std::string(blackout::ModSettingsMenu::TabPrefix) + owner->ID + "." + tab->ID).c_str(), tab);
        } };
        return api.publishService(blackout::ModSettingsMenuService, &s_Menu) && api.publishService(blackout::OptionCategoriesService, &s_Categories) && api.publishService(blackout::optionsPageCategories("PauseMenuOptionXbox").c_str(), &s_Pause);
    }

    void SharedCategories::collect(const char* name)
    {
        blackout::ServiceRef<blackout::SharedOptions> fragment(*s_API, name);
        if (!fragment || !fragment->ID || !fragment->Title || (fragment->Count && !fragment->Rows))
            return;
        auto& category = m_Categories.try_emplace(std::string("menu.shared.") + fragment->ID, Category{ fragment->Title, fragment->Order }).first->second;
        category.Order = std::min(category.Order, fragment->Order);
        category.Contributors.emplace_back(name);
        collectRows(category, fragment->Title, *fragment);
    }

    void SharedCategories::collectTab(const char* name)
    {
        blackout::ServiceRef<blackout::SharedOptions> tab(*s_API, name);
        if (!tab || !tab->ID || !tab->Title || (tab->Count && !tab->Rows))
            return;
        const auto id = std::string(blackout::ModSettingsMenu::PagePrefix) + (name + std::strlen(blackout::ModSettingsMenu::TabPrefix));
        auto& category = m_Categories.try_emplace(id, Category{ tab->Title, tab->Order }).first->second;
        category.Nested = category.Persistent = true;
        category.Contributors.emplace_back(name);
        collectRows(category, tab->Title, *tab);
        m_Categories.at(s_ModSettings).Rows.push_back({ id, tab->Title, {}, {}, 0, tab->Order, id });
    }

    void SharedCategories::collectRows(Category& category, const char* title, const blackout::SharedOptions& fragment)
    {
        for (std::size_t i = 0; i < fragment.Count; ++i)
        {
            const auto& item = fragment.Rows[i];
            if (!item.Group || std::string_view(item.Group) != title || !item.Label || !item.Provider || item.Kind != blackout::ControlKind::Value || !blackout::ServiceRef<blackout::SettingValues>(*s_API, item.Provider))
                continue;
            const auto id = std::string(item.Provider) + "." + std::to_string(item.Control);
            if (std::ranges::find(category.Rows, id, &Row::ID) == category.Rows.end())
            {
                auto availability = blackout::SettingAvailability::serviceName(item.Provider);
                if (!blackout::ServiceRef<blackout::SettingAvailability>(*s_API, availability.c_str()))
                    availability.clear();
                auto actions = blackout::SettingActions::serviceName(item.Provider);
                if (!blackout::ServiceRef<blackout::SettingActions>(*s_API, actions.c_str()))
                    actions.clear();
                auto progress = blackout::SettingProgress::serviceName(item.Provider);
                if (!blackout::ServiceRef<blackout::SettingProgress>(*s_API, progress.c_str()))
                    progress.clear();
                std::string page;
                const auto detailsService = blackout::SettingDetails::serviceName(item.Provider);
                if (blackout::ServiceRef<blackout::SettingDetails> details(*s_API, detailsService.c_str()); details)
                    if (const auto target = details->page(item.Control))
                        page = target;
                category.Rows.push_back({ id, item.Label, item.Provider, std::move(availability), item.Control, item.Order, {}, std::move(actions), std::move(progress), std::move(page) });
            }
        }
    }

    void SharedCategories::attachBranch(const char* name)
    {
        blackout::ServiceRef<blackout::OptionBranch> branch(*s_API, name);
        if (!branch || !branch->Parent || !branch->Child || !branch->Label)
            return;
        auto parent = m_Categories.find(branch->Parent);
        if (parent == m_Categories.end())
            return;
        auto child = m_Categories.find(branch->Child);
        if (child == parent)
            return;
        if (child != m_Categories.end())
            child->second.Nested = true;
        else if (!blackout::ServiceRef<blackout::OptionScreen>(*s_API, branch->Child))
            return;
        parent->second.Rows.push_back({ branch->Child, branch->Label, {}, {}, 0, branch->Order, branch->Child });
    }

    void SharedCategories::attachDetails()
    {
        for (auto& [id, category] : m_Categories)
            for (auto& row : category.Rows)
            {
                if (row.Details.empty())
                    continue;
                const auto page = m_Categories.find(row.Details);
                if (page == m_Categories.end() || &page->second == &category || page->second.Rows.empty())
                    row.Details.clear();
                else
                    page->second.Nested = true;
            }
    }

    void SharedCategories::refresh()
    {
        blackout::ServiceRef<blackout::ServiceDirectory> directory(*s_API, blackout::ServiceDirectoryService);
        if (!directory || directory->revision() == m_Revision)
            return;
        m_Revision = directory->revision();
        m_Selected = nullptr;
        m_Categories.clear();
        auto& modSettings = m_Categories.try_emplace(s_ModSettings, Category{ "MOD SETTINGS", s_ModSettingsOrder }).first->second;
        modSettings.Persistent = true;
        directory->visit(blackout::ModSettingsMenu::TabPrefix, this, [](void* context, const char* name)
        {
            static_cast<SharedCategories*>(context)->collectTab(name);
        });
        directory->visit(blackout::SharedOptions::Prefix, this, [](void* context, const char* name)
        {
            static_cast<SharedCategories*>(context)->collect(name);
        });
        std::vector<std::string> branches;
        directory->visit(blackout::OptionBranch::Prefix, &branches, [](void* context, const char* name)
        {
            static_cast<std::vector<std::string>*>(context)->emplace_back(name);
        });
        for (const auto& name : branches)
            attachBranch(name.c_str());
        attachDetails();
        std::erase_if(m_Categories, [](const auto& pair)
        {
            return pair.second.Rows.empty() && !pair.second.Persistent;
        });
        for (auto& [id, category] : m_Categories)
            std::ranges::sort(category.Rows, [](const Row& a, const Row& b)
            {
                return std::tie(a.Order, a.ID) < std::tie(b.Order, b.ID);
            });
    }

    void SharedCategories::visit(void* context, blackout::OptionCategories::Visitor visitor, bool attached)
    {
        auto& self = s_Instance;
        self.refresh();
        blackout::ServiceRef<blackout::SetupCategory> picture(*s_API, blackout::PictureSetupCategory);
        if (visitor)
            for (const auto& [id, category] : self.m_Categories)
                if (!category.Nested && attached == (picture && picture->Screen && id == picture->Screen))
                    visitor(context, { attached && picture->Title ? picture->Title : category.Title.c_str(), id.c_str(), category.Order });
    }

    bool SharedCategories::empty(const char* service)
    {
        auto& self = s_Instance;
        if (!service || !std::string_view(service).starts_with("menu.shared."))
            return false;
        // refreshing forgets the open category, whose screen the list may still be reading
        const std::string selected = self.m_SelectedID;
        self.refresh();
        if (!self.m_Selected && !selected.empty())
            if (const auto open = self.m_Categories.find(selected); open != self.m_Categories.end())
                self.m_Selected = &open->second;
        const auto it = self.m_Categories.find(service);
        return it != self.m_Categories.end() && it->second.Rows.empty();
    }

    const blackout::OptionScreen* SharedCategories::open(const char* service, bool entering)
    {
        auto& self = s_Instance;
        if (!service || !std::string_view(service).starts_with("menu.shared."))
            return nullptr;
        self.refresh();
        auto it = self.m_Categories.find(service);
        if (it == self.m_Categories.end())
            return nullptr;
        self.m_Selected = &it->second;
        self.m_SelectedID = it->first;
        if (entering)
            for (const auto& name : it->second.Contributors)
            {
                blackout::ServiceRef<blackout::SharedOptions> fragment(*s_API, name.c_str());
                if (fragment)
                    fragment->begin();
            }
        blackout::ServiceRef<blackout::SetupCategory> picture(*s_API, blackout::PictureSetupCategory);
        const bool attached = picture && picture->Screen && it->first == picture->Screen;
        self.m_Screen = { attached && picture->Title ? picture->Title : it->second.Title.c_str(), nullptr, nullptr, it->second.Rows.size(), row, activate };
        return &self.m_Screen;
    }

    const blackout::OptionLinks* SharedCategories::links(const blackout::OptionScreen& screen)
    {
        static constexpr blackout::OptionLinks s_Links{ [](std::size_t index) -> const char*
        {
            const auto category = s_Instance.m_Selected;
            if (!category || index >= category->Rows.size() || category->Rows[index].Target.empty())
                return nullptr;
            return category->Rows[index].Target.c_str();
        } };
        return &screen == &s_Instance.m_Screen ? &s_Links : nullptr;
    }

    blackout::OptionRow SharedCategories::row(std::size_t index)
    {
        auto& self = s_Instance;
        if (!self.m_Selected || index >= self.m_Selected->Rows.size())
            return { "", "" };
        const auto& item = self.m_Selected->Rows[index];
        if (!item.Target.empty())
            return { item.Label.c_str(), "" };
        thread_local char value[128];
        value[0] = 0;
        blackout::ServiceRef<blackout::SettingValues> provider(*s_API, item.Provider.c_str());
        if (provider)
            provider->value(item.Control, 0, value, sizeof(value));
        return { item.Label.c_str(), value };
    }

    bool SharedCategories::enabled(const blackout::OptionScreen& screen, std::size_t index)
    {
        auto& self = s_Instance;
        if (&screen != &self.m_Screen)
            return true;
        if (!self.m_Selected || index >= self.m_Selected->Rows.size())
            return false;
        const auto& item = self.m_Selected->Rows[index];
        if (item.Availability.empty())
            return true;
        blackout::ServiceRef<blackout::SettingAvailability> state(*s_API, item.Availability.c_str());
        return state && state->enabled(item.Control);
    }

    bool SharedCategories::isAction(const blackout::OptionScreen& screen, std::size_t index)
    {
        auto& self = s_Instance;
        if (&screen != &self.m_Screen || !self.m_Selected || index >= self.m_Selected->Rows.size() || self.m_Selected->Rows[index].Actions.empty())
            return false;
        const auto& item = self.m_Selected->Rows[index];
        blackout::ServiceRef<blackout::SettingActions> actions(*s_API, item.Actions.c_str());
        return actions && actions->isAction(item.Control);
    }

    float SharedCategories::progress(const blackout::OptionScreen& screen, std::size_t index)
    {
        auto& self = s_Instance;
        if (&screen != &self.m_Screen || !self.m_Selected || index >= self.m_Selected->Rows.size() || self.m_Selected->Rows[index].Progress.empty())
            return -1.f;
        const auto& item = self.m_Selected->Rows[index];
        blackout::ServiceRef<blackout::SettingProgress> progress(*s_API, item.Progress.c_str());
        return progress ? progress->progress(item.Control) : -1.f;
    }

    bool SharedCategories::hasDetails(const blackout::OptionScreen& screen)
    {
        const auto category = s_Instance.m_Selected;
        return &screen == &s_Instance.m_Screen && category && std::ranges::any_of(category->Rows, [](const Row& row)
        {
            return !row.Details.empty();
        });
    }

    const char* SharedCategories::details(const blackout::OptionScreen& screen, std::size_t index)
    {
        const auto category = s_Instance.m_Selected;
        if (&screen != &s_Instance.m_Screen || !category || index >= category->Rows.size() || category->Rows[index].Details.empty() || !enabled(screen, index))
            return nullptr;
        return category->Rows[index].Details.c_str();
    }

    bool SharedCategories::activate(std::size_t index, blackout::OptionAction action)
    {
        auto& self = s_Instance;
        if (!enabled(self.m_Screen, index))
            return false;
        const auto& item = self.m_Selected->Rows[index];
        if (!item.Target.empty())
            return false;
        if (isAction(self.m_Screen, index))
        {
            blackout::ServiceRef<blackout::SettingActions> actions(*s_API, item.Actions.c_str());
            return action == blackout::OptionAction::Confirm && actions && actions->run(item.Control);
        }
        blackout::ServiceRef<blackout::SettingValues> provider(*s_API, item.Provider.c_str());
        if (!provider)
            return false;
        char value[128]{};
        provider->value(item.Control, action == blackout::OptionAction::Previous ? -1 : 1, value, sizeof(value));
        if (blackout::ServiceRef<blackout::PreferenceFile> file(*s_API, blackout::PreferenceFileService); file)
            file->save();
        return true;
    }
}
