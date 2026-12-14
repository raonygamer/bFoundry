#include <foundry/ui/screens/ModsScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/i18n/Message.hpp>
#include <foundry/ui/options/SharedPages.hpp>
#include <foundry/ui/screens/OptionsMenuScene.hpp>

#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using black::FrontEnd;
        using i18n::Message;

        /// Presents the stored choice without implying that a pending restart has taken effect.
        ///
        /// @param mod Listing from the modManager.
        /// @return Toggle state or the fixed activation policy.
        std::string Status(const mods::ModListing& mod)
        {
            if (mod.AlwaysActive || mod.Runtime)
            {
                return "ALWAYS ACTIVE";
            }
            return mod.Enabled ? "ON" : "OFF";
        }
    }

    std::unique_ptr<PageScene> ModsScene::Make(options::OptionMenus menu, std::size_t selection, std::string message)
    {
        auto& modManager = GetRuntime().GetMods();
        auto snapshot = std::make_shared<Listing>();
        snapshot->Menu = menu;
        snapshot->Selected = selection;
        snapshot->Revision = modManager.GetRevision();
        snapshot->Catalog.Refresh(modManager);
        auto design = OptionsMenuScene::Design(menu, MenuLabel::Caption("MODS"));
        design.Focus = selection;
        design.Values = true;
        const auto& entries = snapshot->Catalog.GetEntries();
        for (const auto& mod : entries)
        {
            design.Rows.push_back(MenuLabel::Literal(Message::Upper(mod.Name)));
        }
        design.Rows.push_back(MenuLabel::Caption("IMPORT"));
        design.Rows.push_back(MenuLabel::Caption("RESTART GAME"));
        auto result = std::unique_ptr<ModsScene>(new ModsScene(design, snapshot, View::List));
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            result->SetValue(index, Status(entries[index]), true);
        }
        result->SetValue(entries.size(), Message::Upper(message), true);
        result->SetValue(entries.size() + 1, modManager.IsRestartPending() ? "RESTART REQUIRED" : "", true);
        return result;
    }

    ModsScene::ModsScene(const MenuPageDesign& design, std::shared_ptr<Listing> snapshot, View mode) :
        MenuPageScene(design),
        listing(std::move(snapshot)),
        view(mode)
    {
    }

    bool ModsScene::Open(View mode, const std::vector<std::string>& lines)
    {
        listing->Selected = GetFocus();
        auto design = OptionsMenuScene::Design(listing->Menu, MenuLabel::Caption("MODS"));
        design.Values = true;
        if (mode == View::Details)
        {
            const auto& mod = listing->Catalog.GetEntries()[listing->Selected];
            design.Rows.push_back(MenuLabel::GameString("$FE_BACK"));
            if (mod.CanToggle())
            {
                design.Rows.push_back(MenuLabel::Caption(mod.Enabled ? "DISABLE" : "ENABLE"));
            }
            for (const auto& line : listing->Catalog.Details(listing->Selected))
            {
                if (!line.empty())
                {
                    design.Rows.push_back(MenuLabel::Literal(Message::Upper(line)));
                }
            }
        }
        else
        {
            design.Title = MenuLabel::Caption(mode == View::Import ? "APPLY CHANGES?" : "RESTART GAME?");
            design.Rows = { MenuLabel::GameString("$FE_NO"), MenuLabel::GameString("$FE_YES") };
            for (const auto& line : lines)
            {
                design.Rows.push_back(MenuLabel::Literal(Message::Upper(line)));
            }
        }
        return Follow(std::unique_ptr<PageScene>(new ModsScene(design, listing, mode)));
    }

    bool ModsScene::Toggle(std::size_t index)
    {
        const auto& mod = listing->Catalog.GetEntries()[index];
        auto& modManager = GetRuntime().GetMods();
        if (!mod.CanToggle() || modManager.GetRevision() != listing->Revision || !modManager.SetEnabled(mod.UUID, !mod.Enabled))
        {
            return false;
        }
        return Follow(Make(listing->Menu, index));
    }

    bool ModsScene::HandleInput(FrontEnd& frontEnd)
    {
        if (view != View::List || frontEnd.PageState != FrontEnd::RunningPage)
        {
            return false;
        }
        auto& runtime = GetRuntime();
        auto& imports = runtime.GetImports();
        const auto message = imports.Poll();
        if (auto preview = imports.GetPreview(); !preview.empty())
        {
            return Open(View::Import, preview);
        }
        if (runtime.GetMods().GetRevision() != listing->Revision)
        {
            return Follow(Make(listing->Menu, GetFocus(), message.value_or("")));
        }
        const auto count = listing->Catalog.GetEntries().size();
        if (message)
        {
            SetValue(count, Message::Upper(*message), true);
        }
        if (GetFocus() < count && (frontEnd.Input == black::MenuInput::Left || frontEnd.Input == black::MenuInput::Right))
        {
            Play(Toggle(GetFocus()) ? FrontEnd::Sound::Scroll : FrontEnd::Sound::Cancel);
            return true;
        }
        return false;
    }

    bool ModsScene::Confirm(FrontEnd& frontEnd, std::size_t row)
    {
        const auto count = listing->Catalog.GetEntries().size();
        if (view == View::List)
        {
            if (row < count)
            {
                return Open(View::Details);
            }
            if (row == count)
            {
                GetRuntime().GetImports().Choose();
                return true;
            }
            return Open(View::Restart);
        }
        if (!row)
        {
            return GoBack(frontEnd);
        }
        if (row != 1)
        {
            return false;
        }
        if (view == View::Restart)
        {
            return GetRuntime().GetMods().RequestRestart();
        }
        if (view == View::Import)
        {
            return Follow(Make(listing->Menu, listing->Selected, GetRuntime().GetImports().Finish(true)));
        }
        return Toggle(listing->Selected);
    }

    bool ModsScene::GoBack(FrontEnd&)
    {
        if (view == View::List)
        {
            return Follow(OptionsMenuScene::Make(listing->Menu, options::pages::Mods.ID));
        }
        if (view == View::Import)
        {
            GetRuntime().GetImports().Finish(false);
        }
        return Follow(Make(listing->Menu, listing->Selected));
    }
}
