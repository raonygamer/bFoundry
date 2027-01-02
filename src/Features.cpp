#include <foundry/Features.hpp>
#include <foundry/Runner.hpp>

#include <foundry/audio/VolumeMixer.hpp>
#include <foundry/black/Game.hpp>
#include <foundry/cinematics/FilmFrame.hpp>
#include <foundry/cinematics/IntroSkip.hpp>
#include <foundry/display/FieldOfView.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/i18n/GameText.hpp>
#include <foundry/i18n/Internationalization.hpp>
#include <foundry/input/desktop/DesktopKeys.hpp>
#include <foundry/interface/ControlSurface.hpp>
#include <foundry/interface/MenuTiming.hpp>
#include <foundry/interface/prompts/PromptWording.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/FrontEndUpdate.hpp>
#include <foundry/ui/options/GameOptions.hpp>
#include <foundry/ui/options/OptionCatalog.hpp>
#include <foundry/ui/options/SharedPages.hpp>

#include <foundry/host/Input.hpp>
#include <foundry/host/Presentation.hpp>

#include <cstdint>
#include <format>
#include <string>

namespace foundry
{
    namespace
    {
        /// Text identifier used by the game's PICTURE SETUP page.
        constexpr std::uint32_t PictureSetupText = 0xD1F0D39A;
        constexpr std::uint32_t SoundSetupText = 0xBA89DE5C; ///< Text identifier used by the game's SOUND SETUP page.
        /// AUDIO OUTPUT options in menu order, stored by their foundry::host::SpeakerMode values.
        constexpr std::array<foundry::host::SpeakerMode, 4> SpeakerChoices = { foundry::host::SpeakerMode::Automatic, foundry::host::SpeakerMode::Mono, foundry::host::SpeakerMode::Stereo, foundry::host::SpeakerMode::Surround };
        /// Settings section for TEXT controls.
        constexpr std::string_view TextSection = "text";
        constexpr std::string_view IconSection = "icons"; ///< Settings section for ICONS controls.

        /// Restore the two Sound Setup preferences before BLACK builds the sliders and applies their gains.
        ///
        /// @param hooks Hooks owned by this runtime.
        /// @param machine The title image to verify.
        /// @param settings Persistent Sound Setup preferences. An unset gain follows the profile.
        /// @note StartAutosaveSettings copies both live gains over the old options at 0x114E43 and
        ///       0x114E62 before comparing them. Volume changes alone never trigger a profile save.
        void RestoreVolumes(HookGroup& hooks, bjit::guest::Machine& machine, Settings& settings)
        {
            /// Front-end initialization reads the SFX gain, scales to percent and calls the sound engine at 0x11DF07.
            constexpr game::CodeSite Initialize = { 0x0011DED9, "F3 0F 10 88 5C 01 02 00 F3 0F 59 C8 F3 0F 2C D1 53" };
            /// Profile loading repeats the slider conversion before the call at 0x11D048.
            constexpr game::CodeSite Load = { 0x0011D01D, "F3 0F 10 88 5C 01 02 00 F3 0F 59 C8 F3 0F 2C D1 89 15 ? ? ? ? F3 0F 10 88 60 01 02 00" };
            constexpr std::array Sites = { Initialize, Load };
            if (!game::Present(game::CodeSearch(machine), "sound setup volume", Sites))
                return;
            for (const auto& site : Sites)
                hooks.HookInstruction(site.Address, [&settings](bjit::hook::InstructionContext&)
                {
                    auto* game = black::Game::Get();
                    if (!game)
                        return;
                    const auto sfx = settings.Integer("audio", "sfx_volume", -1, -1, 100);
                    const auto music = settings.Integer("audio", "music_volume", -1, -1, 100);
                    if (sfx >= 0)
                        game->SFXVolume = static_cast<float>(sfx) / 100.f;
                    if (music >= 0)
                        game->MusicVolume = static_cast<float>(music) / 100.f;
                });
        }

        /// Steps a scalable font percentage with wraparound at both ends.
        ///
        /// @param percent Current percentage.
        /// @param steps Signed number of increments.
        /// @param most Inclusive maximum percentage.
        /// @return New percentage on the ScalableFonts::PercentStep grid.
        std::int32_t StepPercent(std::int32_t percent, int steps, std::int32_t most)
        {
            const std::int32_t count = most / text::ScalableFonts::PercentStep + 1;
            return ((percent / text::ScalableFonts::PercentStep + steps % count + count) % count) * text::ScalableFonts::PercentStep;
        }

        /// Steps the reticle's size to the next one on the HUDPlacement::ReticlePercentStep grid.
        ///
        /// @param percent Current size, off the grid where the settings file was edited.
        /// @param direction Positive for larger, otherwise smaller.
        /// @return The next size, past the limits from either end.
        constexpr std::int32_t StepReticle(std::int32_t percent, int direction) noexcept
        {
            constexpr std::int32_t Step = interface::HUDPlacement::ReticlePercentStep;
            return direction > 0 ? (percent / Step + 1) * Step : (percent - 1) / Step * Step;
        }

        static_assert(StepReticle(100, -1) == 95 && StepReticle(30, -1) == 25 && StepReticle(25, 1) == 30 && StepReticle(62, 1) == 65 && StepReticle(62, -1) == 60);
    }

    Features::Features(bjit::guest::Machine& machine, foundry::host::Presentation* presenter, foundry::host::Sound* soundOutput, foundry::host::Input* input, ui::FrontEndUpdate& frontEnd, ui::FrameEnd& frameEnd, fixes::FilmUpdate& films, i18n::Internationalization& localization, const std::filesystem::path& settingsPath, const runner::package::Path& assets, ui::options::OptionCatalog& options, display::CanvasFilters* filters) :
        settings(settingsPath),
        texts(localization),
        language(localization.GetCatalog(), settings, &localization.GetGameLanguage()),
        presentation(presenter),
        sound(soundOutput),
        colourVision(presenter),
        frameCounter(presenter),
        atlas(assets),
        developerFont(text::NativeFont::Load(assets / "fonts" / "JetBrainsMono-Regular.ttf")),
        interface(machine, atlas, frameEnd),
        hooks(machine)
    {
        using interface::ColourVision;
        using interface::FrameCounter;
        using interface::HUDPlacement;
        using interface::MenuTiming;
        using ui::options::OptionCommand;
        using ui::options::OptionRow;
        cinematics::SetSkipIntros(settings.Flag("cinematics", "skip_intros", true));
        cinematics::SetFilmScale(static_cast<cinematics::FilmScale>(settings.Integer("cinematics", "fmv_scale", 0, 0, 1)));
        display::SetFieldOfView(static_cast<int>(settings.Integer("display", "fov", display::ConsoleFieldOfView, display::LeastFieldOfView, display::MostFieldOfView)));
        if (presenter)
        {
            display.emplace(*presenter, settings);
            frameEnd.Add("the output frame limit", [this]
            {
                display->UpdateFrameLimit();
            });
        }
        if (presenter && filters)
        {
            const auto glyph = filters->Load(assets / "shaders" / "Glyph.frag.spv");
            if (glyph)
            {
                fonts.emplace(machine, *presenter, *filters, glyph, settingsPath.parent_path() / "fonts");
                fonts->SetEnabled(settings.Flag(TextSection, "scalable_fonts", true));
                fonts->SetAAStrength(static_cast<std::int32_t>(settings.Integer(TextSection, "font_aa_strength", text::ScalableFonts::DefaultAAStrength, 0, text::ScalableFonts::MostAAStrength)));
                fonts->SetSharpness(static_cast<std::int32_t>(settings.Integer(TextSection, "font_sharpness_strength", text::ScalableFonts::DefaultSharpness, 0, text::ScalableFonts::MostSharpness)));
                fonts->SetGlyphSpacing(settings.Flag(TextSection, "font_glyph_spacing", true));
            }
            const auto icon = filters->Load(assets / "shaders" / "Icon.frag.spv");
            if (icon)
            {
                using interface::IconFiltering;
                icons.emplace(atlas, *filters, icon);
                icons->SetAAStrength(static_cast<std::int32_t>(settings.Integer(IconSection, "icon_aa_strength", IconFiltering::DefaultAAStrength, 0, IconFiltering::MostAAStrength)));
                icons->SetSharpness(static_cast<std::int32_t>(settings.Integer(IconSection, "icon_sharpness_strength", IconFiltering::DefaultSharpness, 0, IconFiltering::MostSharpness)));
                icons->SetEnabled(settings.Flag(IconSection, "smooth_icons", true));
            }
        }
        MenuTiming::SetAnimations(settings.Flag("interface", "menu_animations", true));
        MenuTiming::SetSpeed(static_cast<std::int32_t>(settings.Integer("interface", "animation_speed", MenuTiming::LeastSpeed, MenuTiming::LeastSpeed, MenuTiming::MostSpeed)));
        SetPauseUnfocused(settings.Flag("interface", "pause_unfocused", true));
        SetSpeakerMode(static_cast<foundry::host::SpeakerMode>(settings.Integer("audio", "audio_output", 0, 0, static_cast<std::int64_t>(foundry::host::SpeakerMode::Mono))));
        colourVision.SetMode(static_cast<std::int32_t>(settings.Integer("interface", "colour_blind", ColourVision::Off, ColourVision::Off, ColourVision::ModeCount - 1)));
        FrameCounter::SetShown(settings.Flag("interface", "fps_counter", false));
        FrameCounter::SetScale(static_cast<int>(settings.Integer("interface", "fps_scale", 100, FrameCounter::MinimumScale, FrameCounter::MaximumScale)));
        FrameCounter::SetDetailed(settings.Flag("interface", "frame_statistics", false));
        HUDPlacement::SetReticlePercent(static_cast<std::int32_t>(settings.Integer("interface", "reticle_size", HUDPlacement::MostReticlePercent, HUDPlacement::LeastReticlePercent, HUDPlacement::MostReticlePercent)));
        if (input)
        {
            controls.emplace(*input, settings);
            interface::ControlSurface::SetEnabled(settings.Flag("interface", "control_overlay", true));
        }
        settings.Save();
        const auto save = [this]
        {
            settings.Save();
        };
        texts.SetLanguageSetting(&language);
        namespace pages = ui::options::pages;
        const auto shared = [&options, &save](const pages::SharedPage& sharedPage)
        {
            auto page = options.Page(sharedPage.ID, std::string(sharedPage.Title), sharedPage.Order);
            page->Closed = save;
            return page;
        };
        for (const pages::SharedPage* under : { &pages::Monitor, &pages::Camera, &pages::Graphics })
        {
            options.Branch(pages::Display.ID, under->ID, std::string(under->Title), under->Order);
        }
        // Listed whether or not a mod has added a tab.
        options.Page(pages::ModSettings.ID, std::string(pages::ModSettings.Title), pages::ModSettings.Order)->Persistent = true;
        // Each row at the order Blackout Legacy gave it among the rows the features share.
        const auto general = shared(pages::General);
        general->Add(OptionRow::Custom("foundry-i18n/language", [this]
        {
            return language.Describe();
        }, [this](int direction)
        {
            language.Step(direction);
            return true;
        }, [this]
        {
            language.Step(1);
            return true;
        }),
                     71);
        if (cinematics::SkipIntros(films))
        {
            general->Add(OptionRow::Toggle("foundry-cinematics/skip_intros", &cinematics::SkipsIntros, [this](bool skipping)
            {
                cinematics::SetSkipIntros(skipping);
                settings.SetFlag("cinematics", "skip_intros", skipping);
            }),
                         68);
        }
        if (presentation)
        {
            const auto pausing = [this]
            {
                return pauseUnfocused;
            };
            general->Add(OptionRow::Toggle("foundry-interface/pause_on_focus_loss", pausing, [this](bool pause)
            {
                SetPauseUnfocused(pause);
                settings.SetFlag("interface", "pause_unfocused", pause);
            }),
                         70);
        }
        if (controls)
        {
            shared(pages::Interface)->Add(OptionRow::Toggle("foundry-interface/control_overlay", &interface::ControlSurface::IsEnabled, [this](bool enabled)
            {
                interface::ControlSurface::SetEnabled(enabled);
                settings.SetFlag("interface", "control_overlay", enabled);
            }),
                                          8);
        }
        if (interface.IsTimed())
        {
            const auto interfacePage = shared(pages::Interface);
            interfacePage->Add(OptionRow::Toggle("foundry-interface/menu_animations", &MenuTiming::HasAnimations, [this](bool playing)
            {
                MenuTiming::SetAnimations(playing);
                settings.SetFlag("interface", "menu_animations", playing);
            }),
                               1);
            auto speedRow = OptionRow::Range("foundry-interface/animation_speed", MenuTiming::LeastSpeed, MenuTiming::MostSpeed, 1, "X", &MenuTiming::GetSpeed, [this](std::int32_t speed)
            {
                MenuTiming::SetSpeed(speed);
                settings.SetInteger("interface", "animation_speed", MenuTiming::GetSpeed());
            });
            speedRow.SetAvailable(&MenuTiming::HasAnimations);
            interfacePage->Add(std::move(speedRow), 2);
        }
        if (interface.GetHUD().CanSizeReticle())
        {
            shared(pages::Interface)->Add(OptionRow::Custom("foundry-interface/reticle_size", []
            {
                return std::format("{:g}X", static_cast<float>(HUDPlacement::GetReticlePercent()) / static_cast<float>(HUDPlacement::MostReticlePercent));
            }, [this](int direction)
            {
                const std::int32_t size = HUDPlacement::GetReticlePercent();
                HUDPlacement::SetReticlePercent(StepReticle(size, direction));
                settings.SetInteger("interface", "reticle_size", HUDPlacement::GetReticlePercent());
                return HUDPlacement::GetReticlePercent() != size;
            }, nullptr),
                                          5);
        }
        if (fonts)
        {
            AddTextRows(options, shared(pages::Text));
        }
        if (icons)
        {
            AddIconRows(options, shared(pages::Icons));
        }
        const auto displayPage = shared(pages::Display);
        localization.GetGameText().Bind(PictureSetupText, "foundry-display/picture_setup");
        if (frameCounter.Install(frameEnd, interface.GetCanvas(), GetDeveloperFont()))
        {
            const auto setCounter = [this](bool shown)
            {
                FrameCounter::SetShown(shown);
                settings.SetFlag("interface", "fps_counter", shown);
            };
            displayPage->Add(OptionRow::Toggle("foundry-interface/fps_counter", &FrameCounter::IsShown, setCounter), 14);
            const auto interfacePage = shared(pages::Interface);
            interfacePage->Add(OptionRow::Custom("foundry-interface/fps_scale", []
            {
                return std::format("{:g}X", static_cast<float>(FrameCounter::GetScale()) / 100.f);
            }, [this](int direction)
            {
                const int size = FrameCounter::GetScale();
                constexpr int Step = 25;
                FrameCounter::SetScale(direction > 0 ? (size / Step + 1) * Step : (size - 1) / Step * Step);
                settings.SetInteger("interface", "fps_scale", FrameCounter::GetScale());
                return size != FrameCounter::GetScale();
            }, nullptr),
                               6);
            const auto setDetailed = [this](bool enabled)
            {
                FrameCounter::SetDetailed(enabled);
                settings.SetFlag("interface", "frame_statistics", enabled);
            };
            interfacePage->Add(OptionRow::Toggle("foundry-interface/frame_statistics", &FrameCounter::IsDetailed, setDetailed), 7);
            if (input)
            {
                frameEnd.Add("the frame counter shortcuts", [input, setCounter, setDetailed, save, held = false, detailsHeld = false]() mutable
                {
                    const bool down = input->IsKeyHeld(input::keys::F2);
                    if (down && !held)
                    {
                        setCounter(!FrameCounter::IsShown());
                        save();
                    }
                    held = down;
                    const bool details = input->IsKeyHeld(input::keys::F3);
                    if (details && !detailsHeld)
                    {
                        setDetailed(!FrameCounter::IsDetailed());
                        save();
                    }
                    detailsHeld = details;
                });
            }
        }
        if (cinematics::FitFilms(hooks))
        {
            displayPage->Add(OptionRow::Choice("foundry-cinematics/fmv_scale", { "foundry-cinematics/fill", "4:3" }, []
            {
                return static_cast<std::int32_t>(cinematics::GetFilmScale());
            }, [this](std::int32_t scale)
            {
                cinematics::SetFilmScale(static_cast<cinematics::FilmScale>(scale));
                settings.SetInteger("cinematics", "fmv_scale", scale);
            }),
                             15);
        }
        RestoreVolumes(hooks, machine, settings);
        ui::options::AddGameOptions(options);
        const auto soundPage = shared(pages::Sound);
        if (sound)
        {
            localization.GetGameText().Bind(SoundSetupText, "foundry-audio/sound_setup");
            if (audio::VolumeMixer::Install(hooks, machine, settings, *shared(pages::Mixer)))
            {
                options.Branch(pages::Sound.ID, pages::Mixer.ID, std::string(pages::Mixer.Title), pages::Mixer.Order);
            }
            soundPage->Add(OptionRow::Choice("foundry-audio/audio_output", { "foundry-i18n/automatic", "foundry-audio/mono", "foundry-audio/2_0_stereo", "foundry-audio/5_1_surround" }, [this]
            {
                return static_cast<std::int32_t>(std::ranges::find(SpeakerChoices, speakerMode) - SpeakerChoices.begin());
            }, [this](std::int32_t choice)
            {
                SetSpeakerMode(SpeakerChoices[static_cast<std::size_t>(choice) % SpeakerChoices.size()]);
                settings.SetInteger("audio", "audio_output", static_cast<std::int64_t>(speakerMode));
            }),
                           72);
        }
        if (presentation)
        {
            const auto mode = [this]
            {
                return static_cast<std::int32_t>(colourVision.GetMode());
            };
            displayPage->Add(OptionRow::Choice("foundry-interface/colour_blind_mode", ColourVision::GetNames(), mode, [this](std::int32_t chosen)
            {
                colourVision.SetMode(chosen);
                settings.SetInteger("interface", "colour_blind", colourVision.GetMode());
            }),
                             16);
        }
        if (display)
        {
            display->Add(*shared(pages::Monitor));
        }
        if (display::WidenView(hooks))
        {
            shared(pages::Camera)->Add(OptionRow::Range("foundry-display/field_of_view", display::LeastFieldOfView, display::MostFieldOfView, 5, "", &display::GetFieldOfView, [this](std::int32_t degrees)
            {
                display::SetFieldOfView(degrees);
                settings.SetInteger("display", "fov", display::GetFieldOfView());
            }),
                                       9);
            shared(pages::Camera)->Actions[static_cast<std::size_t>(OptionCommand::Defaults)] = { "foundry-display/defaults", {}, [this]
            {
                display::SetFieldOfView(display::ConsoleFieldOfView);
                settings.SetInteger("display", "fov", display::GetFieldOfView());
                return true;
            } };
        }
        if (controls)
        {
            controls->Install(hooks, frontEnd);
            inputMenus.emplace(*controls, settings);
            inputMenus->Add(options, localization.GetGameText());
            interface::PromptWording::Bind(localization.GetGameText(), controls->GetDevice(), controls->GetArtwork());
            interface.SetHUDHidden([this]
            {
                return controls->GetPorts().IsHUDHidden();
            });
            interface.SetInput(*controls, localization.GetCaptions());
            optionPrompts.emplace(*controls, interface.GetLegends(), settings);
            prompts.emplace(atlas, *controls, localization.GetCatalog());
            if (prompts->Bind(localization.GetGameText()))
            {
                frontEnd.Add("the pickups' prompts", [this](black::FrontEnd&)
                {
                    prompts->Update();
                });
            }
        }
    }

    Features::~Features()
    {
        texts.SetLanguageSetting(nullptr);
    }

    void Features::SetSpeakerMode(foundry::host::SpeakerMode mode)
    {
        speakerMode = mode;
        if (sound)
        {
            sound->SetSpeakerMode(mode);
        }
    }

    BackgroundActivity::BackgroundActivity(Features& owner) noexcept :
        features(owner)
    {
        if (++features.backgroundActivities == 1)
            features.ApplyFocusPolicy();
    }

    BackgroundActivity::~BackgroundActivity()
    {
        if (--features.backgroundActivities == 0)
            features.ApplyFocusPolicy();
    }

    void Features::ApplyFocusPolicy() const noexcept
    {
        if (presentation)
            presentation->SetPauseUnfocused(pauseUnfocused && !backgroundActivities);
    }

    void Features::SetPauseUnfocused(bool pausing)
    {
        pauseUnfocused = pausing;
        ApplyFocusPolicy();
    }

    void Features::AddTextRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page)
    {
        using ui::options::OptionRow;
        namespace pages = ui::options::pages;
        options.Branch(pages::Interface.ID, pages::Text.ID, std::string(pages::Text.Title), pages::Text.Order);
        text::ScalableFonts& scalableFonts = *fonts;
        const auto toggleScalable = [this, &scalableFonts]
        {
            if (!scalableFonts.IsAvailable())
            {
                return false;
            }
            scalableFonts.SetEnabled(!scalableFonts.IsEnabled());
            settings.SetFlag(TextSection, "scalable_fonts", scalableFonts.IsEnabled());
            return true;
        };
        page->Add(OptionRow::Custom("foundry-truetype/scalable_fonts", [&scalableFonts]
        {
            if (!scalableFonts.IsAvailable())
            {
                return std::string("foundry-i18n/not_supported");
            }
            return std::string(scalableFonts.IsEnabled() ? "ON" : "OFF");
        }, [toggleScalable](int)
        {
            return toggleScalable();
        }, toggleScalable),
                  0);
        const auto outlined = [&scalableFonts]
        {
            return scalableFonts.IsAvailable() && scalableFonts.IsEnabled();
        };
        const auto percentRow = [&](std::string label, std::int32_t (text::ScalableFonts::*read)() const noexcept, void (text::ScalableFonts::*write)(std::int32_t) noexcept, std::int32_t most, std::string_view key)
        {
            OptionRow row = OptionRow::Custom(std::move(label), [&scalableFonts, read]
            {
                return std::to_string((scalableFonts.*read)()) + "%";
            }, [this, &scalableFonts, read, write, most, key](int steps)
            {
                (scalableFonts.*write)(StepPercent((scalableFonts.*read)(), steps, most));
                settings.SetInteger(TextSection, key, (scalableFonts.*read)());
                return true;
            }, nullptr);
            row.SetAvailable(outlined);
            return row;
        };
        page->Add(percentRow("foundry-truetype/aa_strength", &text::ScalableFonts::GetAAStrength, &text::ScalableFonts::SetAAStrength, text::ScalableFonts::MostAAStrength, "font_aa_strength"), 1);
        page->Add(percentRow("foundry-truetype/sharpness_strength", &text::ScalableFonts::GetSharpness, &text::ScalableFonts::SetSharpness, text::ScalableFonts::MostSharpness, "font_sharpness_strength"), 2);
        OptionRow spacing = OptionRow::Toggle("foundry-truetype/glyph_spacing", [&scalableFonts]
        {
            return scalableFonts.HasGlyphSpacing();
        }, [this, &scalableFonts](bool on)
        {
            scalableFonts.SetGlyphSpacing(on);
            settings.SetFlag(TextSection, "font_glyph_spacing", on);
        });
        spacing.SetAvailable(outlined);
        page->Add(std::move(spacing), 3);
    }

    void Features::AddIconRows(ui::options::OptionCatalog& options, const std::shared_ptr<ui::options::OptionPage>& page)
    {
        using interface::IconFiltering;
        using ui::options::OptionRow;
        namespace pages = ui::options::pages;
        options.Branch(pages::Interface.ID, pages::Icons.ID, std::string(pages::Icons.Title), pages::Icons.Order);
        IconFiltering& iconFiltering = *icons;
        page->Add(OptionRow::Toggle("foundry-interface/smooth_icons", [&iconFiltering]
        {
            return iconFiltering.IsEnabled();
        }, [this, &iconFiltering](bool on)
        {
            iconFiltering.SetEnabled(on);
            settings.SetFlag(IconSection, "smooth_icons", on);
        }),
                  0);
        const auto filtered = [&iconFiltering]
        {
            return iconFiltering.IsEnabled();
        };
        const auto percentRow = [&](std::string label, std::int32_t (IconFiltering::*read)() const noexcept, void (IconFiltering::*write)(std::int32_t), std::int32_t most, std::string_view key)
        {
            OptionRow row = OptionRow::Custom(std::move(label), [&iconFiltering, read]
            {
                return std::to_string((iconFiltering.*read)()) + "%";
            }, [this, &iconFiltering, read, write, most, key](int steps)
            {
                (iconFiltering.*write)(StepPercent((iconFiltering.*read)(), steps, most));
                settings.SetInteger(IconSection, key, (iconFiltering.*read)());
                return true;
            }, nullptr);
            row.SetAvailable(filtered);
            return row;
        };
        page->Add(percentRow("foundry-truetype/aa_strength", &IconFiltering::GetAAStrength, &IconFiltering::SetAAStrength, IconFiltering::MostAAStrength, "icon_aa_strength"), 1);
        page->Add(percentRow("foundry-truetype/sharpness_strength", &IconFiltering::GetSharpness, &IconFiltering::SetSharpness, IconFiltering::MostSharpness, "icon_sharpness_strength"), 2);
    }
}
