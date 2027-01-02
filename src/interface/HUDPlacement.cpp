#include <foundry/interface/HUDPlacement.hpp>

#include <foundry/interface/GameCanvas.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Black.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/black/Draw2D.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <foundry/HookGroup.hpp>
#include <foundry/Logger.hpp>

#include <foundry/host/Presentation.hpp>

#include <bjit/guest/HostCall.hpp>
#include <bjit/guest/Memory.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <span>
#include <utility>

namespace foundry::interface
{
    /// Drawing sites, guest batch layouts and HUD sampling adjustments.
    namespace
    {
        /// Dispatch of one HUD item.
        ///
        /// @note The items' draw (0x21260) calling an item's own draw, the item in EBX: call [ebx+0x44]; mov ebx,
        ///       [ebx]; add esp, 8; test ebx, ebx.
        constexpr game::CodeSite ItemDraw = { 0x0002139D, "FF 53 44 8B 1B 83 C4 08 85 DB 0F 85" };
        /// Beginning of the front end's movie pass.
        ///
        /// @note The front end's Flash beginning its 2D drawing: call Draw2D::begin; xor esi, esi.
        constexpr game::CodeSite FlashBegin = { 0x00121E7D, "E8 ? ? ? ? 33 F6 E8" };
        constexpr GAddress FlashBeginReturn = { 0x00121E82 }; ///< Address after FlashBegin identifying the movie pass.
        /// End of the movie pass.
        ///
        /// @note The front end's Flash ending it: call Draw2D::end; mov [0x56EF30], 0.
        constexpr game::CodeSite FlashEnd = { 0x00121EDB, "E8 ? ? ? ? C7 05" };
        /// Address after FlashEnd identifying return to scene drawing.
        constexpr GAddress FlashEndReturn = { 0x00121EE0 };
        /// Submission of the player's HUD.
        ///
        /// @note The player's HUD drawing its list: call HUDList::draw; pop esi; mov esp, ebp.
        constexpr game::CodeSite PlayerList = { 0x0013C02A, "E8 ? ? ? ? 5E 8B E5 5D C3" };
        /// Address after PlayerList distinguishing the player from other HUDs.
        constexpr GAddress PlayerListReturn = { 0x0013C02F };

        /// The HUD's text callback submitting the final glyph rectangles after their shadow.
        ///
        /// @note At 0x1356FA ECX takes the colour at [EDI+0x10], EAX the positions. The
        ///       call to Batch2D::TexturedRectangles returns at 0x135713.
        constexpr game::CodeSite Caption = { 0x001356FA, "8D 4F 10 B8 ? ? ? ? F3 0F 11 44 24 2C F3 0F 11 44 24 30 E8 ? ? ? ? 83 C4 0C 5F 5E 5B 8B E5 5D C3" };

        /// The player's HUD making the reticle.
        ///
        /// @note It gives the component its virtual table, black::Reticle::Table: mov [eax], 0x290F64; jmp; xor eax,
        ///       eax; mov [ebp+0x10], eax.
        constexpr game::CodeSite ReticleMade = { 0x001308FE, "C7 00 ? ? ? ? EB 02 33 C0 89 45 10" };
        /// The reticle's update taking its items.
        ///
        /// @note The component in ESI, the first of its two rectangles at +0x18: mov ecx, 1; cmp edi, ecx; je; mov
        ///       ebx, [0x2D12E4]; mov [esi+0x28], ecx; lea edi, [esi+0x18]; mov dword [esp+0x18], 2.
        constexpr game::CodeSite ReticleItems = { 0x00139C86, "B9 01 00 00 00 3B F9 0F 84 ? ? ? ? 8B 1D ? ? ? ? 89 4E 28 8D 7E 18 C7 44 24 18 02 00 00 00" };

        /// The game's 4:3 HUD width as a fraction of the widescreen viewport.
        constexpr float WideNarrowing = (4.f / 3.f) / (16.f / 9.f);
        constexpr float Centre = .5f; ///< Normalized anchor keeping the middle of the viewport fixed.

        /// A pair of screen or texture coordinates in a 2D batch.
        using Point = std::array<float, 2>;

        /// Bounds published together so scene readers never see two different HUD frames.
        struct CaptionBounds
        {
            static constexpr float Scale = 32768.f; ///< Units per viewport dimension.
            std::uint16_t Left = 0;                 ///< Left edge.
            std::uint16_t Top = 0;                  ///< Top edge.
            std::uint16_t Right = 0;                ///< Right edge.
            std::uint16_t Bottom = 0;               ///< Bottom edge.

            /// Extends the last line bounds with all visible glyphs, including accents and descenders.
            /// @param points Opposite corners of the glyphs after widescreen placement.
            /// @param offset Translation of the whole batch.
            /// @param width Width of the title viewport.
            void Include(std::span<const Point> points, const Point& offset, float width) noexcept
            {
                const auto* display = black::Display::Get();
                if (!display || display->Height <= 0 || width <= 0.f || points.empty())
                    return;
                const float height = static_cast<float>(display->Height);
                Point from = points.front(), to = from;
                for (const auto& point : points)
                {
                    for (unsigned axis = 0; axis < 2; ++axis)
                    {
                        from[axis] = std::min(from[axis], point[axis]);
                        to[axis] = std::max(to[axis], point[axis]);
                    }
                }
                for (unsigned axis = 0; axis < 2; ++axis)
                {
                    from[axis] += offset[axis];
                    to[axis] += offset[axis];
                }
                if (!(from[0] < to[0] && from[1] < to[1] && from[1] < height * .5f && to[1] > 0 && to[0] > 0 && from[0] < width))
                    return;
                const auto x = Scale / width, y = Scale / height;
                const auto left = static_cast<std::uint16_t>(std::max(0.f, from[0]) * x);
                const auto top = static_cast<std::uint16_t>(std::max(0.f, from[1]) * y);
                Left = Right ? std::min(left, Left) : left;
                Top = Right ? std::min(top, Top) : top;
                Right = std::max(Right, static_cast<std::uint16_t>(std::min(width, to[0]) * x));
                Bottom = std::max(Bottom, static_cast<std::uint16_t>(std::min(height, to[1]) * y));
            }
        };

        bjit::guest::Address CaptionReturn = 0;      ///< Checked return address in the active release.
        CaptionBounds UpperCaption;                  ///< Written during player HUD submission only.
        std::atomic<CaptionBounds> LastCaption = {}; ///< Last complete player pass.

        /// The arguments of a 2D batch on the game's stack.
        ///
        /// @note TexturedRectangles and TexturedStrip read UV at [ebp+0x10] and points
        ///       from EAX (USA 0xD6C07 and 0xD6857).
        struct BatchCall
        {
            bjit::guest::Address Return;  ///< Return address of the caller.
            GPointer<const Point> Offset; ///< Translation applied to the points.
            std::uint32_t Count;          ///< Rectangle count or strip vertex count.
            GPointer<Point> UV;           ///< Two corners per textured rectangle or one pair per strip vertex.
        };

        static_assert(offsetof(BatchCall, Count) == 8 && offsetof(BatchCall, UV) == 12);

        /// Moves both ends of a texture interval inward without reversing short or mirrored edges.
        ///
        /// @param first The coordinate at the start of the edge.
        /// @param last The coordinate at the end of the edge.
        /// @param length The edge's length in the game's pixels.
        /// @param pixelSize One interface pixel in the game's pixels, less than one.
        void InsetEdge(float& first, float& last, float length, float pixelSize) noexcept
        {
            if (length > 0.f)
            {
                // The first and last pixel centres are length - pixelSize apart. Map
                // them to the original centres, half a game pixel inside either end.
                const float fraction = length > 1.f ? .5f * (1.f - pixelSize) / (length - pixelSize) : .5f;
                const float delta = (last - first) * fraction;
                first += delta;
                last -= delta;
            }
        }

        /// Insets a rotated sprite along its own edges, identified by their shared U or V.
        ///
        /// @param points The four corners before widescreen placement.
        /// @param uv The corresponding texture coordinates, adjusted in place.
        /// @param pixelSize One interface pixel in the game's pixels, less than one.
        void InsetStrip(std::span<const Point, 4> points, std::span<Point, 4> uv, float pixelSize) noexcept
        {
            // Only a rectangle in the atlas has a neighbour in each direction
            // and the corresponding opposite corner. Leave other strips alone.
            std::size_t across = 0;
            std::size_t down = 0;
            std::size_t opposite = 0;
            for (std::size_t i = 1; i < uv.size(); ++i)
            {
                if (uv[i][1] == uv[0][1])
                {
                    across = i;
                }
                else if (uv[i][0] == uv[0][0])
                {
                    down = i;
                }
                else
                {
                    opposite = i;
                }
            }
            if (!across || !down || !opposite || uv[opposite][0] != uv[across][0] || uv[opposite][1] != uv[down][1])
            {
                return;
            }
            const auto edge = [&](std::size_t i, std::size_t j, std::size_t axis)
            {
                const float length = std::hypot(points[j][0] - points[i][0], points[j][1] - points[i][1]);
                InsetEdge(uv[i][axis], uv[j][axis], length, pixelSize);
            };
            edge(0, across, 0);
            edge(down, opposite, 0);
            edge(0, down, 1);
            edge(across, opposite, 1);
        }

        /// The title's fade's rectangle: where it is, and its colour.
        struct FadeRectangle
        {
            float X,                     ///< Horizontal origin in pixels.
                Y,                       ///< Vertical origin in pixels.
                Width,                   ///< Horizontal extent compared with viewport width.
                Height;                  ///< Vertical extent compared with viewport height.
            std::array<float, 4> Colour; ///< Red, green, blue and opacity used to detect covering fades.
        };

        /// Active temporary views. The runtime owns the count across all loaded libraries.
        std::atomic<unsigned> Suppressions = 0;

        /// The reticle's size, which the options menu changes while the game runs.
        std::atomic<std::int32_t> ReticlePercent = HUDPlacement::MostReticlePercent;

        /// Moves a rectangle's corners towards its middle.
        ///
        /// @param corners Two opposite corners, changed in place.
        /// @param scale New size as a share of the old.
        void Shrink(std::span<Point, 2> corners, float scale) noexcept
        {
            for (std::size_t axis = 0; axis < 2; ++axis)
            {
                const float middle = std::midpoint(corners[0][axis], corners[1][axis]);
                corners[0][axis] = std::lerp(middle, corners[0][axis], scale);
                corners[1][axis] = std::lerp(middle, corners[1][axis], scale);
            }
        }

        /// Grace period for overlays after the player HUD last drew.
        constexpr std::chrono::milliseconds ShownFor = std::chrono::milliseconds(200);

        /// Selects the presentation resolution for subsequent drawing when a presentation exists.
        ///
        /// @param drawing True for interface content and false when returning to the scene.
        void DrawInterface(bool drawing)
        {
            if (foundry::host::Presentation* const presentation = GetHost().Presentation)
            {
                presentation->SetInterfaceDrawing(drawing);
            }
        }
    }

    bool HUDPlacement::Install(HookGroup& hooks)
    {
        constexpr std::array Sites = { ItemDraw, FlashBegin, FlashEnd, PlayerList };
        if (!black::Draw2D::Begin || !black::Draw2D::End || !black::Draw2D::Clip || !black::Draw2D::Clipping || !black::HUDList::Draw || !black::Batch2D::SolidRectangles || !black::Batch2D::TexturedStrip || !black::Batch2D::TexturedRectangles)
        {
            Logger::Warn("interface: HUD placement disabled: 2D drawing not found");
            return false;
        }
        const game::CodeSearch search(*GetRunner().Machine);
        if (!game::Present(search, "the HUD's placement", Sites))
        {
            return false;
        }
        CaptionReturn = game::Present(search, "HUD captions", { &Caption, 1 }) ? bjit::guest::Address{ Caption.Address + 25 } : 0;
        constexpr std::array ReticleSites = { ReticleMade, ReticleItems };
        reticleFound = black::Reticle::Table && game::Present(search, "the reticle's size", ReticleSites);
        hooks.HookFunction(black::Draw2D::Begin, [this](bjit::guest::CallFrame& frame)
        {
            Begin(frame);
        });
        hooks.HookFunction(black::Draw2D::End, [this](bjit::guest::CallFrame& frame)
        {
            const bool interface = runtimePass || frame.GetReturnAddress() == bjit::guest::Address{ FlashEndReturn };
            placement = {};
            frame.CallOriginal();
            if (interface)
            {
                DrawInterface(false);
            }
        });
        hooks.HookFunction(black::HUDList::Draw, [this](bjit::guest::CallFrame& frame)
        {
            DrawList(frame);
        });
        hooks.HookFunction(black::Draw2D::Clip, [this](bjit::guest::CallFrame& frame)
        {
            SetClip(frame);
        });
        // Each batch's hook, drawing its shape.
        const auto drawing = [this](Shape shape)
        {
            return [this, shape](bjit::guest::CallFrame& frame)
            {
                if (shape == Shape::Textured && textured && textured(frame, [this, &frame]
                {
                    Batch(frame, Shape::Textured);
                }))
                {
                    return;
                }
                Batch(frame, shape);
            };
        };
        hooks.HookFunction(black::Batch2D::SolidRectangles, drawing(Shape::Solid));
        hooks.HookFunction(black::Batch2D::TexturedStrip, drawing(Shape::Strip));
        hooks.HookFunction(black::Batch2D::TexturedRectangles, drawing(Shape::Textured));
        hooks.HookInstruction(ItemDraw.Address, [this](bjit::hook::InstructionContext& context)
        {
            DrawItem(context.GetRegister(bjit::guest::Register::EBX), context.GetRegister(bjit::guest::Register::ESP));
        });
        return true;
    }

    HUDSuppression::HUDSuppression() noexcept
    {
        Suppressions.fetch_add(1, std::memory_order_relaxed);
    }

    HUDSuppression::~HUDSuppression()
    {
        Suppressions.fetch_sub(1, std::memory_order_relaxed);
    }

    bool HUDPlacement::IsHidden() const
    {
        return Suppressions.load(std::memory_order_relaxed) || (hidden && hidden());
    }

    void HUDPlacement::SetReticlePercent(std::int32_t percent) noexcept
    {
        ReticlePercent.store(std::clamp(percent, LeastReticlePercent, MostReticlePercent), std::memory_order_relaxed);
    }

    std::int32_t HUDPlacement::GetReticlePercent() noexcept
    {
        return ReticlePercent.load(std::memory_order_relaxed);
    }

    ui::scene::Rect HUDPlacement::GetUpperCaption() noexcept
    {
        const auto [left, top, right, bottom] = LastCaption.load(std::memory_order_relaxed);
        return { left / CaptionBounds::Scale, top / CaptionBounds::Scale, (right - left) / CaptionBounds::Scale, (bottom - top) / CaptionBounds::Scale };
    }

    bool HUDPlacement::IsPlaced(const Placement& active, float x) noexcept
    {
        return active.Anchor != Centre || (x > 0.f && x < active.Width);
    }

    float HUDPlacement::Place(const Placement& active, float x) noexcept
    {
        return x * WideNarrowing + active.Anchor * active.Width * (1.f - WideNarrowing);
    }

    void HUDPlacement::SetClip(bjit::guest::CallFrame& frame)
    {
        if (!placingClip)
        {
            clip = {
                .Least = *bjit::guest::ToPointer<const std::array<float, 2>>(frame.GetRegister(bjit::guest::Register::ECX)),
                .Most = *bjit::guest::ToPointer<const std::array<float, 2>>(frame.GetRegister(bjit::guest::Register::EAX)),
            };
            clipAnchor = -1.f;
        }
        frame.CallOriginal();
    }

    void HUDPlacement::PlaceClip(const Placement& active)
    {
        if (*black::Draw2D::Clipping != black::Draw2D::ClipRectangle || clipAnchor == active.Anchor)
        {
            return;
        }
        if (!placedClip)
        {
            placedClip = GAllocator::Allocate<ClipCorners>();
            if (!placedClip)
            {
                return;
            }
        }
        const auto placed = [&active](std::array<float, 2> corner)
        {
            if (IsPlaced(active, corner[0]))
            {
                corner[0] = Place(active, corner[0]);
            }
            return corner;
        };
        placedClip->Least = placed(clip.Least);
        placedClip->Most = placed(clip.Most);
        // Draws what the batch holds, as it was placed, before the scissor moves.
        placingClip = true;
        try
        {
            black::Draw2D::Clip(GPointer<const std::array<float, 2>>(placedClip.GetAddress() + offsetof(ClipCorners, Most)), GPointer<const std::array<float, 2>>(placedClip.GetAddress() + offsetof(ClipCorners, Least)));
        }
        catch (...)
        {
            placingClip = false;
            throw;
        }
        placingClip = false;
        clipAnchor = active.Anchor;
    }

    void HUDPlacement::Begin(bjit::guest::CallFrame& frame)
    {
        const bool flash = frame.GetReturnAddress() == bjit::guest::Address{ FlashBeginReturn };
        frame.CallOriginal();
        // The front end's Flash and the runtime's own passes are interface; the game's
        // other 2D only within the player's HUD.
        if (flash || runtimePass)
        {
            DrawInterface(true);
        }
        const black::Display* const display = black::Display::Get();
        const std::uint32_t width = GameCanvas::GetViewport()[0];
        // The HUD over the whole view; not a split screen's halves.
        const bool native = !flash && !runtimePass;
        const bool placed = native && display && display->Wide && width == display->ViewportWidth;
        placement = { placed ? Centre : -1.f, static_cast<float>(width) };
        const foundry::host::Presentation* const presentation = GetHost().Presentation;
        if (native && playerList != 0 && display && display->Height > 0 && presentation)
        {
            const std::uint32_t height = presentation->GetInterfaceSize()[1];
            if (height > static_cast<std::uint32_t>(display->Height))
            {
                // The HUD keeps its proportions after placement, even on a wide display.
                placement.PixelSize = static_cast<float>(display->Height) / static_cast<float>(height);
            }
        }
    }

    void HUDPlacement::DrawList(bjit::guest::CallFrame& frame)
    {
        const bjit::guest::Address list = frame.GetReturnAddress() == bjit::guest::Address{ PlayerListReturn } ? frame.GetRegister(bjit::guest::Register::ECX) : 0;
        const bjit::guest::Address previous = std::exchange(playerList, list);
        fade = false;
        if (list != 0)
        {
            UpperCaption = {};
            rendered = false;
            covered = false;
            fadeColour = {};
            // Its setup, as a level starts, puts its own panels back.
            black::PlayerHUD::FromList(list)->SetPanelsShown(!panelsReplaced);
            DrawInterface(true);
        }
        frame.CallOriginal();
        playerList = previous;
        reticle = false;
        if (list != 0 && panelsReplaced && black::PlayerHUD::FromList(list)->ShowsPanels() && !IsHidden())
        {
            rendered = true;
            panels = Panels{ .Fade = fadeColour };
        }
        if (list != 0)
        {
            DrawInterface(previous != 0);
        }
        if (list != 0)
        {
            LastCaption.store(rendered && !covered ? UpperCaption : CaptionBounds{}, std::memory_order_relaxed);
            const Clock::time_point until = rendered && !covered ? Clock::now() + ShownFor : Clock::time_point();
            shownUntil.store(until.time_since_epoch().count(), std::memory_order_relaxed);
        }
    }

    void HUDPlacement::DrawItem(bjit::guest::Address address, bjit::guest::Address stack)
    {
        const black::HUDItem& item = *bjit::guest::ToPointer<const black::HUDItem>(address);
        // The title's fade, a rectangle over the whole screen, drawn as an item.
        fade = item.Draw.GetAddress() == black::Draw2D::SolidRectangle.GetAddress();
        if (fade && playerList != 0)
        {
            // The fade's rectangle, its first argument: covering most of the screen, and more
            // opaque than not.
            const GPointer<const FadeRectangle> rectangle(bjit::guest::Load<bjit::guest::Address>(stack));
            const auto [width, height] = GameCanvas::GetViewport();
            if (rectangle && rectangle->Width >= .9f * static_cast<float>(width) && rectangle->Height >= .9f * static_cast<float>(height))
            {
                fadeColour = rectangle->Colour;
                covered = covered || rectangle->Colour[3] > .5f;
            }
        }
        reticle = false;
        if (reticleFound && playerList != 0 && GetReticlePercent() != MostReticlePercent)
        {
            const black::Reticle* const drawn = black::PlayerHUD::FromList(playerList)->GetReticle();
            reticle = drawn && drawn->Draws(item);
        }
        if (placement.Anchor < 0.f)
        {
            return;
        }
        float anchor = Centre;
        if (playerList != 0 && !fade)
        {
            const float middle = *black::PlayerHUD::MiddleHeight;
            for (GPointer<black::HUDComponent> component = black::PlayerHUD::FromList(playerList)->Components; component; component = component->Next)
            {
                if (component->Bounds != item.Bounds)
                {
                    continue;
                }
                anchor = black::PlayerHUD::Anchor(component->Anchor).X;
                // A frame at the middle anchors is as tall as the middle's: drawn from
                // its top, its height scales it.
                if (item.Bounds && item.Bounds->Scale[1] == middle)
                {
                    item.Bounds->Scale[1] = 1.f;
                }
            }
        }
        placement.Anchor = anchor;
    }

    void HUDPlacement::Batch(bjit::guest::CallFrame& frame, Shape shape)
    {
        if (playerList != 0 && !fade && IsHidden())
        {
            return;
        }
        if (playerList != 0 && shape == Shape::Textured)
        {
            rendered = true;
        }
        const Placement active = placement;
        const BatchCall& call = *GPointer<const BatchCall>(frame.GetRegister(bjit::guest::Register::ESP));
        const bool place = active.Anchor >= 0.f && call.Offset;
        const bool sample = active.PixelSize < 1.f && (shape == Shape::Textured || (shape == Shape::Strip && call.Count == 4)) && call.UV;
        const bool caption = playerList && shape == Shape::Textured && CaptionReturn && call.Return == CaptionReturn && call.Offset;
        const bool resize = reticle && shape == Shape::Textured;
        const bool move = place || resize;
        if (call.Count == 0 || (!move && !sample && !caption))
        {
            frame.CallOriginal();
            return;
        }
        if (place)
        {
            PlaceClip(active);
        }
        const std::size_t count = shape == Shape::Strip ? call.Count : std::size_t{ call.Count } * 2;
        const std::span points(GPointer<Point>(frame.GetRegister(bjit::guest::Register::EAX)).Get(), count);
        const std::span<Point> uv = sample ? std::span(call.UV.Get(), count) : std::span<Point>();
        // Nested batches save after the ones they are within.
        const std::size_t first = saved.size();
        saved.reserve(first + uv.size() * 2 + (move ? count * 2 : 0));
        for (const Point& pair : uv)
        {
            saved.push_back(pair[0]);
            saved.push_back(pair[1]);
        }
        if (move)
        {
            for (const Point& point : points)
            {
                saved.push_back(point[0]);
                saved.push_back(point[1]);
            }
        }
        if (sample && shape == Shape::Strip)
        {
            InsetStrip(points.first<4>(), uv.first<4>(), active.PixelSize);
        }
        else
        {
            for (std::size_t i = 0; i < uv.size(); i += 2)
            {
                for (std::size_t axis = 0; axis < 2; ++axis)
                {
                    const float length = std::abs(points[i + 1][axis] - points[i][axis]);
                    InsetEdge(uv[i][axis], uv[i + 1][axis], length, active.PixelSize);
                }
            }
        }
        // After its coordinates are inset for the game's own size, so that the smaller
        // reticle shows the same part of its sprite.
        if (resize)
        {
            const float scale = static_cast<float>(GetReticlePercent()) / static_cast<float>(MostReticlePercent);
            for (std::size_t i = 0; i < count; i += 2)
            {
                Shrink(points.subspan(i).first<2>(), scale);
            }
        }
        if (place)
        {
            const float offset = (*call.Offset)[0];
            for (Point& point : points)
            {
                const float x = point[0] + offset;
                if (IsPlaced(active, x))
                {
                    point[0] = Place(active, x) - offset;
                }
            }
        }
        if (caption)
        {
            // Faded objectives still submit glyphs at zero alpha.
            const GPointer<const std::array<float, 4>> colour(frame.GetRegister(bjit::guest::Register::ECX));
            if (colour && (*colour)[3] > .01f)
                UpperCaption.Include(points, *call.Offset, active.Width);
        }
        const auto restore = [&]
        {
            std::size_t index = first;
            for (Point& pair : uv)
            {
                pair = { saved[index], saved[index + 1] };
                index += 2;
            }
            if (move)
            {
                for (Point& point : points)
                {
                    point = { saved[index], saved[index + 1] };
                    index += 2;
                }
            }
            saved.resize(first);
        };
        try
        {
            frame.CallOriginal();
        }
        catch (...)
        {
            restore();
            throw;
        }
        restore();
    }
}
