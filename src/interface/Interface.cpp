#include <foundry/interface/Interface.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/FrontEnd.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/MenuRails.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/MenuScript.hpp>

#include <foundry/Logger.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/guest/Memory.hpp>
#include <runner/Presentation.hpp>

#include <array>

namespace foundry::interface
{
    namespace
    {
        // The front end's update (0x124330) handing Apt the milliseconds of its step, the
        // front end in EBP: push ecx; call AptAdvance; mov eax, [ebp+0x381C]; add esp, 0x14.
        constexpr game::CodeSite Advance = { 0x00124624, "51 E8 ? ? ? ? 8B 85 1C 38 00 00 83 C4 14" };
        // The front end drawing Apt's movies: call AptDisplay; dec word [0x2F427C].
        constexpr game::CodeSite Display = { 0x00121EC1, "E8 ? ? ? ? 66 FF 0D" };
        constexpr GAddress DisplayReturn = { 0x00121EC6 };
        // In a movie's instance data: the milliseconds since its last frame.
        constexpr bjit::guest::Address MovieRemainder = 0x30;
        // The longest a menu is kept shown between two of its pages.
        constexpr std::chrono::milliseconds LongestBridge(500);

        GPointer<apt::CIH> firstMovie()
        {
            const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
            const GPointer<apt::CIH> head = pool && pool->Levels ? *pool->Levels : nullptr;
            const GPointer<apt::CIH> first = head ? GPointer<apt::CIH>(head->Next) : nullptr;
            return first && first->Value.type() == apt::ValueType::CharacterAnimationInst ? first : nullptr;
        }
    }

    Interface::Interface(bjit::guest::Machine& recompiler, PromptAtlas& atlas, ui::FrameEnd& frameEnd) :
        m_Inline(atlas),
        m_Canvas(atlas, m_HUD),
        m_MenuArtwork(atlas, m_Geometry),
        m_Legends(m_MenuArtwork),
        m_Surface(m_Canvas, atlas, m_HUD),
        m_Hooks(recompiler)
    {
        installMenus();
        installDrawing();
        const bool placed = m_HUD.install(m_Hooks);
        if (!placed)
        {
            Logger::warn("interface: HUD placement disabled");
        }
        // Its artwork is drawn through the HUD's batches.
        if (!placed || !m_Inline.install(m_Hooks, m_HUD))
        {
            Logger::warn("interface: inline prompt artwork disabled");
        }
        // It follows the player's HUD as placed.
        if (!placed || !m_Surface.install(frameEnd))
        {
            Logger::warn("interface: control surface disabled");
        }
    }

    void Interface::installMenus()
    {
        constexpr std::array Sites = { Advance };
        if (!black::AptAdvance || !apt::CIH::measureBounds || !game::present(game::CodeSearch(*runner().Recompiler), "the menus' timing and layout", Sites))
        {
            Logger::warn("interface: menu timing and layout disabled");
            return;
        }
        m_Hooks.hookInstruction(Advance.Address, [this](bjit::hook::InstructionContext& context)
        {
            const auto* frontEnd = bjit::guest::ToPointer<const black::FrontEnd>(context.GetRegister(bjit::guest::Register::EBP));
            std::uint32_t& elapsed = context.GetRegister(bjit::guest::Register::ECX);
            elapsed = m_Timing.advance(*frontEnd, elapsed, black::AptAdvance.function());
        });
        // After each of Apt's steps, wherever the front end takes it, as a page plays in and
        // out as well as while it runs.
        // Keeps everything: its code converts into XMM0 before anything else writes it, which
        // reads as taking it.
        m_Hooks.hookFunction(black::AptAdvance, [this](bjit::guest::CallFrame& frame)
        {
            frame.CallOriginal();
            layOut();
        }, bjit::guest::BindingTraits{});
        m_Timed = true;
    }

    void Interface::installDrawing()
    {
        constexpr std::array Sites = { Display };
        if (!black::AptDisplay || !game::present(game::CodeSearch(*runner().Recompiler), "the menus' motion", Sites))
        {
            return;
        }
        m_Hooks.hookFunction(black::AptDisplay, [this](bjit::guest::CallFrame& frame)
        {
            draw(frame);
        });
    }

    void Interface::setInput(input::Controls& controls, const i18n::Captions& captions) noexcept
    {
        m_Legends.setInput(&controls.artwork(), &controls.device());
        m_Surface.setInput(&controls, &captions);
    }

    void Interface::layOut()
    {
        const GPointer<apt::CIH> root = ui::MenuScript::root();
        const GPointer<apt::CIH> main = root ? root->child("Main") : nullptr;
        if (!main || !main->character())
        {
            return;
        }
        const ui::animation::MenuFrame frame = { root, main, m_Script, m_Geometry };
        MenuRails::place(frame);
        m_Animation.layout(frame, MenuTiming::animations(), true);
    }

    void Interface::bridge(bool menu, bool page)
    {
        // Between one page's movie and the next, the menu has nothing to draw while the next
        // loads, which would flash what is behind it: the page before stays shown until the
        // next is there, or too long for a change of page.
        using Clock = std::chrono::steady_clock;
        if (!menu)
        {
            m_PageShown = {};
        }
        else if (page)
        {
            m_PageShown = Clock::now();
        }
        else if (m_PageShown != Clock::time_point{} && Clock::now() - m_PageShown < LongestBridge)
        {
            if (runner::Presentation* const presentation = runner().Presentation)
            {
                presentation->repeatFrame();
            }
        }
    }

    void Interface::draw(bjit::guest::CallFrame& frame)
    {
        if (frame.GetReturnAddress() != bjit::guest::Address{ DisplayReturn })
        {
            frame.CallOriginal();
            return;
        }
        if (m_MenusHidden && m_MenusHidden())
        {
            return;
        }
        const black::FrontEnd* const frontEnd = black::FrontEnd::get();
        const bool menu = frontEnd && !frontEnd->page().empty();
        const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
        const GPointer<apt::CIH> first = firstMovie();
        const GPointer<apt::CIH> loading = pool && !menu ? pool->level(apt::AnimationPool::LoadingLevel) : nullptr;
        const GPointer<apt::CIH> page = pool ? pool->level(apt::AnimationPool::MenuLevel) : nullptr;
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
        if (const GPointer<const apt::Character> character = first ? first->character() : nullptr)
        {
            draw.Interval = character->FrameMilliseconds;
            draw.Remainder = bjit::guest::Load<std::uint32_t>(first->Data + MovieRemainder);
        }
        m_Interpolation.begin(draw);
        bridge(menu, page != nullptr);
        // The footers' glyphs, laid out as the page shows now, drawn within the movies' pass;
        // only while a page is current, as the movie's clips are no menu's otherwise.
        const bool footers = menu && page && m_Canvas.available();
        if (footers)
        {
            m_Legends.decorate(page);
            m_MenuArtwork.capture(page, 1.f);
        }
        frame.CallOriginal();
        if (footers)
        {
            m_MenuArtwork.draw(m_Canvas);
        }
        m_Interpolation.end();
    }
}
