#include "SetupValues.hpp"
#include "../animation/MenuAnimation.hpp"
#include "../animation/PreviewStage.hpp"
#include "../animation/SelectorLayout.hpp"
#include "OptionScenes.hpp"
#include "SharedCategories.hpp"
#include "preview/Preview.hpp"
#include <algorithm>
#include <blackout/MenuNavigation.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/SetupOptions.hpp>
#include <optional>
#include <string>

namespace ui
{
    using namespace blackout::movie;
    const blackout::ModAPI* SetupValues::s_API{};
    SetupValues SetupValues::s_Audio, SetupValues::s_Picture(true);

    bool SetupValues::publish(const blackout::ModAPI& api)
    {
        s_API = &api;
        static constexpr blackout::MenuPage s_AudioPage{ [](const blackout::MenuScript& s)
        {
            return s_Audio.tick(s);
        }, nullptr };
        static constexpr blackout::MenuPage s_PicturePage{ [](const blackout::MenuScript& s)
        {
            return s_Picture.tick(s);
        }, nullptr };
        return api.publishService("menu.page.2.soundsetupxbox", &s_AudioPage) && api.publishService("menu.page.2.picturesetupxbox", &s_PicturePage);
    }

    bool SetupValues::tick(const blackout::MenuScript& script)
    {
        if (script.Leaving || script.RequestedPage)
        {
            // the window stays for a page opened from here, which asks for it in turn, and closes for the rest
            if (m_Picture && !OptionScenes::active())
                PreviewStage::instance().close();
            m_Initialized = false;
            return false;
        }
        if (m_Picture)
        {
            const auto* display = OptionScenes::displayScreen();
            PreviewStage::instance().request(display && OptionScenes::previewAllowed(display));
        }
        std::optional<blackout::ServiceRef<blackout::OptionScreen>> audio;
        const blackout::OptionScreen* screen{};
        if (m_Picture)
        {
            blackout::ServiceRef<blackout::SetupCategory> category(*s_API, blackout::PictureSetupCategory);
            if (category)
                screen = SharedCategories::open(category->Screen, !m_Initialized);
        }
        else
        {
            auto& lease = audio.emplace(*s_API, blackout::SoundSetupOptions);
            if (lease)
                screen = &*lease;
        }
        const auto count = screen ? screen->Count : 0;
        if (m_Initialized && m_Holder && count != m_Rows.size())
        {
            if (auto request = *retail::MenuRequest::Current)
                return request->open(m_Picture ? "PictureSetupXbox" : "SoundSetupXbox");
        }
        if (!count)
            return false;
        m_Initialized = true;
        const bool changed = draw(script, *screen);
        if (m_Picture && m_Holder)
        {
            blackout::ServiceRef<blackout::SetupCategory> category(*s_API, blackout::PictureSetupCategory);
            if (category && category->Screen)
            {
                blackout::ServiceRef<blackout::OptionActions> actions(*s_API, blackout::OptionActions::serviceName(category->Screen).c_str());
                // the window beside the page offers its next view, as on the pages under it
                const bool previewing = PreviewStage::instance().requested();
                if (actions || previewing)
                {
                    const auto result = m_Footer.tick(*s_API, script, actions ? &*actions : nullptr, false, previewing);
                    if (result == OptionFooter::Result::NextView)
                        preview::Preview::advance();
                    if (result == OptionFooter::Result::Invoked || result == OptionFooter::Result::NextView)
                        return true;
                }
            }
        }
        return changed;
    }

    bool SetupValues::bind(const blackout::MenuScript& script, Clip holder, unsigned focus, std::size_t count)
    {
        constexpr const char* soundControls[][2] = { { "SFXVolume_Text", "Sound_Volume" }, { "MusicVolume_Text", "Music_Volume" }, { "SoundtrackButton", nullptr }, { "PlayModeButton", nullptr } };
        constexpr const char* pictureControls[][2] = { { "Gamma_Text", "Gamma_Level" } };
        const auto controls = m_Picture ? pictureControls : soundControls;
        const auto nativeCount = m_Picture ? std::size(pictureControls) : std::size(soundControls);
        const auto firstClip = script.member(holder.address(), controls[0][0]);
        auto first = focus;
        for (unsigned i = 0; i < 4 && first && script.member(first, "movieClip") != firstClip; ++i)
            first = script.member(first, "buttonDown");
        if (!first || !firstClip || script.member(first, "movieClip") != firstClip)
            return false;
        auto button = first;
        // the picture setup's brightness is on MONITOR, so its controls only lend the rows their look
        for (unsigned i = 0; i < nativeCount && !m_Picture; ++i)
        {
            Clip label(script.member(holder.address(), controls[i][0]));
            if (!label || script.member(button, "movieClip") != label.address())
                return false;
            m_Buttons.push_back(button);
            m_Origins.push_back(label->Transform.Y);
            for (const auto* name : controls[i])
                if (name)
                {
                    Clip part(script.member(holder.address(), name));
                    if (!part)
                        return false;
                    m_Parts.push_back({ part, part->Transform.Y, i });
                }
            button = script.member(button, "buttonDown");
        }
        float firstAdded{};
        if (m_Picture)
        {
            for (const auto* name : controls[0])
                if (Clip part{ script.member(holder.address(), name) })
                    m_Hidden.push_back(part);
            if (auto calibration = childAtDepth(holder, 105))
                m_Hidden.push_back(calibration);
            Clip legend(script.member(script.member(script.Root, "Main"), "SelectPrompt"));
            if (m_Hidden.size() < 2 || !legend)
                return false;
            m_Template = m_Hidden.front();
            m_Pitch = 26.f;
            firstAdded = m_Template->Transform.Y;
            m_Available = legend->Transform.Y - holder->Transform.Y - firstAdded - m_Pitch;
        }
        else
        {
            m_Template = m_Parts.front().Handle;
            m_Pitch = m_Origins.back() - m_Origins[m_Origins.size() - 2];
            m_Available = m_Origins.back() - m_Origins.front();
            firstAdded = m_Origins.back() + m_Pitch;
        }
        if (m_Available < 0 || m_Pitch <= 0 || (button != first && !(m_Picture && !button)))
            return false;
        const auto source = std::string("_level4.Main.TextAnim.") + controls[0][0];
        auto copy = [&](const std::string& name, std::size_t depth)
        {
            Clip clip(script.member(holder.address(), name.c_str()));
            if (!clip)
                clip = Clip(script.duplicateClip(holder.address(), source.c_str(), name.c_str(), std::to_string(depth).c_str()));
            if (blackout::movie::character(clip))
                clip->Data->Flags &= ~PlayingFlag;
            return clip;
        };
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto suffix = std::to_string(i);
            Row row{ copy("BO_SetupRow" + suffix, 256 + i * 2), copy("BO_SetupValue" + suffix, 257 + i * 2) };
            if (!row.Label || !row.Value)
                return false;
            row.Caption = script.bindText(row.Label.address(), nullptr, ("$BO_SETUP_ROW" + suffix).c_str());
            row.Setting = script.bindText(row.Value.address(), nullptr, ("$BO_SETUP_VALUE" + suffix).c_str());
            if (!row.Caption || !row.Setting)
                return false;
            m_Rows.push_back(row);
            m_Origins.push_back(firstAdded + i * m_Pitch);
        }
        script.runActions();
        for (const auto& row : m_Rows)
            if (!script.makeButton(row.Label.address(), first))
                return false;
        for (const auto& row : m_Rows)
        {
            if (!m_Buttons.empty())
                script.link(m_Buttons.back(), row.Label.address());
            m_Buttons.push_back(row.Label.address());
        }
        if (m_Buttons.empty())
            return false;
        script.link(m_Buttons.back(), m_Buttons.front());
        if (m_Picture)
            script.setFocus(m_Buttons.front());
        const auto metrics = OptionScenes::fontMetrics();
        m_Font = metrics ? metrics->current(script.CPU) : 0;
        m_Scale = m_Template->Transform.A;
        m_Selector = Clip(script.member(script.member(script.Root, "Main"), "ButtonSelector"));
        m_Holder = holder;
        return true;
    }

    void SetupValues::layout(const blackout::MenuFrame& frame)
    {
        for (auto* page : { &s_Audio, &s_Picture })
        {
            if (!page->m_Holder || page->m_Rows.empty() || frame.member(frame.Main, "TextAnim") != page->m_Holder.address() || frame.member(page->m_Holder.address(), "BO_SetupRow0") != page->m_Rows.front().Label.address())
                continue;
            const auto focus = frame.member(frame.member(frame.Root, "MyMenu"), "mFocusButton");
            const auto found = std::ranges::find(page->m_Buttons, focus);
            if (found != page->m_Buttons.end())
                page->place(found - page->m_Buttons.begin());
            if (page->m_Picture)
            {
                std::vector<std::uint32_t> values;
                for (const auto& row : page->m_Rows) values.push_back(row.Value.address());
                PreviewStage::instance().bind(frame, 0, page->m_Holder.address(), std::move(values));
            }
        }
    }

    float SetupValues::offsetFor(std::size_t index) const
    {
        const float distance = m_Origins[index] - m_Origins.front();
        return std::clamp(m_Offset, distance - m_Available, distance);
    }

    void SetupValues::place(std::size_t index)
    {
        const auto stock = m_Buttons.size() - m_Rows.size();
        m_Offset = offsetFor(index);
        const float available = m_Available;
        const float offset = m_Offset;
        m_Window.bind(m_Holder);
        const float first = m_Origins.front();
        for (const auto& part : m_Parts)
        {
            part.Handle->Transform.Y = part.Y - offset;
            const auto origin = first + part.Y - m_Origins[part.Row];
            showClip(part.Handle, m_Window.place(part.Handle, { origin, origin + available }));
        }
        for (auto clip : m_Hidden)
            showClip(clip, false);
        const auto source = m_Template;
        for (std::size_t i = 0; i < m_Rows.size(); ++i)
        {
            auto& row = m_Rows[i];
            for (auto clip : { row.Label, row.Value })
            {
                clip->Transform.X = source->Transform.X + (clip == row.Value ? row.Columns.valueX() : 0.f);
                clip->Transform.A = clip->Transform.D = m_Scale;
                clip->Transform.Y = m_Origins[stock + i] - offset;
                row.Columns.copyColours(source, clip);
                showClip(clip, m_Window.place(clip, { first, first + available }, clip == row.Value ? row.Columns.valueX() : 0.f));
            }
            auto label = firstChild(row.Label), value = firstChild(row.Value);
            if (label && value)
            {
                label->Transform.A = label->Transform.D = 1.f;
                const auto sourceField = firstChild(source);
                const float origin = sourceField ? sourceField->Transform.X : 0.f;
                label->Transform.X = origin + row.Columns.labelX() / m_Scale;
                value->Transform = label->Transform;
                value->Transform.X = origin;
                std::copy_n(label->Colours, std::size(label->Colours), value->Colours);
            }
        }
    }

    bool SetupValues::draw(const blackout::MenuScript& script, const blackout::OptionScreen& screen)
    {
        Clip holder(script.member(script.member(script.Root, "Main"), "TextAnim"));
        auto focus = script.member(script.member(script.Root, "MyMenu"), "mFocusButton");
        if (!holder || !focus)
            return false;
        if (m_Holder != holder || m_Rows.empty() || script.member(holder.address(), "BO_SetupRow0") != m_Rows.front().Label.address())
        {
            const bool entered = m_Initialized;
            *this = SetupValues(m_Picture);
            m_Initialized = entered;
            if (!bind(script, holder, focus, screen.Count))
                return false;
        }
        auto found = std::ranges::find(m_Buttons, focus);
        if (found == m_Buttons.end() || screen.Count != m_Rows.size())
            return false;
        const auto index = static_cast<std::size_t>(found - m_Buttons.begin());
        const auto stock = m_Buttons.size() - m_Rows.size();
        bool changed = false;
        if (index >= stock && (script.Input == blackout::menu::Left || script.Input == blackout::menu::Right || script.ConfirmPressed))
        {
            using enum blackout::OptionAction;
            const auto* links = SharedCategories::links(screen);
            if (const auto* target = links ? links->target(index - stock) : nullptr)
            {
                if (!script.ConfirmPressed)
                    return true;
                const auto name = "BO_SetupRow" + std::to_string(index - stock);
                if (auto request = *retail::MenuRequest::Current; request && OptionScenes::openSetup(target, "PictureSetupXbox", name.c_str()))
                    return request->open(OptionLayout::Title.Page);
                return true;
            }
            changed = screen.activate(index - stock, script.ConfirmPressed ? Confirm : script.Input == blackout::menu::Left ? Previous
                                                                                                                            : Next);
            if (changed)
                script.changeSound();
        }
        blackout::ServiceRef<blackout::TextPresentation> captions(*s_API, blackout::TextPresentationService);
        const float edge = SelectorLayout::rightEdge(m_Selector);
        for (std::size_t i = 0; i < m_Rows.size(); ++i)
        {
            const auto content = screen.row(i);
            auto& row = m_Rows[i];
            row.Columns.setEnabled(SharedCategories::enabled(screen, i));
            row.Columns.draw(script, OptionScenes::fontMetrics(), m_Font, captions ? &*captions : nullptr, row.Caption, row.Setting, content.Label, content.Value, m_Scale, edge > 0.f ? edge - 10.f : 285.f, false, index == stock + i);
        }
        if (script.Input == blackout::menu::Up || script.Input == blackout::menu::Down)
        {
            MenuAnimation::invalidateLayout();
            const auto next = (index + (script.Input == blackout::menu::Up ? m_Buttons.size() - 1 : 1)) % m_Buttons.size();
            if (auto target = Clip(script.member(m_Buttons[next], "movieClip")))
                target->Transform.Y = m_Origins[next] - offsetFor(next);
        }
        return changed;
    }
}
