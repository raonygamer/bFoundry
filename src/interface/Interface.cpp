#include <foundry/interface/Interface.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuRails.hpp>
#include <foundry/interface/SceneFade.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/MenuScript.hpp>

#include <foundry/Logger.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/guest/Memory.hpp>
#include <foundry/host/Presentation.hpp>

#include <array>

namespace foundry::interface
{
    /// Apt update and display boundaries used by the interface hooks.
    namespace
    {
        /// Call setup for the front end's Apt step.
        ///
        /// @note The front end's update (0x124330) handing Apt the milliseconds of its step, the front end in
        ///       EBP: push ecx; call AptAdvance; mov eax, [ebp+0x381C]; add esp, 0x14.
        constexpr game::CodeSite Advance = { 0x00124624, "51 E8 ? ? ? ? 8B 85 1C 38 00 00 83 C4 14" };
        /// Front end's call to draw its movie levels.
        ///
        /// @note The front end drawing Apt's movies: call AptDisplay; dec word [0x2F427C].
        constexpr game::CodeSite Display = { 0x00121EC1, "E8 ? ? ? ? 66 FF 0D" };
        /// Return address distinguishing the call at Display from other AptDisplay callers.
        constexpr GAddress DisplayReturn = { 0x00121EC6 };
        /// In a movie's instance data: the milliseconds since its last frame.
        constexpr bjit::guest::Address MovieRemainder = 0x30;
        /// Maximum delay for which the previous menu page may stay on screen.
        constexpr std::chrono::milliseconds LongestBridge = std::chrono::milliseconds(500);

        /// Reads the first movie following the level list head.
        ///
        /// @return The borrowed animation clip, or null if absent or of a different type.
        GPointer<apt::CIH> GetFirstMovie()
        {
            const GPointer<apt::AnimationPool> pool = apt::AnimationPool::GetCurrent();
            const GPointer<apt::CIH> head = pool && pool->Levels ? *pool->Levels : nullptr;
            const GPointer<apt::CIH> first = head ? GPointer<apt::CIH>(head->Next) : nullptr;
            return first && first->Value.GetType() == apt::ValueType::CharacterAnimationInst ? first : nullptr;
        }
    }

    Interface::Interface(bjit::guest::Machine& machine, PromptAtlas& atlas, ui::FrameEnd& frameEnd) :
        inlineRenderer(atlas),
        canvas(atlas, hud),
        menuArtwork(atlas, geometry),
        legends(menuArtwork),
        surface(canvas, atlas, hud),
        panels(canvas, hud),
        hooks(machine)
    {
        InstallMenus();
        InstallDrawing();
        FadeAtMenuSpeed(hooks);
        const bool placed = hud.Install(hooks);
        if (!placed)
        {
            Logger::Warn("interface: HUD placement disabled");
        }
        // Its artwork is drawn through the HUD's batches.
        if (!placed || !inlineRenderer.Install(hooks, hud))
        {
            Logger::Warn("interface: inline prompt artwork disabled");
        }
        // It follows the player's HUD as placed.
        if (!placed || !surface.Install(frameEnd))
        {
            Logger::Warn("interface: control surface disabled");
        }
        if (!placed || !panels.Install(frameEnd))
        {
            Logger::Warn("interface: native health and weapon panels disabled");
        }
    }

    void Interface::InstallMenus()
    {
        constexpr std::array Sites = { Advance };
        if (!black::AptAdvance || !apt::CIH::MeasureBounds || !game::Present(game::CodeSearch(*GetRunner().Machine), "the menus' timing and layout", Sites))
        {
            Logger::Warn("interface: menu timing and layout disabled");
            return;
        }
        hooks.HookInstruction(Advance.Address, [this](bjit::hook::InstructionContext& context)
        {
            const auto* frontEnd = bjit::guest::ToPointer<const black::FrontEnd>(context.GetRegister(bjit::guest::Register::EBP));
            std::uint32_t& elapsed = context.GetRegister(bjit::guest::Register::ECX);
            elapsed = timing.Advance(*frontEnd, elapsed, black::AptAdvance.GetFunction());
        });
        // After each of Apt's steps, wherever the front end takes it, as a page plays in and
        // out as well as while it runs.
        // Keeps everything: its code converts into XMM0 before anything else writes it, which
        // reads as taking it.
        hooks.HookFunction(black::AptAdvance, [this](bjit::guest::CallFrame& frame)
        {
            frame.CallOriginal();
            LayOut();
        }, bjit::guest::BindingTraits{});
        timed = true;
    }

    void Interface::InstallDrawing()
    {
        constexpr std::array Sites = { Display };
        if (!black::AptDisplay || !game::Present(game::CodeSearch(*GetRunner().Machine), "the menus' motion", Sites))
        {
            return;
        }
        hooks.HookFunction(black::AptDisplay, [this](bjit::guest::CallFrame& frame)
        {
            Draw(frame);
        });
    }

    void Interface::SetInput(input::Controls& controls, const i18n::Captions& captions) noexcept
    {
        legends.SetInput(&controls.GetArtwork(), &controls.GetDevice());
        surface.SetInput(&controls, &captions);
    }

    void Interface::LayOut()
    {
        const GPointer<apt::CIH> root = ui::MenuScript::GetRoot();
        const GPointer<apt::CIH> main = root ? root->Child("Main") : nullptr;
        if (!main || !main->GetCharacter())
        {
            return;
        }
        const ui::animation::MenuFrame frame = { root, main, script, geometry };
        MenuRails::Place(frame);
        animation.Layout(frame, MenuTiming::HasAnimations(), true);
    }

    void Interface::Bridge(bool menu, bool page)
    {
        // Between one page's movie and the next, the menu has nothing to draw while the next
        // loads, which would flash what is behind it: the page before stays shown until the
        // next is there, or too long for a change of page.
        using Clock = std::chrono::steady_clock;
        if (!menu)
        {
            pageShown = {};
        }
        else if (page)
        {
            pageShown = Clock::now();
        }
        else if (pageShown != Clock::time_point{} && Clock::now() - pageShown < LongestBridge)
        {
            if (foundry::host::Presentation* const presentation = GetHost().Presentation)
            {
                presentation->RepeatFrame();
            }
        }
    }

    void Interface::Draw(bjit::guest::CallFrame& frame)
    {
        if (frame.GetReturnAddress() != bjit::guest::Address{ DisplayReturn })
        {
            frame.CallOriginal();
            return;
        }
        if (menusHidden && menusHidden())
        {
            return;
        }
        const black::FrontEnd* const frontEnd = black::FrontEnd::Get();
        const bool menu = frontEnd && !frontEnd->GetPage().empty();
        const GPointer<apt::AnimationPool> pool = apt::AnimationPool::GetCurrent();
        const GPointer<apt::CIH> first = GetFirstMovie();
        const GPointer<apt::CIH> loading = pool && !menu ? pool->Level(apt::AnimationPool::LoadingLevel) : nullptr;
        const GPointer<apt::CIH> page = pool ? pool->Level(apt::AnimationPool::MenuLevel) : nullptr;
        ui::animation::MovieInterpolation::Draw draw;
        if (loading)
        {
            draw.Root = loading;
        }
        else if (page)
        {
            draw.Root = page;
        }
        else if (menu)
        {
            draw.Root = first;
        }
        else
        {
            draw.Root = nullptr;
        }
        draw.FirstMovie = menu ? first : nullptr;
        draw.Tick = *black::aptTick;
        if (const GPointer<const apt::Character> character = first ? first->GetCharacter() : nullptr)
        {
            draw.Interval = character->FrameMilliseconds;
            draw.Remainder = bjit::guest::Load<std::uint32_t>(first->Data + MovieRemainder);
        }
        interpolation.Begin(draw);
        Bridge(menu, page != nullptr);
        // The footers' glyphs, laid out as the page shows now, drawn within the movies' pass;
        // only while a page is current, as the movie's clips are no menu's otherwise.
        const bool footers = menu && page && canvas.IsAvailable();
        if (footers)
        {
            legends.Decorate(page);
            menuArtwork.Capture(page, 1.f);
        }
        frame.CallOriginal();
        if (footers)
        {
            menuArtwork.Draw(canvas);
        }
        interpolation.End();
    }
}
