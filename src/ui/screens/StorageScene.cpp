#include <foundry/ui/screens/StorageScene.hpp>

#include <foundry/Runtime.hpp>
#include <foundry/game/NameHash.hpp>
#include <foundry/ui/options/NativeOption.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <algorithm>
#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using options::NativeOption;
        using scene::ButtonPromptBlueprint;

        constexpr int Slots = 3;                                   ///< MemCardSlots and MemCardMessage each have three option fields.
        constexpr std::string_view Select = "MemcardSelectOption"; ///< Bound by the active storage group.

        /// Binds a game index to an action rather than deriving it from the displayed row.
        ///
        /// @param page Source of the choice.
        /// @param index FE_MemcardOptionSelected value for this button.
        /// @return Action which commits the index only after reserving the native call.
        MenuCallback Selection(StoragePage page, int index)
        {
            return [page, index](black::FrontEnd&)
            {
                if (!NativeOption::QueueSelection(Select, game::NameHash("FE_MemcardOptionSelected"), index))
                {
                    return false;
                }
                StorageSelectionQueued event;
                event.Page = page;
                event.Choice = index;
                GetRuntime().GetEvents().Publish(event);
                return true;
            };
        }

        /// Decodes the five ButtonIconTypes combinations used by InitMessageBoxCommon.
        ///
        /// @param type FE_MemcardPrompt, or one for MemCardSlots.
        /// @return Device-aware prompts in movie order.
        std::vector<MenuPrompt> Prompts(int type)
        {
            std::vector<MenuPrompt> prompts;
            if (type >= 1 && type <= 3)
            {
                prompts.push_back({ ButtonPromptBlueprint::Select({}), MenuLabel::GameString("$FE_SELECT") });
            }
            if (type == 1 || type == 2 || type == 4 || type == 5)
            {
                prompts.push_back({ ButtonPromptBlueprint::Confirm({}), MenuLabel::GameString("$FE_CONFIRM") });
            }
            if (type == 1 || type == 3 || type == 4)
            {
                prompts.push_back({ ButtonPromptBlueprint::Back({}), MenuLabel::GameString("$FE_BACK") });
            }
            return prompts;
        }

        /// Removes only the blank lines used to position a message in the movie's fixed text field.
        ///
        /// @return Localized message with internal line breaks intact.
        MenuLabel Message()
        {
            auto text = NativeOption::Text(game::NameHash("FE_MEMCARDMESSAGE"));
            text.erase(0, text.find_first_not_of("\r\n"));
            return MenuLabel::Literal(std::move(text));
        }
    }

    void StorageScene::Install(FrontEndPageRegistry& pages)
    {
        for (const auto& [name, kind] : { std::pair{ "MemCardMessage", StoragePage::Message }, std::pair{ "MemCardSlots", StoragePage::Slots }, std::pair{ "CreateBlackProfile", StoragePage::Create } })
        {
            pages.Replace(name, [kind](GPointer<const char>)
            {
                return Make(kind);
            });
        }
    }

    std::unique_ptr<PageScene> StorageScene::Make(StoragePage page)
    {
        const auto selected = NativeOption::Integer(game::NameHash("FE_MemcardOptionSelected"));
        const auto count = NativeOption::Integer(game::NameHash("FE_MemcardOptionCount"));
        const auto prompt = NativeOption::Integer(game::NameHash("FE_MemcardPrompt"));
        if (!selected || !NativeOption(Select).Available() || (page == StoragePage::Message && (!count || !prompt || *count < 0 || *count > Slots)))
        {
            return nullptr;
        }
        StorageMenuBuilding menu;
        menu.Page = page;
        const bool slots = page == StoragePage::Slots;
        const bool review = page == StoragePage::Create;
        MenuPageDesign design = {};
        design.Logo = !review;
        design.Rulers = page == StoragePage::Message ? MenuRulers::StorageMessage : MenuRulers::ProfileSlots;
        design.TextAnim = slots ? MenuTextAnim::TitleMenu : MenuTextAnim::None;
        if (review)
        {
            menu.Message = MenuLabel::Literal(NativeOption::Text(game::NameHash("FE_NAMEENTRY")));
            menu.Buttons.push_back({ "save", MenuLabel::GameString("$FE_PRESSXTOSAVE"), Selection(page, 0) });
            menu.Focus = "save";
            menu.Back = Selection(page, 1);
        }
        else
        {
            menu.Message = Message();
            const int choices = slots ? Slots : *count;
            const int current = choices > 0 ? std::clamp(*selected, 0, choices - 1) : -1;
            for (int index = 0; index < choices; ++index)
            {
                const auto number = std::to_string(index + 1);
                const auto id = (slots ? "slot-" : "option-") + number;
                auto caption = NativeOption::Text(game::NameHash("FE_MEMCARDOPTION" + number));
                menu.Buttons.push_back({ id, MenuLabel::Literal(std::move(caption)), Selection(page, index) });
                if (index == current)
                {
                    menu.Focus = id;
                }
            }
            if (slots)
            {
                menu.Back = Selection(page, Slots);
            }
            design.Prompts = Prompts(slots ? 1 : *prompt);
        }

        GetRuntime().GetEvents().Publish(menu);
        for (const auto& button : menu.Buttons)
        {
            if (button.ID == menu.Focus)
            {
                design.Focus = design.Rows.size();
            }
            design.Rows.push_back(button.Label);
        }
        return std::unique_ptr<PageScene>(new StorageScene(std::move(menu), design));
    }

    StorageScene::StorageScene(StorageMenuBuilding menu, const MenuPageDesign& design) :
        MenuPageScene(design, menu.Page == StoragePage::Slots ? 320.f : 300.f),
        pageKind(menu.Page),
        buttons(std::move(menu.Buttons)),
        back(std::move(menu.Back))
    {
        if (pageKind == StoragePage::Create)
        {
            Review(menu.Message);
            return;
        }
        auto& tree = GetNodes();
        const auto section = AddSection(Section::AboveRows);
        const bool slots = pageKind == StoragePage::Slots;
        const auto field = tree.Create(section, "message");
        tree.EditLayout(field).Height = scene::Length::Fit();
        tree.EditLayout(field).Minimum.Y = slots ? 134.f : 156.f;
        const auto message = AddCaption(field, menu.Message, Shaded, slots ? 263.f : 289.f);
        tree.EditLayout(message).Align.Y = 1.f;
    }

    void StorageScene::Review(const MenuLabel& name)
    {
        auto& tree = GetNodes();
        ShowControls(buttons.size() > 1);
        const auto section = AddSection(Section::AboveRows);
        tree.EditLayout(section).Margin.Top = HeadingPitch - SectionGap;
        for (const auto& label : { MenuLabel::GameString("$FE_CREATEBLACKPROFILE"), MenuLabel::GameString("$FE_OPERATORNAME"), name })
        {
            const auto text = AddCaption(section, label, RowTint, 290.f, true);
            tree.Edit<scene::Text>(text)->Size = 20.f;
            tree.EditLayout(text).Minimum.Y = HeadingPitch;
        }
        const auto panel = Box(tree, section, "name-field", { 290.f, 92.f });
        tree.EditLayout(panel).Margin = { 0.f, HeadingPitch - SectionGap, 0.f, HeadingPitch };
        tree.Add<scene::Fill>(panel, scene::Fill{ .Tint = ShadedFromARGB(0xFFFFFFFF) });
    }

    void StorageScene::Prepare(black::FrontEnd& frontEnd)
    {
        MenuPageScene::Prepare(frontEnd);
        if (pageKind != StoragePage::Create)
        {
            if (auto* state = black::FrontEndState::Get())
            {
                state->Film = 2;
                state->LoopFilm = 1;
            }
        }
    }

    bool StorageScene::Confirm(black::FrontEnd& frontEnd, std::size_t row)
    {
        return row < buttons.size() && Activate(frontEnd, buttons[row]);
    }

    bool StorageScene::GoBack(black::FrontEnd& frontEnd)
    {
        return Activate(frontEnd, back);
    }

    bool StorageScene::HandleInput(black::FrontEnd&, black::MenuInput, std::optional<std::size_t>)
    {
        return buttons.empty() && std::holds_alternative<std::monostate>(back);
    }
}
