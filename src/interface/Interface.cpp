#include <blackout/interface/Interface.hpp>

#include <blackout/Runner.hpp>
#include <blackout/fixes/FrontEndLayout.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/input/Controls.hpp>
#include <blackout/interface/MenuRails.hpp>
#include <blackout/ui/MenuScript.hpp>

#include <blackout/Logger.hpp>

#include <bjit/HostCall.hpp>
#include <bjit/Memory.hpp>
#include <brunner/Presentation.hpp>

#include <array>

namespace blackout::interface
{
    namespace
    {
        namespace layout = fixes::layout;

        // The front end's update (0x124330) handing Apt the milliseconds of its step, the
        // front end in EBP: push ecx; call AptAdvance; mov eax, [ebp+0x381C]; add esp, 0x14.
        constexpr game::CodeSite Advance = { 0x00124624, "51 E8 ? ? ? ? 8B 85 1C 38 00 00 83 C4 14" };
        // The front end drawing Apt's movies: call AptDisplay; dec word [0x2F427C].
        constexpr game::CodeSite Display = { 0x00121EC1, "E8 ? ? ? ? 66 FF 0D" };
        constexpr game::Address DisplayReturn = { 0x00121EC6 };
        // Apt's clock, in milliseconds, at its last frame.
        constexpr game::Address AptTick = { 0x002EC9C8 };
        // In a movie's instance data: the milliseconds since its last frame.
        constexpr bjit::Address MovieRemainder = 0x30;
        // The longest a menu is kept shown between two of its pages.
        constexpr std::chrono::milliseconds LongestBridge{ 500 };

        GPointer<apt::CIH> firstMovie()
        {
            const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
            const GPointer<apt::CIH> head = pool && pool->Levels ? *pool->Levels : nullptr;
            const GPointer<apt::CIH> first = head ? GPointer<apt::CIH>(head->Next) : nullptr;
            return first && first->Value.type() == apt::ValueType::CharacterAnimationInst ? first : nullptr;
        }
    }

    Interface::Interface(bjit::Recompiler& recompiler, const GSymbolTable& symbols, PromptAtlas& atlas) :
        m_Script(symbols),
        m_Geometry(symbols),
        m_AptAdvance(symbols.function<void(std::uint32_t)>("AptAdvance")),
        m_Inline(atlas),
        m_Canvas(symbols, atlas, m_HUD),
        m_MenuArtwork(atlas, m_Geometry),
        m_Legends(m_MenuArtwork),
        m_Surface(m_Canvas, atlas, m_HUD),
        m_Hooks(recompiler)
    {
        installMenus(symbols);
        installDrawing(symbols);
        const bool placed = m_HUD.install(m_Hooks, symbols);
        if (!placed)
        {
            Logger::warn("interface: HUD placement disabled");
        }
        // Its artwork is drawn through the HUD's batches.
        if (!placed || !m_Inline.install(m_Hooks, symbols, m_HUD))
        {
            Logger::warn("interface: inline prompt artwork disabled");
        }
        // It follows the player's HUD as placed.
        if (!placed || !m_Surface.install(m_Hooks))
        {
            Logger::warn("interface: control surface disabled");
        }
    }

    void Interface::installMenus(const GSymbolTable& symbols)
    {
        constexpr std::array sites = { Advance };
        const GSymbol* const advance = symbols.find("AptAdvance");
        if (!advance || !m_AptAdvance || !symbols.find("AptCIH::measureBounds") || !game::present(game::CodeSearch(*runner().Recompiler), "the menus' timing and layout", sites))
        {
            Logger::warn("interface: menu timing and layout disabled");
            return;
        }
        m_Hooks.hookInstruction(Advance.Address, [this](bjit::InstructionContext& context)
        {
            const auto* frontEnd = bjit::toPointer<const layout::FrontEnd>(context.registerValue(bjit::Register::EBP));
            std::uint32_t& elapsed = context.registerValue(bjit::Register::ECX);
            elapsed = m_Timing.advance(*frontEnd, elapsed, m_AptAdvance);
        });
        // After each of Apt's steps, wherever the front end takes it, as a page plays in and
        // out as well as while it runs.
        m_Hooks.hookFunction(*advance, [this](bjit::CallFrame& frame)
        {
            frame.callOriginal();
            layOut();
        }, bjit::CallingConvention::Cdecl, 1);
        m_Timed = true;
    }

    void Interface::installDrawing(const GSymbolTable& symbols)
    {
        constexpr std::array sites = { Display };
        const GSymbol* const display = symbols.find("AptDisplay");
        if (!display || !game::present(game::CodeSearch(*runner().Recompiler), "the menus' motion", sites))
        {
            return;
        }
        m_Hooks.hookFunction(*display, [this](bjit::CallFrame& frame)
        {
            draw(frame);
        }, bjit::CallingConvention::Stdcall, 2);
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
        const bool animated = MenuTiming::animations();
        ui::options::FullscreenScenes* const scenes = m_Options ? &m_Options->scenes() : nullptr;
        const bool scene = scenes && scenes->active();
        if (scene && scenes->layout(frame, m_Animation, animated))
        {
            return;
        }
        if (m_Options)
        {
            m_Options->layOut(frame);
        }
        m_Animation.layout(frame, animated, !scene);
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
            if (brunner::Presentation* const presentation = runner().Presentation)
            {
                presentation->repeatFrame();
            }
        }
    }

    void Interface::draw(bjit::CallFrame& frame)
    {
        if (frame.returnAddress() != bjit::Address{ DisplayReturn })
        {
            frame.callOriginal();
            return;
        }
        const layout::FrontEnd* const frontEnd = layout::FrontEnd::current();
        const bool menu = frontEnd && !frontEnd->page().empty();
        const GPointer<apt::AnimationPool> pool = apt::AnimationPool::current();
        const GPointer<apt::CIH> first = firstMovie();
        const GPointer<apt::CIH> loading = pool && !menu ? pool->level(apt::AnimationPool::LoadingLevel) : nullptr;
        const GPointer<apt::CIH> page = pool ? pool->level(apt::AnimationPool::MenuLevel) : nullptr;
        ui::animation::MovieInterpolation::Draw draw;
        draw.Root = loading ? loading : page ? page
                                    : menu   ? first
                                             : nullptr;
        draw.FirstMovie = menu ? first : nullptr;
        draw.Tick = bjit::load<std::uint32_t>(AptTick);
        if (const GPointer<const apt::Character> character = first ? first->character() : nullptr)
        {
            draw.Interval = character->FrameMilliseconds;
            draw.Remainder = bjit::load<std::uint32_t>(first->Data + MovieRemainder);
        }
        m_Interpolation.begin(draw);
        // Posed as the window over the paused world opens, over the interpolated pose.
        if (m_Options)
        {
            m_Options->preview().present(draw.Root);
        }
        bridge(menu, page != nullptr);
        // The footers' glyphs, laid out as the page shows now, drawn within the movies' pass;
        // only while a page is current, as the movie's clips are no menu's otherwise.
        const bool footers = menu && page && m_Canvas.available();
        if (footers)
        {
            m_Legends.decorate(page);
            m_MenuArtwork.capture(page, m_Options ? m_Options->scenes().opacity() : 1.f);
        }
        frame.callOriginal();
        if (footers)
        {
            m_MenuArtwork.draw(m_Canvas);
        }
        if (m_Options)
        {
            m_Options->preview().restore();
        }
        m_Interpolation.end();
    }
}
