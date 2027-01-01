#include <foundry/display/FrameSetup.hpp>

#include <foundry/Logger.hpp>
#include <foundry/black/Display.hpp>
#include <foundry/host/Context.hpp>
#include <foundry/host/d3d/Direct3D.hpp>
#include <foundry/host/render/FrameSurface.hpp>

namespace foundry::display
{
    host::render::DisplayCurve SceneCurve(const black::Display& display) noexcept
    {
        // USA 0x176360 raises normalized input to the power at 0x2AB1EC, then scales by
        // (brightness + 1), the factor at 0x2AB1E8, the display gains in bytes and the fade.
        const float scale = (1.f + display.Brightness) * 2.2f * display.Fade / 255.f;
        const auto& gain = display.GammaGains;
        return { { gain[0] * scale, gain[1] * scale, gain[2] * scale }, 1.2f };
    }

    std::unique_ptr<hooks::OwnedHookGroup> InstallFrameSetup(host::Context& session)
    {
        auto* device = session.Direct3D;
        if (!device || !device->GetFrameSurface())
            return {};
        auto group = std::make_unique<hooks::OwnedHookGroup>(*session.Runner.Machine);
        if (!black::Display::SelectCamera || !group->HookFunction(black::Display::BeginFrame, [device](auto&, GPointer<black::Display> display, std::uint32_t camera)
        {
            black::Display::SelectCamera(display, camera);
            const auto curve = SceneCurve(*display);
            device->RecordFrame([&](auto& surface)
            {
                surface.SetCurve(curve);
            });
        }))
        {
            Logger::Error("graphics: native frame setup unavailable");
            return {};
        }
        return group;
    }
}
