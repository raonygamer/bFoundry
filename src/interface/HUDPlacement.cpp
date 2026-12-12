#include <foundry/interface/HUDPlacement.hpp>

#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Draw2D.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <runner/Presentation.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/guest/Memory.hpp>

#include <array>
#include <span>
#include <utility>

namespace foundry::interface
{
    namespace
    {
        // The items' draw (0x21260) calling an item's own draw, the item in EBX: call
        // [ebx+0x44]; mov ebx, [ebx]; add esp, 8; test ebx, ebx.
        constexpr game::CodeSite ItemDraw = { 0x0002139D, "FF 53 44 8B 1B 83 C4 08 85 DB 0F 85" };
        // The front end's Flash beginning its 2D drawing: call Draw2D::begin; xor esi, esi.
        constexpr game::CodeSite FlashBegin = { 0x00121E7D, "E8 ? ? ? ? 33 F6 E8" };
        constexpr GAddress FlashBeginReturn = { 0x00121E82 };
        // The front end's Flash ending it: call Draw2D::end; mov [0x56EF30], 0.
        constexpr game::CodeSite FlashEnd = { 0x00121EDB, "E8 ? ? ? ? C7 05" };
        constexpr GAddress FlashEndReturn = { 0x00121EE0 };
        // The player's HUD drawing its list: call HUDList::draw; pop esi; mov esp, ebp.
        constexpr game::CodeSite PlayerList = { 0x0013C02A, "E8 ? ? ? ? 5E 8B E5 5D C3" };
        constexpr GAddress PlayerListReturn = { 0x0013C02F };

        // How wide 4:3 is at 16:9.
        constexpr float WideNarrowing = (4.f / 3.f) / (16.f / 9.f);
        constexpr float Centre = .5f;

        // A 2D batch's call, above its return address: the offset added to each point, how
        // many, and their texture coordinates; the points in EAX.
        struct BatchCall
        {
            bjit::guest::Address Return;
            GPointer<const std::array<float, 2>> Offset;
            std::uint32_t Count;
            bjit::guest::Address UV;
        };

        static_assert(offsetof(BatchCall, Count) == 8);

        // The title's fade's rectangle: where it is, and its colour.
        struct FadeRectangle
        {
            float X, Y, Width, Height;
            std::array<float, 4> Colour;
        };

        // How long what stands over the player's HUD stays after the HUD last drew.
        constexpr std::chrono::milliseconds ShownFor(200);

        // Marks what the title draws from here on as its interface, or the scene again.
        void drawInterface(bool drawing)
        {
            if (runner::Presentation* const presentation = runner().Presentation)
            {
                presentation->setInterfaceDrawing(drawing);
            }
        }
    }

    bool HUDPlacement::install(HookGroup& hooks)
    {
        constexpr std::array Sites = { ItemDraw, FlashBegin, FlashEnd, PlayerList };
        if (!black::Draw2D::begin || !black::Draw2D::end || !black::HUDList::draw || !black::Batch2D::solidRectangles || !black::Batch2D::texturedStrip || !black::Batch2D::texturedRectangles)
        {
            Logger::warn("interface: HUD placement disabled: 2D drawing not found");
            return false;
        }
        if (!game::present(game::CodeSearch(*runner().Recompiler), "the HUD's placement", Sites))
        {
            return false;
        }
        hooks.hookFunction(black::Draw2D::begin, [this](bjit::guest::CallFrame& frame)
        {
            begin(frame);
        });
        hooks.hookFunction(black::Draw2D::end, [this](bjit::guest::CallFrame& frame)
        {
            const bool interface = m_RuntimePass || frame.GetReturnAddress() == bjit::guest::Address{ FlashEndReturn };
            m_Placement = {};
            frame.CallOriginal();
            if (interface)
            {
                drawInterface(false);
            }
        });
        hooks.hookFunction(black::HUDList::draw, [this](bjit::guest::CallFrame& frame)
        {
            drawList(frame);
        });
        // Each batch's hook, drawing its shape.
        const auto drawing = [this](Shape shape)
        {
            return [this, shape](bjit::guest::CallFrame& frame)
            {
                if (shape == Shape::Textured && m_Textured && m_Textured(frame, [this, &frame]
                {
                    batch(frame, Shape::Textured);
                }))
                {
                    return;
                }
                batch(frame, shape);
            };
        };
        hooks.hookFunction(black::Batch2D::solidRectangles, drawing(Shape::Solid));
        hooks.hookFunction(black::Batch2D::texturedStrip, drawing(Shape::Strip));
        hooks.hookFunction(black::Batch2D::texturedRectangles, drawing(Shape::Textured));
        hooks.hookInstruction(ItemDraw.Address, [this](bjit::hook::InstructionContext& context)
        {
            drawItem(context.GetRegister(bjit::guest::Register::EBX), context.GetRegister(bjit::guest::Register::ESP));
        });
        return true;
    }

    void HUDPlacement::begin(bjit::guest::CallFrame& frame)
    {
        const bool flash = frame.GetReturnAddress() == bjit::guest::Address{ FlashBeginReturn };
        frame.CallOriginal();
        // The front end's Flash and the runtime's own passes are interface; the game's
        // other 2D only within the player's HUD.
        if (flash || m_RuntimePass)
        {
            drawInterface(true);
        }
        const black::Display* const display = black::Display::get();
        const std::uint32_t width = (*black::Display::viewport).Width;
        // The HUD over the whole view; not a split screen's halves.
        const bool placed = !flash && !m_RuntimePass && display && display->Wide && width == display->ViewportWidth;
        m_Placement = { placed ? Centre : -1.f, static_cast<float>(width), WideNarrowing };
    }

    void HUDPlacement::drawList(bjit::guest::CallFrame& frame)
    {
        const bjit::guest::Address list = frame.GetReturnAddress() == bjit::guest::Address{ PlayerListReturn } ? frame.GetRegister(bjit::guest::Register::ECX) : 0;
        const bjit::guest::Address previous = std::exchange(m_PlayerList, list);
        m_Fade = false;
        if (list != 0)
        {
            m_Rendered = false;
            m_Covered = false;
            drawInterface(true);
        }
        frame.CallOriginal();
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

    void HUDPlacement::drawItem(bjit::guest::Address address, bjit::guest::Address stack)
    {
        const black::HUDItem& item = *bjit::guest::ToPointer<const black::HUDItem>(address);
        // The title's fade, a rectangle over the whole screen, drawn as an item.
        m_Fade = item.Draw.address() == black::Draw2D::solidRectangle.address();
        if (m_Fade && m_PlayerList != 0)
        {
            // The fade's rectangle, its first argument: covering most of the screen, and more
            // opaque than not.
            const GPointer<const FadeRectangle> fade(bjit::guest::Load<bjit::guest::Address>(stack));
            const black::Viewport& view = (*black::Display::viewport);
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
            const float middle = *black::PlayerHUD::middleHeight;
            for (GPointer<black::HUDComponent> component = black::PlayerHUD::fromList(m_PlayerList)->Components; component; component = component->Next)
            {
                if (component->Bounds != item.Bounds)
                {
                    continue;
                }
                anchor = black::PlayerHUD::anchor(component->Anchor).X;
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

    void HUDPlacement::batch(bjit::guest::CallFrame& frame, Shape shape)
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
        const BatchCall& call = *bjit::guest::ToPointer<const BatchCall>(frame.GetRegister(bjit::guest::Register::ESP));
        if (placement.Anchor < 0.f || call.Count == 0 || !call.Offset)
        {
            frame.CallOriginal();
            return;
        }
        const std::size_t count = shape == Shape::Strip ? call.Count : std::size_t{ call.Count } * 2;
        const std::span points(bjit::guest::ToPointer<std::array<float, 2>>(frame.GetRegister(bjit::guest::Register::EAX)), count);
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
        frame.CallOriginal();
        for (std::size_t index = 0; index < count; ++index)
        {
            points[index][0] = m_Saved[first + index];
        }
        m_Saved.resize(first);
    }
}
