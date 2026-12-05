#include <blackout/Features.hpp>

#include <blackout/cinematics/IntroSkip.hpp>
#include <blackout/display/FieldOfView.hpp>
#include <blackout/i18n/Internationalization.hpp>
#include <blackout/interface/MenuTiming.hpp>
#include <blackout/interface/prompts/PromptWording.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>

#include <brunner/Presentation.hpp>

#include <limits>

namespace blackout
{
    Features::Features(bjit::Recompiler& recompiler, brunner::Presentation* presentation, brunner::Input* input, const GSymbolTable& symbols, ui::FrontEndUpdate& frontEnd, i18n::Internationalization& texts, const std::filesystem::path& settings, const std::filesystem::path& assets, ui::options::OptionCatalog& options) :
        m_Settings(settings),
        m_Texts(texts),
        m_Language(texts.catalog(), m_Settings, &texts.gameLanguage()),
        m_Presentation(presentation),
        m_ColourVision(presentation),
        m_FrameCounter(presentation),
        m_Atlas(assets),
        m_Interface(recompiler, symbols, m_Atlas),
        m_Hooks(recompiler)
    {
        using interface::ColourVision;
        using interface::FrameCounter;
        using interface::MenuTiming;
        using ui::options::OptionPage;
        using ui::options::OptionRow;
        cinematics::setSkipIntros(m_Settings.flag("cinematics", "skip_intros", false));
        display::setFieldOfView(static_cast<int>(m_Settings.integer("display", "fov", display::ConsoleFieldOfView, display::LeastFieldOfView, display::MostFieldOfView)));
        if (presentation)
        {
            using display::RenderResolution;
            m_RenderResolution.emplace(*presentation);
            m_RenderResolution->setPercent(static_cast<std::int32_t>(m_Settings.integer("display", "render_percent", RenderResolution::DefaultPercent, RenderResolution::LeastPercent, RenderResolution::MostPercent)));
        }
        MenuTiming::setAnimations(m_Settings.flag("interface", "menu_animations", true));
        MenuTiming::setSpeed(static_cast<std::int32_t>(m_Settings.integer("interface", "animation_speed", MenuTiming::LeastSpeed, MenuTiming::LeastSpeed, MenuTiming::MostSpeed)));
        setPauseUnfocused(m_Settings.flag("interface", "pause_unfocused", true));
        m_ColourVision.setMode(static_cast<std::int32_t>(m_Settings.integer("interface", "colour_blind", ColourVision::Off, ColourVision::Off, ColourVision::ModeCount - 1)));
        FrameCounter::setShown(m_Settings.flag("interface", "fps_counter", false));
        if (input)
        {
            m_Controls.emplace(*input, m_Settings, symbols);
        }
        m_Settings.save();
        const auto save = [this]
        {
            m_Settings.save();
        };
        m_Texts.setLanguageSetting(&m_Language);
        OptionPage general;
        general.Title = "blackout-i18n/general";
        general.Closed = save;
        // First, as the language is.
        general.Order = std::numeric_limits<std::int32_t>::min();
        general.Rows.push_back(OptionRow::custom("blackout-i18n/language", [this]
        {
            return m_Language.describe();
        }, [this](int direction)
        {
            m_Language.step(direction);
            return true;
        }, [this]
        {
            m_Language.step(1);
            return true;
        }));
        if (cinematics::skipIntros(m_Hooks))
        {
            general.Rows.push_back(OptionRow::toggle("blackout-cinematics/skip_intros", &cinematics::skipsIntros, [this](bool skipping)
            {
                cinematics::setSkipIntros(skipping);
                m_Settings.setFlag("cinematics", "skip_intros", skipping);
            }));
        }
        options.add(std::move(general));
        OptionPage interfacePage;
        interfacePage.Title = "INTERFACE";
        interfacePage.Closed = save;
        if (m_Interface.timed())
        {
            interfacePage.Rows.push_back(OptionRow::toggle("blackout-interface/menu_animations", &MenuTiming::animations, [this](bool playing)
            {
                MenuTiming::setAnimations(playing);
                m_Settings.setFlag("interface", "menu_animations", playing);
            }));
            interfacePage.Rows.push_back(OptionRow::range("blackout-interface/animation_speed", MenuTiming::LeastSpeed, MenuTiming::MostSpeed, 1, "X", &MenuTiming::speed, [this](std::int32_t speed)
            {
                MenuTiming::setSpeed(speed);
                m_Settings.setInteger("interface", "animation_speed", MenuTiming::speed());
            }));
        }
        if (m_Presentation)
        {
            const auto pausing = [this]
            {
                return m_PauseUnfocused;
            };
            interfacePage.Rows.push_back(OptionRow::toggle("blackout-interface/pause_on_focus_loss", pausing, [this](bool pausing)
            {
                setPauseUnfocused(pausing);
                m_Settings.setFlag("interface", "pause_unfocused", pausing);
            }));
            const auto mode = [this]
            {
                return static_cast<std::int32_t>(m_ColourVision.mode());
            };
            interfacePage.Rows.push_back(OptionRow::choice("blackout-interface/colour_blind_mode", ColourVision::names(), mode, [this](std::int32_t mode)
            {
                m_ColourVision.setMode(mode);
                m_Settings.setInteger("interface", "colour_blind", m_ColourVision.mode());
            }));
        }
        if (m_FrameCounter.install(m_Hooks, symbols))
        {
            interfacePage.Rows.push_back(OptionRow::toggle("blackout-interface/fps_counter", &FrameCounter::shown, [this](bool shown)
            {
                FrameCounter::setShown(shown);
                m_Settings.setFlag("interface", "fps_counter", shown);
            }));
        }
        if (!interfacePage.Rows.empty())
        {
            options.add(std::move(interfacePage));
        }
        OptionPage displayPage;
        displayPage.Title = "blackout-display/display";
        displayPage.Closed = save;
        if (m_RenderResolution)
        {
            displayPage.Rows.push_back(OptionRow::custom("blackout-display/render_resolution", [this]
            {
                return m_RenderResolution->label();
            }, [this](int steps)
            {
                m_RenderResolution->step(steps);
                m_Settings.setInteger("display", "render_percent", m_RenderResolution->percent());
                return true;
            }, []
            {
                return false;
            }));
        }
        if (display::widenView(m_Hooks))
        {
            displayPage.Rows.push_back(OptionRow::range("blackout-display/field_of_view", display::LeastFieldOfView, display::MostFieldOfView, 5, "", &display::fieldOfView, [this](std::int32_t degrees)
            {
                display::setFieldOfView(degrees);
                m_Settings.setInteger("display", "fov", display::fieldOfView());
            }));
        }
        if (!displayPage.Rows.empty())
        {
            options.add(std::move(displayPage));
        }
        if (m_Controls)
        {
            m_Controls->install(m_Hooks, frontEnd);
            m_InputMenus.emplace(*m_Controls, m_Settings);
            m_InputMenus->add(options, texts.gameText());
            interface::PromptWording::bind(texts.gameText(), m_Controls->device(), m_Controls->artwork());
            m_Interface.setHUDHidden([this]
            {
                return m_Controls->ports().hudHidden();
            });
            m_Interface.setInput(*m_Controls, texts.captions());
            m_Prompts.emplace(m_Atlas, *m_Controls, texts.catalog());
            if (m_Prompts->bind(texts.gameText()))
            {
                frontEnd.add("the pickups' prompts", [this](fixes::layout::FrontEnd&)
                {
                    m_Prompts->update();
                });
            }
        }
    }

    Features::~Features()
    {
        m_Texts.setLanguageSetting(nullptr);
    }

    void Features::setPauseUnfocused(bool pausing)
    {
        m_PauseUnfocused = pausing;
        if (m_Presentation)
        {
            m_Presentation->setPauseUnfocused(pausing);
        }
    }
}
