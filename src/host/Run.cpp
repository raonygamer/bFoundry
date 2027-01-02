#include <foundry/host/Run.hpp>

#include <foundry/host/InputControl.hpp>
#include <foundry/host/PresentationControl.hpp>
#include <foundry/host/SoundControl.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/graphics/Shader.hpp>
#include <foundry/host/apu/Mixer.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/dsound/DirectSound.hpp>
#include <foundry/host/game/Revision.hpp>
#include <foundry/host/nv2a/GPU.hpp>
#include <foundry/host/nv2a/GPUThread.hpp>
#include <foundry/host/platform/AudioOutput.hpp>
#include <foundry/host/platform/Gamepads.hpp>
#include <foundry/host/platform/Paths.hpp>
#include <foundry/host/platform/Window.hpp>
#include <foundry/host/render/FrameSurface.hpp>
#include <foundry/host/render/RendererFactory.hpp>
#include <foundry/host/xinput/XInput.hpp>

#include <runner/Log.hpp>
#include <runner/platform/ThreadName.hpp>
#include <runner/runtime/RuntimePackage.hpp>

#include <bjit/Magnum.hpp>
#include <bjit/guest/Machine.hpp>
#include <bkrnl/Kernel.hpp>

#include <cstdlib>
#include <format>
#include <optional>
#include <string_view>
#include <thread>
#include <utility>

namespace
{
    /// Maps a guest stop to a diagnostic label.
    ///
    /// @param reason Reason reported by the machine.
    /// @return A static label or `unknown`.
    constexpr const char* ReasonName(bjit::guest::StopReason reason)
    {
        switch (reason)
        {
        case bjit::guest::StopReason::None:
            return "none";
        case bjit::guest::StopReason::Fault:
            return "fault";
        case bjit::guest::StopReason::UnsupportedInstruction:
            return "unsupported instruction";
        case bjit::guest::StopReason::UndecodableInstruction:
            return "undecodable instruction";
        case bjit::guest::StopReason::KernelCall:
            return "kernel call";
        case bjit::guest::StopReason::InvalidTarget:
            return "jump outside loaded code";
        case bjit::guest::StopReason::ThreadExit:
            return "thread exit";
        case bjit::guest::StopReason::Terminated:
            return "terminated";
        }
        return "unknown";
    }

    /// Logs a stopped thread's registers and any fault or unresolved kernel call.
    ///
    /// @param stop Final guest state reported by the translator.
    void PrintStop(const bjit::guest::StopInfo& stop)
    {
        std::string detail;
        if (stop.Reason == bjit::guest::StopReason::KernelCall)
        {
            const std::string_view name = bkrnl::ExportName(stop.KernelOrdinal);
            detail = std::format(", ordinal {} ({})", stop.KernelOrdinal, name.empty() ? "unknown" : name);
        }
        else if (stop.Reason == bjit::guest::StopReason::Fault)
        {
            detail = std::format(", fault at {:#010x}", stop.FaultAddress);
        }
        const bjit::guest::RegisterState& r = stop.Registers;
        runner::LogLine("title: stopped: {}{}, thread {}, eip {:#010x} {}", ReasonName(stop.Reason), detail, stop.Thread, r.EIP, stop.Instruction);
        runner::LogLine("title: eax {:08x} ecx {:08x} edx {:08x} ebx {:08x}", r.EAX, r.ECX, r.EDX, r.EBX);
        runner::LogLine("title: esp {:08x} ebp {:08x} esi {:08x} edi {:08x}", r.ESP, r.EBP, r.ESI, r.EDI);
    }
}

namespace foundry::host
{
    namespace
    {
        /// Load presentation modules once, before the title can record its first frame.
        /// @param renderer Device owning the modules for this session.
        /// @param surface Native scene receiving canvas draws, if active.
        /// @param shaders Runtime package shader directory.
        /// @param debugging Whether the debugger can draw independently while the title is stopped.
        /// @return False if a required module could not be loaded.
        bool InstallOutputShaders(render::Renderer& renderer, render::FrameSurface* surface, const runner::package::Path& shaders, bool debugging)
        {
            using render::ShaderStage;
            const auto display = graphics::LoadShader(renderer, ShaderStage::Vertex, shaders / "Display.vert.spv");
            const auto filter = graphics::LoadShader(renderer, ShaderStage::Fragment, shaders / "Display.frag.spv");
            if (!display || !filter)
            {
                runner::LogLine("graphics: missing display shaders");
                return false;
            }
            renderer.SetColourFilter(display, filter);
            if (surface)
            {
                const auto depth = graphics::LoadShader(renderer, ShaderStage::Fragment, shaders / "ScaleDepth.frag.spv");
                if (!depth)
                {
                    runner::LogLine("graphics: missing depth resampling shader");
                    return false;
                }
                surface->SetDepthShader(depth);
                surface->SetFilterVertex(display);
            }
            if (renderer.GetCapabilities().HDROutput)
            {
                const auto encoder = graphics::LoadShader(renderer, ShaderStage::Fragment, shaders / "HDR10.frag.spv");
                if (encoder)
                    renderer.SetHDREncoder(display, encoder);
                else
                    runner::LogLine("graphics: HDR10 shader unavailable, using SDR");
            }
            if (surface || debugging)
            {
                const auto vertex = graphics::LoadShader(renderer, ShaderStage::Vertex, shaders / "Overlay.vert.spv");
                const auto fragment = graphics::LoadShader(renderer, ShaderStage::Fragment, shaders / "Overlay.frag.spv");
                if (!vertex || !fragment)
                {
                    runner::LogLine("graphics: missing overlay shaders");
                    return false;
                }
                if (surface)
                    surface->SetImageShaders(vertex, fragment);
                if (debugging)
                    renderer.SetDirectShaders(vertex, fragment);
            }
            return true;
        }
    }

    int Run(runner::Context& core, Options options, mods::Manifest manifest)
    {
        return Run(core, LaunchOptions{ options }, std::move(manifest));
    }

    int Run(runner::Context& core, LaunchOptions options, mods::Manifest manifest)
    {
        auto& machine = *core.Machine;
        auto& kernel = *core.Kernel;
        const auto& startup = core.Startup;
        const auto revision = game::Identify(*machine.GetExecutable());
        if (!revision)
        {
            runner::LogLine("bFoundry: {}: expected a USA or European release of BLACK", startup.Options.Game.string());
            return EXIT_FAILURE;
        }
        Context session = { core, options, *revision };
        const Scope scope(session);
        detail::InitializeLog("runtime", core.Log);
        runner::LogLine("title: BLACK {}", *revision == Revision::USA ? "USA" : "Europe");
        const bool paced = !options.Uncapped;
        // Twice the console's 640x480 to start with; the image scales to the window.
        const auto window = options.Headless ? nullptr : platform::Window::Create("bRunner", { 1280, 960 });
        session.Window = window.get();
        const bool threaded = options.GPUThreads >= (options.NativeRenderer ? 1u : 2u);
        if (options.Headless)
            runner::LogLine("headless: null renderer, silent mixer, no local input devices");
        const auto renderer = options.Headless ? std::make_unique<render::Renderer>(render::CreateNullBackend(), false)
                                               : render::CreateRenderer(window.get(), paced, threaded);
        session.Renderer = renderer.get();
        // Choose one owner for every frame before initializing any XDK bindings. The recorder
        // outlives the title, its graphics producers and their last queued resources.
        std::unique_ptr<render::FrameSurface> surface;
        std::unique_ptr<nv2a::GPU> gpu;
        std::unique_ptr<nv2a::GPUThread> gpuThread;
        if (options.NativeRenderer)
        {
            runner::LogLine("graphics: native renderer, {} playback", threaded ? "threaded" : "synchronous");
            surface = std::make_unique<render::FrameSurface>(*renderer);
        }
        else
        {
            runner::LogLine("graphics: NV2A, {} graphics threads", options.GPUThreads);
            gpu = std::make_unique<nv2a::GPU>(*renderer, platform::GetCacheDirectory());
            gpuThread = std::make_unique<nv2a::GPUThread>(*gpu, options.GPUThreads >= 1);
            session.GPU = gpu.get();
            session.GPUThread = gpuThread.get();
        }
        if (renderer->GetCapabilities().Backend != render::BackendKind::Null &&
            !InstallOutputShaders(*renderer, surface.get(), startup.Package.Directory / "assets" / "shaders", machine.GetDebugger() != nullptr))
        {
            return EXIT_FAILURE;
        }
        // The output opens first: the console's audio setting reports its speakers.
        apu::Mixer mixer;
        session.Mixer = &mixer;
        const auto audio = options.Headless ? platform::AudioOutput::Silent(mixer) : platform::AudioOutput::Open(mixer);
        session.AudioOutput = audio.get();
        mixer.SetSurround(audio->GetChannels() >= apu::SpeakerCount);
        // Opened on the main thread, whose event loop keeps the controllers current.
        const auto gamepads = options.Headless ? nullptr : platform::Gamepads::Open();
        session.Gamepads = gamepads.get();
        kernel.SetSpeakers(mixer.IsSurround() ? bkrnl::SpeakerLayout::Surround : bkrnl::SpeakerLayout::Stereo);
        // A widescreen TV shows the console's picture, whatever its pixels, at 16:9, as the
        // titles that heed its setting draw for.
        const float displayAspect = startup.Options.Widescreen ? 16.f / 9.f : 4.f / 3.f;
        renderer->SetDisplayAspect(displayAspect);
        if (window)
        {
            window->SetPictureAspect(displayAspect);
        }
        // Once the kernel has laid out the console's memory. Untracked, textures are
        // checked by their contents and vertices streamed, as hosts without tracking do.
        if (gpu && options.WriteTracking)
        {
            gpu->WatchWrites(machine);
        }
        // Declared after the kernel, so that it stops the title before the kernel goes.
        const auto output = surface ? d3d::Output(*surface) : d3d::Output(*gpuThread);
        d3d::Direct3D direct3D(machine, kernel, output, paced);
        session.Direct3D = &direct3D;
        dsound::DirectSound directSound(machine, kernel, mixer);
        session.DirectSound = &directSound;
        xinput::XInput xinput(machine, kernel, gamepads.get());
        session.XInput = &xinput;
        InputControl input(window.get(), gamepads.get(), xinput);
        session.Input = &input;
        SoundControl sound(mixer, *audio, kernel);
        session.Sound = &sound;
        PresentationControl presentation(machine, window.get(), *renderer, gpu.get(), *audio, direct3D, !paced, options.Headless);
        session.Presentation = &presentation;
        // Mods and callbacks stop while the services they borrow are still alive.
        Runtime runtime(session, startup.Options.Mods, startup.Package.Directory, std::move(manifest), options.Cheats);
        const bool frameTime = runtime.UsesFrameTime();
        // With the game's clock following the frames' time, frames wait for the display
        // rather than for the console's presentation interval.
        direct3D.SetPaced(paced && !frameTime);
        runner::LogLine("timing: {}", frameTime ? "game clock per frame, display-paced" : "console frame rate");
        if (auto started = kernel.Start(); !started)
        {
            runner::LogLine("bFoundry: {}", started.error().Message);
            return EXIT_FAILURE;
        }
        if (window)
        {
            window->SetTitle(std::format("bRunner - BLACK ({})", *revision == Revision::USA ? "USA" : "Europe"));
        }
        // The title runs on threads of its own; the main thread serves the window until the
        // title stops or the user closes it.
        std::optional<bjit::Result<bjit::guest::StopInfo>> stop;
        if (window)
        {
            std::thread waiter([&]
            {
                runner::platform::NameThisThread("Stop Waiter");
                stop = machine.WaitForStop();
                window->Stop();
            });
            if (window->Run())
            {
                // A title held in the background would not reach its next stop.
                presentation.Release();
                machine.RequestStop();
            }
            waiter.join();
        }
        else
        {
            stop = machine.WaitForStop();
        }
        // Runtime destructors can still enter the guest on this thread, after the event
        // loop and the last opportunity to resume a breakpoint have gone.
        if (auto* debugger = machine.GetDebugger())
        {
            debugger->Close();
        }
        if (!*stop)
        {
            runner::LogLine("bFoundry: {}", stop->error().Message);
            return EXIT_FAILURE;
        }
        PrintStop(**stop);
        if (bjit::magnum::GetMode() != bjit::magnum::Mode::Off)
        {
            const bjit::magnum::Statistics magnum = bjit::magnum::GetStatistics();
            runner::LogLine("magnum: stores stashed {}, loads rebuilt {}", magnum.StashedStores, magnum.RebuiltLoads);
        }
        return EXIT_SUCCESS;
    }
}
