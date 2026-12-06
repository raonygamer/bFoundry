#include <blackout/Runtime.hpp>

#include <blackout/symbols/GameSymbols.hpp>

#include <bjit/Recompiler.hpp>

#include <utility>

namespace blackout
{
    namespace
    {
        Runtime* s_Current = nullptr;
    }

    Runtime& runtime() noexcept
    {
        return *s_Current;
    }

    Runtime::Runtime(brunner::RunnerContext& runner, const std::filesystem::path& mods, const std::filesystem::path& own, mods::Manifest manifest) :
        m_Fixes(*runner.Recompiler, symbols::nameGame(*runner.Recompiler, m_OwnSymbols), runner.Options.ConsoleTiming),
        m_FrontEnd(*runner.Recompiler),
        m_Texts(*runner.Recompiler, m_Symbols, runner.Disc, own),
        m_Features(*runner.Recompiler, runner.Presentation, runner.Sound, runner.Input, m_Symbols, m_FrontEnd, m_Texts, mods / "data" / manifest.ID / "settings.json", own / "assets", m_Options),
        m_OptionsMenu(m_Symbols, m_FrontEnd, m_Texts, m_Options, m_Features.interface().selector()),
        m_TitleMenu(*runner.Recompiler, m_Symbols, m_FrontEnd, runner.Presentation),
        m_Mods(runner, mods, std::move(manifest), m_Symbols)
    {
        // The runtime's own service, which outlives the mods; the table holds no reference.
        s_Current = this;
        m_OptionsMenu.setFooterControls(m_Features.optionPrompts());
        m_Mods.services().publish(this, I18NService, std::shared_ptr<const void>(std::shared_ptr<void>(), static_cast<const I18N*>(&m_Texts)));
        m_Mods.start();
    }
}
