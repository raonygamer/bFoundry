#include <blackout/interface/HUDPlacement.hpp>

#include <blackout/Runner.hpp>
#include <blackout/game/CodeSearch.hpp>
#include <blackout/game/CodeSite.hpp>
#include <blackout/interface/HUDLayout.hpp>

#include <blackout/HookGroup.hpp>
#include <blackout/Logger.hpp>

#include <brunner/Presentation.hpp>

#include <bjit/HostCall.hpp>
#include <bjit/Memory.hpp>

#include <array>
#include <span>
#include <utility>

namespace blackout::interface
{
    namespace
    {
        // The items' draw (0x21260) calling an item's own draw, the item in EBX: call
        // [ebx+0x44]; mov ebx, [ebx]; add esp, 8; test ebx, ebx.
        constexpr game::CodeSite ItemDraw = { 0x0002139D, "FF 53 44 8B 1B 83 C4 08 85 DB 0F 85" };
        // The front end's Flash beginning its 2D drawing: call Draw2D::begin; xor esi, esi.
        constexpr game::CodeSite FlashBegin = { 0x00121E7D, "E8 ? ? ? ? 33 F6 E8" };
        constexpr game::Address FlashBeginReturn = { 0x00121E82 };
        // The front end's Flash ending it: call Draw2D::end; mov [0x56EF30], 0.
        constexpr game::CodeSite FlashEnd = { 0x00121EDB, "E8 ? ? ? ? C7 05" };
        constexpr game::Address FlashEndReturn = { 0x00121EE0 };
        // The player's HUD drawing its list: call HUDList::draw; pop esi; mov esp, ebp.
        constexpr game::CodeSite PlayerList = { 0x0013C02A, "E8 ? ? ? ? 5E 8B E5 5D C3" };
        constexpr game::Address PlayerListReturn = { 0x0013C02F };
        // The title's fade, a rectangle over the whole screen, drawn as an item.
        constexpr game::Address TitleFade = { 0x000D71A0 };

        // How wide 4:3 is at 16:9.
        constexpr float WideNarrowing = (4.f / 3.f) / (16.f / 9.f);
        constexpr float Centre = .5f;

        // A 2D batch's call, above its return address: the offset added to each point, how
        // many, and their texture coordinates; the points in EAX.
        struct BatchCall
        {
            bjit::Address Return;
            GPointer<const std::array<float, 2>> Offset;
            std::uint32_t Count;
            bjit::Address UV;
        };

        static_assert(offsetof(BatchCall, Count) == 8);

        // The title's fade's rectangle: where it is, and its colour.
        struct FadeRectangle
        {
            float X, Y, Width, Height;
            std::array<float, 4> Colour;
        };

        // How long what stands over the player's HUD stays after the HUD last drew.
        constexpr std::chrono::milliseconds ShownFor{ 200 };

        // Marks what the title draws from here on as its interface, or the scene again.
        void drawInterface(bool drawing)
        {
            if (brunner::Presentation* const presentation = runner().Presentation)
            {
                presentation->setInterfaceDrawing(drawing);
            }
        }
    }

    bool HUDPlacement::install(HookGroup& hooks, const GSymbolTable& symbols)
    {
        constexpr std::array sites = { ItemDraw, FlashBegin, FlashEnd, PlayerList };
        const std::array names = { "Draw2D::begin", "Draw2D::end", "HUDList::draw", "Batch2D::solidRectangles", "Batch2D::texturedStrip", "Batch2D::texturedRectangles" };
        for (const char* name : names)
        {
            if (!symbols.find(name))
            {
                Logger::warn("interface: HUD placement disabled: {} not named", name);
                return false;
            }
        }
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the HUD's placement", sites))
        {
            return false;
        }
        using bjit::CallingConvention;
        hooks.hookFunction(*symbols.find("Draw2D::begin"), [this](bjit::CallFrame& frame)
        {
            begin(frame);
        }, CallingConvention::Cdecl, 0);
        hooks.hookFunction(*symbols.find("Draw2D::end"), [this](bjit::CallFrame& frame)
        {
            const bool interface = m_RuntimePass || frame.returnAddress() == bjit::Address{ FlashEndReturn };
            m_Placement = {};
            frame.callOriginal();
            if (interface)
            {
                drawInterface(false);
            }
        }, CallingConvention::Cdecl, 0);
        hooks.hookFunction(*symbols.find("HUDList::draw"), [this](bjit::CallFrame& frame)
        {
            drawList(frame);
        }, CallingConvention::Stdcall, 1);
        const std::array<std::pair<const char*, Shape>, 3> batches = { { { "Batch2D::solidRectangles", Shape::Solid }, { "Batch2D::texturedStrip", Shape::Strip }, { "Batch2D::texturedRectangles", Shape::Textured } } };
        for (const auto& [name, shape] : batches)
        {
            hooks.hookFunction(*symbols.find(name), [this, shape](bjit::CallFrame& frame)
            {
                if (shape == Shape::Textured && m_Textured && m_Textured(frame, [this, &frame]
                {
                    batch(frame, Shape::Textured);
                }))
                {
                    return;
                }
                batch(frame, shape);
            }, CallingConvention::Cdecl, 3);
        }
        hooks.hookInstruction(ItemDraw.Address, [this](bjit::InstructionContext& context)
        {
            drawItem(context.registerValue(bjit::Register::EBX), context.registerValue(bjit::Register::ESP));
        });
        return true;
    }

    void HUDPlacement::begin(bjit::CallFrame& frame)
    {
        const bool flash = frame.returnAddress() == bjit::Address{ FlashBeginReturn };
        frame.callOriginal();
        // The front end's Flash and the runtime's own passes are interface; the game's
        // other 2D only within the player's HUD.
        if (flash || m_RuntimePass)
        {
            drawInterface(true);
        }
        const layout::Display* const display = layout::Display::current();
        const std::uint32_t width = layout::Viewport::current().Width;
        // The HUD over the whole view; not a split screen's halves.
        const bool placed = !flash && !m_RuntimePass && display && display->Wide && width == display->ViewportWidth;
        m_Placement = { placed ? Centre : -1.f, static_cast<float>(width), WideNarrowing };
    }

    void HUDPlacement::drawList(bjit::CallFrame& frame)
    {
        const bjit::Address list = frame.returnAddress() == bjit::Address{ PlayerListReturn } ? frame.registerValue(bjit::Register::ECX) : 0;
        const bjit::Address previous = std::exchange(m_PlayerList, list);
        m_Fade = false;
        if (list != 0)
        {
            m_Rendered = false;
            m_Covered = false;
            drawInterface(true);
        }
        frame.callOriginal();
        m_PlayerList = previous;
        if (list != 0)
        {
            drawInterface(previous != 0);
        }
        if (list != 0)
        {
            const Clock::time_point until = m_Rendered && !m_Covered ? Clock::now() + ShownFor : Clock::time_point();
            m_ShownUntil.store(until.time_since_epoch().count(), std::memory_order_relaxed);
        }
    }

    void HUDPlacement::drawItem(bjit::Address address, bjit::Address stack)
    {
        const layout::Item& item = *bjit::toPointer<const layout::Item>(address);
        m_Fade = item.Draw == bjit::Address{ TitleFade };
        if (m_Fade && m_PlayerList != 0)
        {
            // The fade's rectangle, its first argument: covering most of the screen, and more
            // opaque than not.
            const GPointer<const FadeRectangle> fade(bjit::load<bjit::Address>(stack));
            const layout::Viewport& view = layout::Viewport::current();
            if (fade && fade->Width >= .9f * static_cast<float>(view.Width) && fade->Height >= .9f * static_cast<float>(view.Height) && fade->Colour[3] > .5f)
            {
                m_Covered = true;
            }
        }
        if (m_Placement.Anchor < 0.f)
        {
            return;
        }
        float anchor = Centre;
        if (m_PlayerList != 0 && !m_Fade)
        {
            const float middle = bjit::load<float>(layout::PlayerHUD::MiddleHeight);
            for (GPointer<layout::Component> component = layout::PlayerHUD::fromList(m_PlayerList)->Components; component; component = component->Next)
            {
                if (component->Bounds != item.Bounds)
                {
                    continue;
                }
                anchor = layout::PlayerHUD::anchor(component->Anchor).X;
                // A frame at the middle anchors is as tall as the middle's: drawn from
                // its top, its height scales it.
                if (item.Bounds && item.Bounds->Height == middle)
                {
                    item.Bounds->Height = 1.f;
                }
            }
        }
        m_Placement.Anchor = anchor;
    }

    void HUDPlacement::batch(bjit::CallFrame& frame, Shape shape)
    {
        if (m_PlayerList != 0 && !m_Fade && m_Hidden && m_Hidden())
        {
            return;
        }
        if (m_PlayerList != 0 && shape == Shape::Textured)
        {
            m_Rendered = true;
        }
        const Placement placement = m_Placement;
        const BatchCall& call = *bjit::toPointer<const BatchCall>(frame.registerValue(bjit::Register::ESP));
        if (placement.Anchor < 0.f || call.Count == 0 || !call.Offset)
        {
            frame.callOriginal();
            return;
        }
        const std::size_t count = shape == Shape::Strip ? call.Count : std::size_t{ call.Count } * 2;
        const std::span points(bjit::toPointer<std::array<float, 2>>(frame.registerValue(bjit::Register::EAX)), count);
        const float offset = (*call.Offset)[0];
        // Nested batches save after the ones they are within.
        const std::size_t first = m_Saved.size();
        m_Saved.reserve(first + count);
        for (std::array<float, 2>& point : points)
        {
            m_Saved.push_back(point[0]);
            const float x = point[0] + offset;
            // Centred, only what lies within the screen: what spans it stays whole.
            if (placement.Anchor != Centre || (x > 0.f && x < placement.Width))
            {
                point[0] = x * placement.Narrow + placement.Anchor * placement.Width * (1.f - placement.Narrow) - offset;
            }
        }
        frame.callOriginal();
        for (std::size_t index = 0; index < count; ++index)
        {
            points[index][0] = m_Saved[first + index];
        }
        m_Saved.resize(first);
    }
}
