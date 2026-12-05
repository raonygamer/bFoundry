#pragma once

#include <blackout/game/Address.hpp>

#include <bjit/Memory.hpp>
#include <blackout/Padding.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

// BLACK's front end and its film player (USA default.xbe), as far as bRunner uses them.
namespace blackout::fixes::layout
{
    using bjit::Address;

    // A playing film's decoder, which shows a frame each FrameLength of its clock and steps
    // the clock by ClockStep each update (0x206180). Both are the game's when the film
    // starts.
    struct FilmMovie
    {
        Padding<0x54> Unknown0;
        float FrameLength;
        float FrameTimestamp;
        float ClockStep;
    };

    static_assert(offsetof(FilmMovie, FrameLength) == 0x54 && offsetof(FilmMovie, ClockStep) == 0x5C);

    // The player of the front end's films: the logos, the attract loop, the menus'
    // backgrounds and the cinematics between missions.
    struct FilmPlayer
    {
        // The playing film's decoder, if any.
        bjit::Pointer32<FilmMovie> Movie;
        Padding<0x84 - 0x4> Unknown4;
        // The film's file name, which 0x1F3640 copies in.
        char Name[8];
        Padding<0x1A8 - 0x8C> Unknown8C;
        // From 2 to 0x1C while a film plays (0x209D40, 0x1F3600); 0x37 once it is done.
        // From 4 on, its decoder runs.
        std::uint32_t State;
        Padding<0x1B9 - 0x1AC> Unknown1AC;
        // Ends the playing film, as a press does (0x1F3688).
        std::uint8_t Skip;
    };

    static_assert(offsetof(FilmPlayer, Name) == 0x84);
    static_assert(offsetof(FilmPlayer, State) == 0x1A8);
    static_assert(offsetof(FilmPlayer, Skip) == 0x1B9);

    // What the player pressed, as the front end's input read at 0x118B70 leaves it for its
    // pages.
    enum class MenuInput : std::uint32_t
    {
        None = 0,
        Up = 1,
        Down = 2,
        Left = 3,
        Right = 4,
        Confirm = 5,
        Back = 6,
    };

    // The front end: its films, and the Flash page its menus show.
    struct FrontEnd
    {
        // PageState of a page that runs: loaded, and not in a transition.
        static constexpr std::uint32_t RunningPage = 2;
        // Leaving while the page's movie plays out to its last frame.
        static constexpr std::uint32_t PlayingOut = 2;
        // The front end, while the game is in it: null in a mission.
        static constexpr game::Address Current = { 0x002D199C };

        Padding<0x4C> Unknown0;
        // Updated by the front end's update at 0x20F0DE, which then reads its state
        // (0x20F0E6, as FrontEnd + 0x1F4).
        FilmPlayer Films;
        Padding<0x20C - 0x4C - sizeof(FilmPlayer)> Unknown208;
        // The film playing: an index into FilmTable.
        std::uint32_t Film;
        Padding<0x374 - 0x210> Unknown210;
        // Nonzero while a call a page's script made to the front end waits to be handled,
        // as the virtual keyboard's UpdateString makes.
        std::uint32_t CallPending;
        Padding<0x44C - 0x378> Unknown378;
        // This frame's press, which the update at 0x124330 reads into the page after the
        // input read; None once taken.
        MenuInput Input;
        // Nonzero while a page waits for a press to start, as the title screen does.
        std::uint32_t WaitingForStart;
        std::uint8_t InputEnabled;
        // Set while a press is held off, as between pages.
        std::uint8_t InputHeldOff;
        Padding<0x3710 - 0x456> Unknown456;
        // The page's stage in the frame's pixels per stage unit.
        float StageScaleX;
        float StageScaleY;
        Padding<0x381C - 0x3718> Unknown3718;
        std::uint32_t PageState;
        // The page asked for, once Requested is 1.
        char TargetPage[32];
        // The page shown: its movie's name, as "OptionsMenuXbox".
        char Page[32];
        Padding<0x3884 - 0x3860> Unknown3860;
        // 1 while a transition to TargetPage is asked for (read at 0x124374).
        std::uint32_t Requested;
        Padding<4> Unknown3888;
        // Nonzero while the page shown goes out.
        std::uint32_t Leaving;
        Padding<0x390F - 0x3890> Unknown3890;
        // Nonzero once the front end has started (read at 0x124358).
        std::uint8_t Ready;

        static FrontEnd* current() noexcept
        {
            const auto frontEnd = bjit::load<Address>(Current);
            return frontEnd != 0 ? bjit::toPointer<FrontEnd>(frontEnd) : nullptr;
        }

        std::string_view page() const noexcept
        {
            return std::string_view(Page, strnlen(Page, sizeof(Page)));
        }

        std::string_view requested() const noexcept
        {
            return Requested == 1 ? std::string_view(TargetPage, strnlen(TargetPage, sizeof(TargetPage))) : std::string_view();
        }

        bool takesInput() const noexcept
        {
            return Ready && InputEnabled && !InputHeldOff;
        }

        // Asks for a transition to page, as the page's own scripts do.
        bool open(std::string_view page) noexcept
        {
            if (page.empty() || page.size() >= sizeof(TargetPage))
            {
                return false;
            }
            page.copy(TargetPage, page.size());
            TargetPage[page.size()] = '\0';
            Requested = 1;
            return true;
        }
    };

    static_assert(offsetof(FrontEnd, Films) == 0x4C);
    static_assert(offsetof(FrontEnd, Films) + offsetof(FilmPlayer, State) == 0x1F4);
    static_assert(offsetof(FrontEnd, Film) == 0x20C);
    static_assert(offsetof(FrontEnd, CallPending) == 0x374);
    static_assert(offsetof(FrontEnd, Input) == 0x44C && offsetof(FrontEnd, WaitingForStart) == 0x450 && offsetof(FrontEnd, InputHeldOff) == 0x455);
    static_assert(offsetof(FrontEnd, StageScaleX) == 0x3710 && offsetof(FrontEnd, StageScaleY) == 0x3714);
    static_assert(offsetof(FrontEnd, PageState) == 0x381C && offsetof(FrontEnd, Page) == 0x3840);
    static_assert(offsetof(FrontEnd, Requested) == 0x3884 && offsetof(FrontEnd, Leaving) == 0x388C);
    static_assert(offsetof(FrontEnd, Ready) == 0x390F);

    // An entry of the film table: whether the film is a menu's looping background, and the
    // format of its file name, as "LO_%s_%s" for the logos.
    struct FilmEntry
    {
        std::uint8_t Background;
        Padding<3> Unknown1;
        bjit::Pointer32<const char> NameFormat;
        std::uint32_t Index;
    };

    static_assert(sizeof(FilmEntry) == 12);

    inline constexpr game::Address FilmTable = { 0x0029D9C8 };
    inline constexpr std::uint32_t FilmCount = 26;
}
