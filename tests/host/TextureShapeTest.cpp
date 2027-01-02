#include "Check.hpp"

#include <foundry/display/MaterialImages.hpp>
#include <foundry/host/d3d/SurfaceShape.hpp>
#include <foundry/host/render/null/NullRenderer.hpp>

#include <cstring>

namespace foundry::host::tests
{
    namespace
    {
        /// Snapshot the last upload without a graphics device.
        struct ImageRecorder final : render::NullRenderer
        {
            render::Capabilities Features = render::NullRenderer::GetCapabilities(); ///< Device features under test.
            std::uint32_t Uploads = 0;                                               ///< Total recorded levels.
            std::uint32_t Pitch = 0;                                                 ///< Bytes per row or block row.
            std::uint32_t Pixel = 0;                                                 ///< First pixel or block word.

            /// @return Configured format capabilities.
            const render::Capabilities& GetCapabilities() const noexcept override
            {
                return Features;
            }

            /// @param bytes Complete level.
            /// @param pitch Source row stride.
            void UpdateTexture(render::TextureHandle, std::uint32_t, std::uint32_t, std::span<const std::byte> bytes, std::uint32_t pitch) override
            {
                ++Uploads;
                Pitch = pitch;
                std::memcpy(&Pixel, bytes.data(), sizeof(Pixel));
            }
        };

        /// The last 2 by 2 level of this BC1 texture still consumes a full block.
        const TestCase Blocks("Compressed mip uploads preserve blocks or decode on unsupported devices", []
        {
            const auto shape = texture::Shape::FromFormat(0x02220C20);
            RUNNER_CHECK(shape && shape->TotalBytes == 16);
            if (!shape)
                return;
            std::array<std::byte, 16> bytes = {};
            bytes[9] = std::byte{ 0xf8 };
            for (bool native : { false, true })
            {
                auto device = std::make_unique<ImageRecorder>();
                auto& record = *device;
                record.Features.BlockCompression = native;
                render::Renderer recorder(std::move(device), false);
                const auto description = shape->Describe(recorder.GetCapabilities(), 0);
                RUNNER_CHECK(description.PixelFormat == (native ? render::Format::BC1 : render::Format::BGRA8));
                const auto image = recorder.CreateTexture(description);
                std::vector<std::uint32_t> scratch;
                RUNNER_CHECK(!shape->Upload(recorder, image, std::span(bytes).first(15), {}, scratch));
                RUNNER_CHECK(record.Uploads == 0);
                RUNNER_CHECK(shape->Upload(recorder, image, bytes, {}, scratch));
                RUNNER_CHECK(record.Uploads == 2 && record.Pitch == 8);
                RUNNER_CHECK(record.Pixel == (native ? 0xf800u : 0xffff0000u));
                RUNNER_CHECK(scratch.empty() == native);
                recorder.DestroyTexture(image);
            }
        });

        /// Packed dimensions from the two opening film surfaces at USA 0x121A90.
        const TestCase Linear("Linear BGRA images retain padded pitch and bypass pixel conversion", []
        {
            constexpr auto Film = d3d::SurfaceShape::Linear(0x271DF27F);
            static_assert(Film.Width == 640 && Film.Height == 480 && Film.Pitch == 2560 && Film.Pack() == 0x271DF27F);
            constexpr std::uint32_t Format = 0x11229;
            RUNNER_CHECK(!texture::Shape::FromFormat(Format, { 17, 2 }, 64));
            const auto shape = texture::Shape::FromFormat(Format, { 13, 2 }, 64);
            RUNNER_CHECK(shape && shape->TotalBytes == 128);
            if (!shape)
                return;
            std::array<std::uint32_t, 32> pixels = { 0x7F123456 };
            for (bool threaded : { false, true })
            {
                auto device = std::make_unique<ImageRecorder>();
                auto& record = *device;
                render::Renderer recorder(std::move(device), threaded);
                const auto image = recorder.CreateTexture(shape->Describe(recorder.GetCapabilities(), 0));
                std::vector<std::uint32_t> scratch;
                const auto bytes = std::as_bytes(std::span(pixels));
                RUNNER_CHECK(!shape->Upload(recorder, image, bytes.first(127), {}, scratch));
                RUNNER_CHECK(shape->Upload(recorder, image, bytes, {}, scratch) && scratch.empty());
                pixels[0] = 0;
                recorder.DestroyTexture(image);
                recorder.Finish();
                RUNNER_CHECK(record.Uploads == 1 && record.Pixel == 0x7F123456 && record.Pitch == 64);
                pixels[0] = 0x7F123456;
            }
        });

        /// Row lengths in a direct upload must be representable in whole texels.
        const TestCase OddPitch("Linear BGRA rows with partial texel padding are repacked", []
        {
            const auto shape = texture::Shape::FromFormat(0x11229, { 1, 2 }, 5);
            RUNNER_CHECK(shape);
            if (!shape)
                return;
            auto device = std::make_unique<ImageRecorder>();
            auto& record = *device;
            render::Renderer recorder(std::move(device), false);
            const auto image = recorder.CreateTexture(shape->Describe(recorder.GetCapabilities(), 0));
            std::vector<std::uint32_t> scratch;
            std::array<std::byte, 10> bytes = {};
            bytes[5] = std::byte{ 0xA0 };
            RUNNER_CHECK(shape->Upload(recorder, image, bytes, {}, scratch));
            RUNNER_CHECK(record.Uploads == 1 && record.Pitch == 4 && scratch.size() == 2 && scratch[1] == 0xA0);
            recorder.DestroyTexture(image);
        });

        /// The palette can change independently of the indexed pixels.
        const TestCase Materials("Material images follow palette writes, reuse and retirement", []
        {
            bjit::guest::Machine machine;
            constexpr auto Base = support::MemoryWatch::PhysicalWindow;
            constexpr auto Size = support::MemoryWatch::PhysicalSize;
            if (machine.ReserveMemory(Base, Base + Size, Size) != Base || !machine.CommitMemory(Base, 4096))
            {
                RUNNER_CHECK(false);
                return;
            }
            auto device = std::make_unique<ImageRecorder>();
            auto& record = *device;
            render::Renderer recorder(std::move(device), false);
            const auto target = recorder.CreateTarget({ .Size = { 8, 8 } });
            support::MemoryWatch watch;
            display::MaterialImages images(recorder, watch);
            struct Fixture
            {
                black::DrawTexture Image;
                black::DrawPalette Palette;
                black::DrawPalette Alternate;
                std::array<std::uint32_t, 64> Pixels;
                std::array<std::uint32_t, 256> Colors;
                std::array<std::uint32_t, 256> OtherColors;
                std::array<std::uint32_t, 4> Mask;
            };
            static_assert(sizeof(Fixture) <= 4096 - sizeof(d3d::layout::Texture));
            auto& fixture = *GPointer<Fixture>(Base);
            const auto image = GPointer<black::DrawTexture>::Of(&fixture.Image);
            image->Header.Common = d3d::layout::Texture::TypeTexture;
            image->Header.Format = 0x02210B20;
            image->Header.Data = offsetof(Fixture, Pixels);
            image->Count = 1;
            const auto palette = GPointer<black::DrawPalette>::Of(&fixture.Palette);
            image->Palettes[0] = palette;
            palette->Common = 0x30001;
            palette->Data = offsetof(Fixture, Colors);
            fixture.Colors[0] = 0xff112233u;
            const auto first = images.Bind(image);
            RUNNER_CHECK(first.Texture && record.Pixel == 0xff112233u);
            RUNNER_CHECK(!images.BindCanvas(image.As<const d3d::layout::Texture>()));
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            RUNNER_CHECK(images.Bind(image).Texture == first.Texture && record.Uploads == 1);
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            fixture.Colors[0] = 0xff332211u;
            RUNNER_CHECK(images.Bind(image).Texture == first.Texture && record.Uploads == 2 && record.Pixel == 0xff332211u);
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            images.EndFrame();
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            images.EndFrame();
            image->Active = -1;
            RUNNER_CHECK(!images.Bind(image).Texture);
            image->Active = 0;
            const auto active = images.Bind(image);
            RUNNER_CHECK(active.Texture && record.Uploads == 3);
            const auto alternate = GPointer<black::DrawPalette>::Of(&fixture.Alternate);
            alternate->Common = 0x30001;
            alternate->Data = offsetof(Fixture, OtherColors);
            fixture.OtherColors[0] = 0xffaabbccu;
            image->Palettes[1] = alternate;
            image->Count = 2;
            const auto second = images.Bind(image, 3);
            RUNNER_CHECK(second.Texture && second.Texture != active.Texture && record.Pixel == 0xffaabbccu);
            RUNNER_CHECK(images.Bind(image, 1).Texture == second.Texture && record.Uploads == 4);
            RUNNER_CHECK(!images.Bind(image, -1).Texture);
            const auto header = image.As<const d3d::layout::Texture>();
            images.SelectPalette(0, palette);
            images.SelectPalette(1, alternate);
            RUNNER_CHECK(images.BindCanvas(header) == active.Texture);
            RUNNER_CHECK(images.BindCanvas(header, 1) == second.Texture);
            RUNNER_CHECK(!images.BindCanvas(header, 4));
            images.SelectPalette(0, alternate);
            RUNNER_CHECK(images.BindCanvas(header) == second.Texture && record.Uploads == 4);
            images.SelectPalette(0, nullptr);
            RUNNER_CHECK(!images.BindCanvas(header));
            RUNNER_CHECK(images.Bind(image).Texture == active.Texture && image->Active == 0 && record.Uploads == 4);
            // A runtime prompt contains only an XDK header. Never inspect the fields
            // beyond it, even if the adjacent memory would suggest a palette.
            const GPointer<d3d::layout::Texture> prompt(Base + 4096 - sizeof(d3d::layout::Texture));
            prompt->Common = d3d::layout::Texture::TypeTexture;
            prompt->Format = 0x02211921;
            prompt->Data = offsetof(Fixture, Mask);
            fixture.Mask[0] = 0x80808080u;
            const auto alpha = images.BindCanvas(prompt);
            RUNNER_CHECK(alpha && record.Uploads == 5 && record.Pixel == 0x80ffffffu);
            RUNNER_CHECK(images.BindCanvas(prompt) == alpha && record.Uploads == 5);
            image->Count = 0;
            image->Header.Format = 0x02210E29;
            const auto font = images.BindCanvas(image.As<const d3d::layout::Texture>());
            RUNNER_CHECK(font && images.Bind(image).Texture == font && record.Uploads == 6);
            for (unsigned frame = 0; frame < 2; ++frame)
            {
                recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
                RUNNER_CHECK(images.BindCanvas(prompt) == alpha);
            }
            RUNNER_CHECK(images.BindCanvas(image.As<const d3d::layout::Texture>()) && record.Uploads == 7);
            image->Header.Format = 0x11229;
            image->Header.Size = d3d::SurfaceShape{ 13, 2, 64 }.Pack();
            const auto linear = images.BindCanvas(header);
            RUNNER_CHECK(linear && record.Uploads == 8 && record.Pitch == 64);
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            images.EndFrame();
            recorder.Present(target, { 8, 8 }, render::Format::BGRA8);
            fixture.Pixels[0] = 0xffccbbaau;
            RUNNER_CHECK(images.BindCanvas(header) == linear && record.Uploads == 9 && record.Pixel == 0xffccbbaau);
            image->Header.Size = d3d::SurfaceShape{ 13, 2, 128 }.Pack();
            const auto resized = images.BindCanvas(header);
            RUNNER_CHECK(resized && resized != linear && record.Uploads == 10 && record.Pitch == 128);
            image->Header.Size = d3d::SurfaceShape{ 40, 2, 128 }.Pack();
            RUNNER_CHECK(!images.BindCanvas(header));
            recorder.DestroyTarget(target);
        });
    }
}
