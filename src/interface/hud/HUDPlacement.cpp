#include "HUDPlacement.hpp"
#include "GameCanvas.hpp"
#include "display/RetailDisplay.hpp"
#include "input/keyboard/KeyboardMapping.hpp"
#include "runtime/mods/callbacks/GuestCallSite.hpp"
#include "runtime/mods/callbacks/GuestDispatchHook.hpp"
#include <algorithm>
#include <atomic>
#include <blackout/Context.hpp>
#include <blackout/KeyboardShortcut.hpp>
#include <blackout/RasterLayers.hpp>
#include <blackout/ServiceRef.hpp>
#include <optional>
#include <utility>

namespace presentation
{
    namespace
    {
        using blackout::GPointer;
        using blackout::Padding;

        struct Stage
        {
            static constexpr GPointer<float> Offset{ 0x295DA4 };
            static const GPointer<GPointer<Stage>> Current;
            Padding<0x3710> BeforeScale;
            float ScaleX;
        };

        constexpr GPointer<GPointer<Stage>> Stage::Current{ 0x2D199C };

        struct Frame
        {
            Padding<12> BeforeHeight;
            float Height;
        };

        struct Component
        {
            Padding<4> BeforeFrame;
            GPointer<Frame> Bounds;
            GPointer<Component> Next;
            Padding<4> BeforeAnchor;
            std::uint32_t Anchor;
        };

        struct Item
        {
            static constexpr unsigned DrawItems = 0x21260, AfterCallback = 0x213A0, TitleFade = 0xD71A0;
            Padding<0x40> BeforeFrame;
            GPointer<Frame> Bounds;
        };

        struct PlayerHUD
        {
            struct Anchor
            {
                float X, Y;
            };

            static constexpr GPointer<const Anchor> Anchors{ 0x2AD968 };
            static constexpr GPointer<const float> MiddleHeight{ 0x2AD9BC };
            Padding<0x40> BeforeList;
            Padding<0x60> List;
            GPointer<Component> Components;

            static GPointer<PlayerHUD> fromList(std::uint32_t list)
            {
                return GPointer<PlayerHUD>(list - offsetof(PlayerHUD, List));
            }
        };

        struct Drawing
        {
            static constexpr unsigned Begin = 0xD99A0, End = 0xD3740;
            static constexpr unsigned FlashBegin = 0x121E82, FlashEnd = 0x121EE0, HostReturn = 0xFFFFFFF0;
        };

        static_assert(offsetof(Stage, ScaleX) == 0x3710 && offsetof(PlayerHUD, Components) == 0xA0 && offsetof(Component, Anchor) == 0x10 && offsetof(Item, Bounds) == 0x40);
        std::optional<blackout::ServiceRef<blackout::RasterLayers>> s_Layers;
        blackout::GuestFunction s_Begin{}, s_End{}, s_Items{};
        thread_local SpritePlacement s_Placement{};
        thread_local GPointer<PlayerHUD> s_Player{};
        std::atomic<bool> s_Hidden{};

        void begin(X86Context* cpu, std::uint8_t* base)
        {
            const auto caller = *GPointer<const unsigned>(cpu->esp);
            const auto dimensions = (*s_Layers)->dimensions();
            const auto display = *display::RetailDisplay::Current;
            const float narrow = (4.f / 3.f) / dimensions.Aspect;
            const bool wide = dimensions.Aspect > 1.34f;
            if (display)
            {
                display->Wide = wide;
                display->ViewWidth = std::max(0.4f + 0.6f / narrow, 0.9f / narrow);
                display->Aspect = dimensions.Aspect;
                *Stage::Offset = 320.f * (1.f / narrow - 1.f);
                if (const auto stage = *Stage::Current)
                    stage->ScaleX = display->StageWidth / 640.f * narrow;
            }
            s_Begin(cpu, base);
            const bool flash = caller == Drawing::FlashBegin;
            const bool native = !flash && caller != Drawing::HostReturn;
            if (!native)
                (*s_Layers)->setForeground(true);
            if (flash)
                (*s_Layers)->setOverlay(true);
            const auto width = GameCanvas::viewport()[0];
            s_Placement = { native && wide && display && width == display->ViewportWidth ? 0.5f : -1.f,
                            static_cast<float>(width), narrow,
                            native && dimensions.RenderHeight > 480.f ? 0.5f - 240.f / dimensions.RenderHeight : 0.f };
        }

        void end(X86Context* cpu, std::uint8_t* base)
        {
            const auto caller = *GPointer<const unsigned>(cpu->esp);
            s_Placement = {};
            s_End(cpu, base);
            if (caller == Drawing::FlashEnd)
                (*s_Layers)->setOverlay(false);
            if (caller == Drawing::FlashEnd || caller == Drawing::HostReturn)
                (*s_Layers)->setForeground(false);
        }

        bool item(X86Context& cpu, std::uint32_t callback)
        {
            if (s_Player && s_Hidden && callback != Item::TitleFade)
            {
                cpu.esp += sizeof(std::uint32_t);
                return true;
            }
            const auto frame = GPointer<Item>(cpu.ebx)->Bounds;
            float anchor = .5f;
            for (auto component = s_Player ? s_Player->Components : nullptr; component; component = component->Next)
            {
                if (component->Bounds != frame)
                    continue;
                anchor = PlayerHUD::Anchors[component->Anchor].X;
                if (frame && frame->Height == *PlayerHUD::MiddleHeight)
                    frame->Height = 1.f;
            }
            if (s_Placement.Anchor >= 0.f)
                s_Placement.Anchor = anchor;
            return false;
        }

        void items(X86Context* cpu, std::uint8_t* base)
        {
            mods::GuestCallSite site(Item::AfterCallback, item);
            s_Items(cpu, base);
        }
    }

    void HUDPlacement::drawList(X86Context* cpu, std::uint8_t* base, blackout::GuestFunction original, bool player)
    {
        const auto previous = std::exchange(s_Player, player ? PlayerHUD::fromList(cpu->ecx) : nullptr);
        if (player)
            (*s_Layers)->setForeground(true);
        original(cpu, base);
        if (player)
            (*s_Layers)->setForeground(bool(previous));
        s_Player = previous;
    }

    const SpritePlacement& HUDPlacement::placement()
    {
        return s_Placement;
    }

    bool HUDPlacement::start(const blackout::ModAPI& api)
    {
        static constexpr blackout::KeyboardShortcut s_Shortcut{ [](int key)
        {
            if (!input::KeyboardMapping::operations().matches("hide_hud", key))
                return false;
            s_Hidden = !s_Hidden;
            return true;
        } };
        return s_Layers.emplace(api, blackout::RasterLayersService) && mods::GuestDispatchHook::install() &&
               api.registerHook(Drawing::Begin, begin, &s_Begin) && api.registerHook(Drawing::End, end, &s_End) &&
               api.registerHook(Item::DrawItems, items, &s_Items) &&
               api.publishService("input.keyboard.shortcut.blackout-runtime", &s_Shortcut);
    }

    void HUDPlacement::stop()
    {
        s_Hidden = false;
        s_Layers.reset();
    }
}
