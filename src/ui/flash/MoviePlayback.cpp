#include "MoviePlayback.hpp"
#include "MovieMembers.hpp"
#include "MoviePlayer.hpp"
#include "StageGeometry.hpp"
#include "ui/animation/MovieClock.hpp"
#include <blackout/Context.hpp>
#include <blackout/FrameRepeat.hpp>
#include <blackout/GFunction.hpp>
#include <blackout/MenuDraw.hpp>
#include <blackout/MenuLayoutPass.hpp>
#include <blackout/MenuTimeline.hpp>
#include <blackout/RetailMenuRequest.hpp>
#include <blackout/ServiceRef.hpp>
#include <chrono>

namespace ui
{
    namespace
    {
        using namespace blackout;
        using namespace blackout::movie;

        struct PlayerCode
        {
            static constexpr unsigned Advance = 0x112520, Display = 0x10b400;
            static constexpr unsigned FrontendAdvanceReturn = 0x12462a, FrontendDisplayReturn = 0x121ec6;
            static constexpr GPointer<const unsigned> LastTick{ 0x2ec9c8 };
            static constexpr GFunction<int(unsigned)> ReadInteger{ 0x120840 };
        };

        struct StepCall
        {
            unsigned Return, Milliseconds;
        };

        struct MovieTime
        {
            Padding<0x30> BeforeRemainder;
            unsigned Remainder;
        };

        static_assert(offsetof(MovieTime, Remainder) == 0x30);
        using Movies = GPointer<const ClipHandle>;

        ClipHandle firstMovie(Movies movies)
        {
            const auto head = movies ? *movies : ClipHandle{};
            const auto first = head ? head->Next : ClipHandle{};
            return clipType(first) == MovieType ? first : ClipHandle{};
        }

        unsigned duration(ClipHandle clip)
        {
            const auto sprite = character(clip);
            return sprite ? sprite->FrameMilliseconds : 0;
        }

        MenuTimeline timeline(X86Context& cpu)
        {
            const GPointer<const retail::MenuRequest> page(cpu.ebp);
            const auto player = *MoviePlayer::Current;
            const bool running = page && page->PageState == 2 && *MoviePlayer::Ready == 1 && player;
            return { cpu, page.address(), running ? duration(firstMovie(player->Movies)) : 0, running ? page->Page : nullptr,
                     running && page->Requested != 0, []
            {
                return MoviePlayer::level(4).address();
            }, MovieMembers::get, [](unsigned page)
            {
                return GPointer<const retail::MenuRequest>(page)->Leaving;
            }, [](X86Context&, unsigned page, const char* field)
            {
                const auto key = MovieMembers::literal(field);
                return key ? PlayerCode::ReadInteger.withRegisters({ { GuestRegister::EAX, 4 }, { GuestRegister::ECX, key.address() } }, page) : 0;
            }, [](X86Context&, unsigned milliseconds)
            {
                GFunction<void(unsigned)>{ PlayerCode::Advance }(milliseconds);
            } };
        }
    }

    const blackout::ModAPI* MoviePlayback::s_API{};
    blackout::GuestFunction MoviePlayback::s_Step{}, MoviePlayback::s_Draw{};

    bool MoviePlayback::start(const blackout::ModAPI& api)
    {
        s_API = &api;
        return api.registerHook(PlayerCode::Advance, step, &s_Step) && api.registerHook(PlayerCode::Display, draw, &s_Draw);
    }

    blackout::MenuFrame MoviePlayback::frame(X86Context& cpu, unsigned root, unsigned main)
    {
        return { cpu, root, main, MovieMembers::get, MovieMembers::set, MovieMembers::duplicate,
                 [](X86Context&, unsigned clip)
        {
            return StageGeometry::parentBounds(ClipHandle(clip));
        },
                 [](X86Context&, unsigned clip, float* bounds, bool ignoreSelf)
        {
            return StageGeometry::stageBounds(ClipHandle(clip), bounds, ignoreSelf);
        } };
    }

    void MoviePlayback::step(X86Context* cpu, std::uint8_t* base)
    {
        const ServiceRef<MenuTimelineProvider> timing(*s_API, MenuTimelineService);
        const GPointer<StepCall> call(cpu->esp);
        const auto milliseconds = call->Milliseconds;
        if (timing && call->Return == PlayerCode::FrontendAdvanceReturn)
        {
            auto scratch = *cpu;
            call->Milliseconds = timing->advance(timeline(scratch), MovieClock::instance().milliseconds());
        }
        s_Step(cpu, base);
        call->Milliseconds = milliseconds;
        const auto root = MoviePlayer::level(4);
        auto scratch = *cpu;
        if (const auto main = MovieMembers::get(scratch, root.address(), "Main"))
        {
            const auto scene = frame(scratch, root.address(), main);
            if (timing)
                timing->place(scene);
            if (const ServiceRef<MenuFrameProvider> layout(*s_API, MenuFrameService); layout)
                layout->layout(scene, {});
        }
    }

    // Between one page's movie and the next the menu has nothing to draw while the next loads, which would flash what is
    // behind it. The page before stays on screen until the next is there, or too long to be a change of page.
    void MoviePlayback::bridge(ClipHandle page)
    {
        using Clock = std::chrono::steady_clock;
        constexpr auto longest = std::chrono::milliseconds(500);
        static Clock::time_point s_Shown{};
        const auto frontend = *retail::MenuRequest::Current;
        if (!frontend || !frontend->Page[0])
            s_Shown = {};
        else if (page)
            s_Shown = Clock::now();
        else if (Clock::now() - s_Shown < longest)
            if (const ServiceRef<FrameRepeat> host(*s_API, FrameRepeatService); host)
                host->repeat();
    }

    void MoviePlayback::draw(X86Context* cpu, std::uint8_t* base)
    {
        if (*GPointer<const unsigned>(cpu->esp) != PlayerCode::FrontendDisplayReturn)
            return s_Draw(cpu, base);
        const auto page = MoviePlayer::level(4);
        if (const ServiceRef<MenuLayoutPass> layout(*s_API, MenuLayoutPassService); page && layout && layout->pending())
        {
            auto scratch = *cpu;
            if (const auto main = MovieMembers::get(scratch, page.address(), "Main"))
                layout->commit(frame(scratch, page.address(), main));
        }
        bridge(page);
        const ServiceRef<MenuDrawProvider> interpolation(*s_API, MenuDrawService);
        if (!interpolation)
            return s_Draw(cpu, base);
        const auto first = firstMovie(*GPointer<Movies>(cpu->ecx));
        const auto frontend = *retail::MenuRequest::Current;
        const bool menu = frontend && frontend->Page[0];
        const auto loading = menu ? ClipHandle{} : MoviePlayer::level(5);
        const auto root = loading ? loading : (page ? page : (menu ? first : ClipHandle{}));
        const auto timer = first && first->Data && first->Data.address() != NoData ? GPointer<const MovieTime>(first->Data.address()) : GPointer<const MovieTime>{};
        interpolation->begin({ root.address(), menu ? first.address() : 0, *PlayerCode::LastTick, duration(first), timer ? timer->Remainder : 0, [](unsigned)
        {
            return false;
        } });

        struct DrawPass
        {
            const MenuDrawProvider& Provider;

            ~DrawPass()
            {
                Provider.end();
            }
        } pass{ *interpolation };

        s_Draw(cpu, base);
    }
}
