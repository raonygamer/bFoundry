#include "ConfirmScene.hpp"

#include <foundry/Logger.hpp>
#include <foundry/fixes/FrontEndLayout.hpp>

#include <utility>

namespace foundry::ui::screens
{
    namespace
    {
        using fixes::layout::FrontEnd;
        using scene::ButtonPromptBlueprint;

        constexpr std::size_t YesRow = 0;
        constexpr std::size_t NoRow = 1;
        // As the movie has it: the logo at twice the title menu's, its rows further apart,
        // brought in by Main alone, with no TextAnim, and Core's Ruler_Line1 on the left.
        constexpr float LogoScale = 1.5f;
        constexpr float RowPitch = 30.f;

        MenuPageDesign design(const Confirmation& confirmation)
        {
            return {
                .Logo = true,
                .LogoScale = LogoScale,
                .Title = confirmation.Title,
                .Body = confirmation.Body,
                .Rows = { MenuLabel::gameString("$FE_YES"), MenuLabel::gameString("$FE_NO") },
                .Focus = NoRow,
                .RowPitch = RowPitch,
                .TextAnim = false,
                .LeftRuler = scene::RulerType::PlainBar,
                .Prompts = {
                    { ButtonPromptBlueprint::select({}), MenuLabel::gameString("$FE_SELECT") },
                    { ButtonPromptBlueprint::confirm({}), MenuLabel::gameString("$FE_CONFIRM") },
                    { ButtonPromptBlueprint::back({}), MenuLabel::gameString("$FE_BACK") },
                },
            };
        }
    }

    std::unique_ptr<PageScene> ConfirmScene::make(Confirmations& confirmations)
    {
        std::optional<Confirmation> asked = confirmations.take();
        if (!asked)
        {
            return nullptr;
        }
        return std::make_unique<ConfirmScene>(std::move(*asked));
    }

    ConfirmScene::ConfirmScene(Confirmation confirmation) :
        MenuPageScene(design(confirmation)),
        m_Confirmation(std::move(confirmation))
    {
    }

    bool ConfirmScene::confirm(FrontEnd& frontEnd, std::size_t row)
    {
        if (row == YesRow)
        {
            Logger::info("ui: confirm: yes");
            return m_Confirmation.Yes && m_Confirmation.Yes(frontEnd);
        }
        return goBack(frontEnd);
    }

    bool ConfirmScene::goBack(FrontEnd& frontEnd)
    {
        Logger::info("ui: confirm: no -> {}", m_Confirmation.Return);
        return frontEnd.open(m_Confirmation.Return);
    }
}
