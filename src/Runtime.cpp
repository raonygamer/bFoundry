#include <foundry/Runtime.hpp>

#include "ui/screens/LoadingScene.hpp"
#include "ui/screens/PressStartScene.hpp"

#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <bjit/Recompiler.hpp>

#include <memory>
#include <string>
#include <utility>

namespace foundry
{
    namespace
    {
        Runtime* s_Current = nullptr;
    }

    Runtime& runtime() noexcept
    {
        return *s_Current;
    }

    Runtime::Runtime(runner::Context& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest) :
        m_Symbols(*runner.Recompiler),
        m_Fixes(*runner.Recompiler, runner.Options.ConsoleTiming),
        m_FrontEnd(*runner.Recompiler),
        m_FrameEnd(*runner.Recompiler),
        m_Texts(*runner.Recompiler, runner.Disc, own),
        m_Features(*runner.Recompiler, runner.Presentation, runner.Sound, runner.Input, m_FrontEnd, m_FrameEnd, m_Fixes.films(), m_Texts, mods / "data" / manifest.ID / "settings.json", own / "assets", m_Options),
        m_Scenes(m_FrameEnd, &m_Features.interface().canvas(), runner.Presentation, runner.Input, m_Features.controls()),
        m_Pages(*runner.Recompiler, m_FrontEnd, m_FrameEnd, m_Scenes),
        m_Mods(runner, mods, std::move(manifest), m_Symbols),
        m_Gameplay(*runner.Recompiler, m_Mods),
        m_Imports(m_Mods, runner.Window)
    {
        // The runtime's own service, which outlives the mods; the table holds no reference.
        s_Current = this;
        if (runner.Options.TranslationRules)
        {
            m_Translation.emplace(*runner.Recompiler);
        }
        m_Features.interface().setMenusHidden([this]
        {
            return m_Scenes.hidesMenus();
        });
        if (input::Controls* const controls = m_Features.controls())
        {
            controls->menuPointer().setSuspended([this]
            {
                return m_Scenes.capturesInput();
            });
        }
        if (display::DisplaySettings* const display = m_Features.display())
        {
            display->setUIScaleChanged([this](float scale)
            {
                m_Scenes.setUIScale(scale);
            });
        }
        m_Pages.replace(std::string(ui::screens::LoadingScene::Movie), &ui::screens::LoadingScene::make);
        m_Pages.replace("PressStart", []
        {
            return std::make_unique<ui::screens::PressStartScene>();
        });
        const std::shared_ptr<ui::options::OptionPage> modsPage = m_Options.page(ui::options::pages::Mods.ID, std::string(ui::options::pages::Mods.Title), ui::options::pages::Mods.Order);
        modsPage->Persistent = true;
        m_Mods.services().publish(this, I18NService, std::shared_ptr<const void>(std::shared_ptr<void>(), static_cast<const I18N*>(&m_Texts)));
        m_Mods.start();
    }
}
