#pragma once

#include <foundry/host/Options.hpp>

#include <runner/Context.hpp>

#include <bjit/guest/Memory.hpp>

#include <cstdint>

namespace foundry::host
{
    class Input;
    class Presentation;
    class Sound;

    namespace apu
    {
        class Mixer;
    }

    namespace d3d
    {
        class Direct3D;
    }

    /// Replacements for the title's DirectSound library entry points.
    namespace dsound
    {
        class DirectSound;
    }

    /// Decoding and drawing of the title's GPU state.
    namespace nv2a
    {
        class GPU;
        class GPUThread;
    }

    /// Host window, input and audio services.
    namespace platform
    {
        class AudioOutput;
        class Gamepads;
        class Window;
    }

    /// Portable drawing operations and their backend implementations.
    namespace render
    {
        class Renderer;
    }

    /// Console controller ports and XDK input calls.
    namespace xinput
    {
        class XInput;
    }

    /// A release of BLACK.
    ///
    /// BLACK shipped twice, in the USA and in Europe, with nearly the same executable. bRunner
    /// and its modules name the game's functions and data by their addresses in the USA
    /// release, which ReleaseAddress maps to the release being run.
    enum class Revision : std::uint32_t
    {
        USA,    ///< The USA release, whose addresses bRunner and its modules name.
        Europe, ///< The European release.
    };

    /// Where a release has what the USA release has at an address.
    ///
    /// @param release The release being run.
    /// @param address An address in the USA release.
    /// @return Where @p release has the code or data at @p address; @p address itself for the
    ///         USA release, and for addresses outside the moved ranges.
    /// @note The European release has the same code and data, moved: the game's code by 0x30
    ///       from 0x118460, past a few front-end functions it changed, and each other section
    ///       with the section, by 0x20, up to 0x587A28. It reorders some of the game's vtables
    ///       in .rdata (0x284290 to 0x285700) and changes the code of a few functions
    ///       (0x118390 to 0x118460, 0x11A2C0, 0x11BAF0 and the language's setup at 0x1F8100);
    ///       nothing named is there.
    constexpr bjit::guest::Address ReleaseAddress(Revision release, bjit::guest::Address address) noexcept
    {
        constexpr bjit::guest::Address CodeMoves = 0x00118460;
        constexpr bjit::guest::Address CodeEnd = 0x00217FAC;
        constexpr bjit::guest::Address SectionsEnd = 0x00587A28;
        if (release == Revision::USA)
        {
            return address;
        }
        if (address >= CodeMoves && address < CodeEnd)
        {
            return address + 0x30;
        }
        if (address >= CodeEnd && address < SectionsEnd)
        {
            return address + 0x20;
        }
        return address;
    }

    /// BLACK-specific resources borrowed by mods while this session is running.
    /// All service pointers expire when the runtime stops.
    struct Context
    {
        runner::Context& Runner;                      ///< Core services shared with the runtime.
        host::Options Options;                        ///< Title and platform options.
        Revision Release;                             ///< Revision selected from the loaded executable.
        platform::Window* Window = nullptr;           ///< The window the title is shown in.
        render::Renderer* Renderer = nullptr;         ///< What draws the title's frames.
        nv2a::GPU* GPU = nullptr;                     ///< The NV2A layer, over Renderer.
        nv2a::GPUThread* GPUThread = nullptr;         ///< Hands the NV2A layer its work.
        apu::Mixer* Mixer = nullptr;                  ///< The console's audio processor.
        platform::AudioOutput* AudioOutput = nullptr; ///< Where Mixer's sound plays.
        platform::Gamepads* Gamepads = nullptr;       ///< The system's game controllers.
        d3d::Direct3D* Direct3D = nullptr;            ///< What replaces the title's Direct3D.
        dsound::DirectSound* DirectSound = nullptr;   ///< What replaces its DirectSound.
        xinput::XInput* XInput = nullptr;             ///< What replaces its XInput.
        /// How the title is shown, which modules may change: public, in Presentation.hpp.
        host::Presentation* Presentation = nullptr;
        /// The keyboard, the mouse and the controllers as the title reads them: public, in
        /// Input.hpp.
        host::Input* Input = nullptr;
        /// How the title's sound plays, which modules may change: public, in Sound.hpp.
        host::Sound* Sound = nullptr;

        /// Where the release being run has what the USA release has at an address.
        ///
        /// @param address An address in the USA release.
        /// @return Its counterpart in Release.
        /// @see ReleaseAddress
        bjit::guest::Address Address(bjit::guest::Address address) const noexcept
        {
            return ReleaseAddress(Release, address);
        }
    };
}
