#include <blackout/Features.hpp>

#include <blackout/cinematics/FilmFrame.hpp>
#include <blackout/cinematics/IntroSkip.hpp>
#include <blackout/display/FieldOfView.hpp>
#include <blackout/i18n/GameText.hpp>
#include <blackout/i18n/Internationalization.hpp>
#include <blackout/interface/MenuTiming.hpp>
#include <blackout/interface/prompts/PromptWording.hpp>
#include <blackout/ui/FrontEndUpdate.hpp>
#include <blackout/ui/options/OptionCatalog.hpp>
#include <blackout/ui/options/OptionLayout.hpp>
#include <blackout/ui/options/SharedPages.hpp>

#include <brunner/Presentation.hpp>

#include <cstdint>
#include <string>

namespace blackout
{
    namespace
    {
        // The game's text of its PICTURE SETUP.
        constexpr std::uint32_t PictureSetupText = 0xD1F0D39A;
        constexpr std::uint32_t SoundSetupText = 0xBA89DE5C;
        // AUDIO OUTPUT's choices, in their order, and the modes they stand for, which the
        // settings keep by brunner::SpeakerMode's values.
        constexpr std::array<brunner::SpeakerMode, 4> SpeakerChoices = { brunner::SpeakerMode::Automatic, brunner::SpeakerMode::Mono, brunner::SpeakerMode::Stereo, brunner::SpeakerMode::Surround };
        // The pause menu's own sound and music volumes, by their index in its layout's
        // stock rows, which SOUND SETUP takes.
        constexpr std::array<std::size_t, 2> PauseVolumes = { 3, 4 };
        // The settings' sections of TEXT and ICONS.
        constexpr std::string_view TextSection = "text";
        constexpr std::string_view IconSection = "icons";

        // A percent stepped by ScalableFonts::PercentStep, wrapping around past either end.
        std::int32_t stepPercent(std::int32_t percent, int steps, std::int32_t most)
        {
            const std::int32_t count = most / text::ScalableFonts::PercentStep + 1;
            return ((percent / text::ScalableFonts::PercentStep + steps % count + count) % count) * text::ScalableFonts::PercentStep;
        }
    }

    Features::Features(bjit::Recompiler& recompiler, brunner::Presentation* presentation, brunner::Sound* sound, brunner::Input* input, const GSymbolTable& symbols, ui::FrontEndUpdate& frontEnd, fixes::FilmUpdate& films, i18n::Internationalization& texts, const std::filesystem::path& settings, const std::filesystem::path& assets, ui::options::OptionCatalog& options) :
        m_Settings(settings),
        m_Texts(texts),
        m_Language(texts.catalog(), m_Settings, &texts.gameLanguage()),
        m_Presentation(presentation),
        m_Sound(sound),
        m_ColourVision(presentation),
        m_FrameCounter(presentation),
        m_Atlas(assets),
        m_Interface(recompiler, symbols, m_Atlas),
        m_Hooks(recompiler)
    {
        using interface::ColourVision;
        using interface::FrameCounter;
        using interface::MenuTiming;
        using ui::options::OptionCommand;
        using ui::options::OptionRow;
        cinematics::setSkipIntros(m_Settings.flag("cinematics", "skip_intros", false));
        cinematics::setFilmScale(static_cast<cinematics::FilmScale>(m_Settings.integer("cinematics", "fmv_scale", 0, 0, 1)));
        display::setFieldOfView(static_cast<int>(m_Settings.integer("display", "fov", display::ConsoleFieldOfView, display::LeastFieldOfView, display::MostFieldOfView)));
        if (presentation)
        {
            m_Display.emplace(*presentation, m_Settings);
            m_Sampling.emplace(*presentation);
            m_Fonts.emplace(recompiler, symbols, *presentation, settings.parent_path() / "fonts");
            m_Fonts->setEnabled(m_Settings.flag(TextSection, "scalable_fonts", true));
            m_Fonts->setAAStrength(static_cast<std::int32_t>(m_Settings.integer(TextSection, "font_aa_strength", text::ScalableFonts::DefaultAAStrength, 0, text::ScalableFonts::MostAAStrength)));
            m_Fonts->setSharpness(static_cast<std::int32_t>(m_Settings.integer(TextSection, "font_sharpness_strength", text::ScalableFonts::DefaultSharpness, 0, text::ScalableFonts::MostSharpness)));
            m_Fonts->setGlyphSpacing(m_Settings.flag(TextSection, "font_glyph_spacing", true));
            using interface::IconFiltering;
            m_Icons.emplace(m_Atlas, *presentation);
            m_Icons->setAAStrength(static_cast<std::int32_t>(m_Settings.integer(IconSection, "icon_aa_strength", IconFiltering::DefaultAAStrength, 0, IconFiltering::MostAAStrength)));
            m_Icons->setSharpness(static_cast<std::int32_t>(m_Settings.integer(IconSection, "icon_sharpness_strength", IconFiltering::DefaultSharpness, 0, IconFiltering::MostSharpness)));
            m_Icons->setEnabled(m_Settings.flag(IconSection, "smooth_icons", true));
        }
        MenuTiming::setAnimations(m_Settings.flag("interface", "menu_animations", true));
        MenuTiming::setSpeed(static_cast<std::int32_t>(m_Settings.integer("interface", "animation_speed", MenuTiming::LeastSpeed, MenuTiming::LeastSpeed, MenuTiming::MostSpeed)));
        setPauseUnfocused(m_Settings.flag("interface", "pause_unfocused", true));
        setSpeakerMode(static_cast<brunner::SpeakerMode>(m_Settings.integer("audio", "audio_output", 0, 0, static_cast<std::int64_t>(brunner::SpeakerMode::Mono))));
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
        namespace pages = ui::options::pages;
        const auto shared = [&options, &save](const pages::SharedPage& shared)
        {
            auto page = options.page(shared.ID, std::string(shared.Title), shared.Order);
            page->Closed = save;
            return page;
        };
        for (const pages::SharedPage* under : { &pages::Monitor, &pages::Camera, &pages::Graphics })
        {
            options.branch(pages::Display.ID, under->ID, std::string(under->Title), under->Order);
        }
        // Listed whether or not a mod has added a tab.
        options.page(pages::ModSettings.ID, std::string(pages::ModSettings.Title), pages::ModSettings.Order)->Persistent = true;
        // Each row at the order Blackout Legacy gave it among the rows the features share.
        const auto general = shared(pages::General);
        general->add(OptionRow::custom("blackout-i18n/language", [this]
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
        }),
                     71);
        if (cinematics::skipIntros(films))
        {
            general->add(OptionRow::toggle("blackout-cinematics/skip_intros", &cinematics::skipsIntros, [this](bool skipping)
            {
                cinematics::setSkipIntros(skipping);
                m_Settings.setFlag("cinematics", "skip_intros", skipping);
            }),
                         68);
        }
        if (m_Presentation)
        {
            const auto pausing = [this]
            {
                return m_PauseUnfocused;
            };
            general->add(OptionRow::toggle("blackout-interface/pause_on_focus_loss", pausing, [this](bool pausing)
            {
                setPauseUnfocused(pausing);
                m_Settings.setFlag("interface", "pause_unfocused", pausing);
            }),
                         70);
        }
        if (m_Interface.timed())
        {
            const auto interfacePage = shared(pages::Interface);
            interfacePage->add(OptionRow::toggle("blackout-interface/menu_animations", &MenuTiming::animations, [this](bool playing)
            {
                MenuTiming::setAnimations(playing);
                m_Settings.setFlag("interface", "menu_animations", playing);
            }),
                               1);
            interfacePage->add(OptionRow::range("blackout-interface/animation_speed", MenuTiming::LeastSpeed, MenuTiming::MostSpeed, 1, "X", &MenuTiming::speed, [this](std::int32_t speed)
            {
                MenuTiming::setSpeed(speed);
                m_Settings.setInteger("interface", "animation_speed", MenuTiming::speed());
            }),
                               2);
        }
        if (m_Fonts)
        {
            addTextRows(options, shared(pages::Text));
        }
        if (m_Icons)
        {
            addIconRows(options, shared(pages::Icons));
        }
        // The title menu's own PICTURE SETUP shows it; the pause menu has none, and lists it.
        const auto displayPage = shared(pages::Display);
        displayPage->Menus = ui::options::OptionMenus::Pause;
        texts.gameText().bind(PictureSetupText, "blackout-display/picture_setup");
        if (m_FrameCounter.install(m_Hooks, symbols))
        {
            displayPage->add(OptionRow::toggle("blackout-interface/fps_counter", &FrameCounter::shown, [this](bool shown)
            {
                FrameCounter::setShown(shown);
                m_Settings.setFlag("interface", "fps_counter", shown);
            }),
                             14);
        }
        if (cinematics::fitFilms(m_Hooks))
        {
            displayPage->add(OptionRow::choice("blackout-cinematics/fmv_scale", { "blackout-cinematics/fill", "4:3" }, []
            {
                return static_cast<std::int32_t>(cinematics::filmScale());
            }, [this](std::int32_t scale)
            {
                cinematics::setFilmScale(static_cast<cinematics::FilmScale>(scale));
                m_Settings.setInteger("cinematics", "fmv_scale", scale);
            }),
                             15);
        }
        if (m_Sound)
        {
            // The title menu's own SOUND SETUP shows it after its rows; the pause menu lists
            // it, with the volumes from its own page.
            const auto sound = shared(pages::Sound);
            sound->Menus = ui::options::OptionMenus::Pause;
            sound->StockFrom = &ui::options::OptionLayout::Pause;
            sound->StockRows.assign(PauseVolumes.begin(), PauseVolumes.end());
            texts.gameText().bind(SoundSetupText, "blackout-audio/sound_setup");
            sound->add(OptionRow::choice("blackout-audio/audio_output", { "blackout-i18n/automatic", "blackout-audio/mono", "blackout-audio/2_0_stereo", "blackout-audio/5_1_surround" }, [this]
            {
                return static_cast<std::int32_t>(std::ranges::find(SpeakerChoices, m_SpeakerMode) - SpeakerChoices.begin());
            }, [this](std::int32_t choice)
            {
                setSpeakerMode(SpeakerChoices[static_cast<std::size_t>(choice) % SpeakerChoices.size()]);
                m_Settings.setInteger("audio", "audio_output", static_cast<std::int64_t>(m_SpeakerMode));
            }),
                       72);
        }
        if (m_Presentation)
        {
            const auto mode = [this]
            {
                return static_cast<std::int32_t>(m_ColourVision.mode());
            };
            displayPage->add(OptionRow::choice("blackout-interface/colour_blind_mode", ColourVision::names(), mode, [this](std::int32_t mode)
            {
                m_ColourVision.setMode(mode);
                m_Settings.setInteger("interface", "colour_blind", m_ColourVision.mode());
            }),
                             16);
        }
        if (m_Display)
        {
            m_Display->add(*shared(pages::Monitor));
        }
        if (display::widenView(m_Hooks))
        {
            shared(pages::Camera)->add(OptionRow::range("blackout-display/field_of_view", display::LeastFieldOfView, display::MostFieldOfView, 5, "", &display::fieldOfView, [this](std::int32_t degrees)
            {
                display::setFieldOfView(degrees);
                m_Settings.setInteger("display", "fov", display::fieldOfView());
            }),
                                       9);
            shared(pages::Camera)->Actions[static_cast<std::size_t>(OptionCommand::Defaults)] = { "blackout-display/defaults", {}, [this]
            {
                display::setFieldOfView(display::ConsoleFieldOfView);
                m_Settings.setInteger("display", "fov", display::fieldOfView());
                return true;
            } };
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
            m_OptionPrompts.emplace(*m_Controls, m_Interface.legends(), m_Settings);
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

    void Features::setSpeakerMode(brunner::SpeakerMode mode)
    {
        m_SpeakerMode = mode;
        if (m_Sound)
        {
            m_Sound->setSpeakerMode(mode);
        }
    }

    void Features::setPauseUnfocused(bool pausing)
    {
        m_PauseUnfocused = pausing;
        if (m_Presentation)
        {
            m_Presentation->setPauseUnfocused(pausing);
        }
    }

    void Features::addTextRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page)
    {
        using ui::options::OptionRow;
        namespace pages = ui::options::pages;
        options.branch(pages::Interface.ID, pages::Text.ID, std::string(pages::Text.Title), pages::Text.Order);
        text::ScalableFonts& fonts = *m_Fonts;
        const auto toggleScalable = [this, &fonts]
        {
            if (!fonts.available())
            {
                return false;
            }
            fonts.setEnabled(!fonts.enabled());
            m_Settings.setFlag(TextSection, "scalable_fonts", fonts.enabled());
            return true;
        };
        page->add(OptionRow::custom("blackout-truetype/scalable_fonts", [&fonts]
        {
            return std::string(!fonts.available() ? "blackout-i18n/not_supported" : fonts.enabled() ? "ON"
                                                                                                    : "OFF");
        }, [toggleScalable](int)
        {
            return toggleScalable();
        }, toggleScalable),
                  0);
        const auto outlined = [&fonts]
        {
            return fonts.available() && fonts.enabled();
        };
        const auto percentRow = [&](std::string label, std::int32_t (text::ScalableFonts::*read)() const noexcept, void (text::ScalableFonts::*write)(std::int32_t) noexcept, std::int32_t most, std::string_view key)
        {
            OptionRow row = OptionRow::custom(std::move(label), [&fonts, read]
            {
                return std::to_string((fonts.*read)()) + "%";
            }, [this, &fonts, read, write, most, key](int steps)
            {
                (fonts.*write)(stepPercent((fonts.*read)(), steps, most));
                m_Settings.setInteger(TextSection, key, (fonts.*read)());
                return true;
            }, nullptr);
            row.setAvailable(outlined);
            return row;
        };
        page->add(percentRow("blackout-truetype/aa_strength", &text::ScalableFonts::aaStrength, &text::ScalableFonts::setAAStrength, text::ScalableFonts::MostAAStrength, "font_aa_strength"), 1);
        page->add(percentRow("blackout-truetype/sharpness_strength", &text::ScalableFonts::sharpness, &text::ScalableFonts::setSharpness, text::ScalableFonts::MostSharpness, "font_sharpness_strength"), 2);
        OptionRow spacing = OptionRow::toggle("blackout-truetype/glyph_spacing", [&fonts]
        {
            return fonts.glyphSpacing();
        }, [this, &fonts](bool on)
        {
            fonts.setGlyphSpacing(on);
            m_Settings.setFlag(TextSection, "font_glyph_spacing", on);
        });
        spacing.setAvailable(outlined);
        page->add(std::move(spacing), 3);
    }

    void Features::addIconRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page)
    {
        using interface::IconFiltering;
        using ui::options::OptionRow;
        namespace pages = ui::options::pages;
        options.branch(pages::Interface.ID, pages::Icons.ID, std::string(pages::Icons.Title), pages::Icons.Order);
        IconFiltering& icons = *m_Icons;
        page->add(OptionRow::toggle("blackout-interface/smooth_icons", [&icons]
        {
            return icons.enabled();
        }, [this, &icons](bool on)
        {
            icons.setEnabled(on);
            m_Settings.setFlag(IconSection, "smooth_icons", on);
        }),
                  0);
        const auto filtered = [&icons]
        {
            return icons.enabled();
        };
        const auto percentRow = [&](std::string label, std::int32_t (IconFiltering::*read)() const noexcept, void (IconFiltering::*write)(std::int32_t), std::int32_t most, std::string_view key)
        {
            OptionRow row = OptionRow::custom(std::move(label), [&icons, read]
            {
                return std::to_string((icons.*read)()) + "%";
            }, [this, &icons, read, write, most, key](int steps)
            {
                (icons.*write)(stepPercent((icons.*read)(), steps, most));
                m_Settings.setInteger(IconSection, key, (icons.*read)());
                return true;
            }, nullptr);
            row.setAvailable(filtered);
            return row;
        };
        page->add(percentRow("blackout-truetype/aa_strength", &IconFiltering::aaStrength, &IconFiltering::setAAStrength, IconFiltering::MostAAStrength, "icon_aa_strength"), 1);
        page->add(percentRow("blackout-truetype/sharpness_strength", &IconFiltering::sharpness, &IconFiltering::setSharpness, IconFiltering::MostSharpness, "icon_sharpness_strength"), 2);
    }
}
