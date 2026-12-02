#include "InlineRenderer.hpp"
#include "interface/hud/ControlSurface.hpp"
#include "interface/hud/HUDGeometry.hpp"
#include <algorithm>
#include <blackout/Context.hpp>
#include <blackout/GFunction.hpp>
#include <utility>

namespace presentation
{
    namespace
    {
        using Rects = blackout::GPointer<SpriteRect>;

        struct TextCall
        {
            std::uint32_t Return;
            InlineFont::Font Face;
            InlineFont::Text Text;
        };

        struct LayoutCall
        {
            std::uint32_t Return, Placement;
            blackout::GPointer<InlineFont::Run> Run;
        };

        struct QuadCall
        {
            std::uint32_t Return, Offset, Count;
            Rects UV;
        };

        // The retail layout function retains these quad arrays for the shadow and foreground passes.
        struct TextBatch
        {
            static constexpr std::uint32_t DrawText = 0xD9600, Layout = 0x12C6F0, Emit = 0xD6C00;
            static constexpr std::uint32_t FromDrawText = 0xD9880;
            static constexpr Rects Positions{ 0x2EDB00 }, Coordinates{ 0x2EEAE0 };
            static constexpr blackout::GPointer<std::uint32_t> Material{ 0x56EF30 }, Pending{ 0x2F3710 };
            static constexpr blackout::GFunction<void()> Flush{ 0xD4C50 }, Apply{ 0x29EF0 };

            static void bind(std::uint32_t material)
            {
                if (*Pending)
                    Flush();
                *Material = material;
                Apply();
            }
        };

        thread_local bool s_Inline{}, s_Pickup{};

        void fit(SpriteRect& box, const SpriteRect& ink)
        {
            const float w = ink.Right - ink.Left, h = ink.Bottom - ink.Top;
            const float scale = 1.65f * (box.Bottom - box.Top) / std::max({ 1.f / PromptAtlas::Side, w, h });
            const float x = .5f * (box.Left + box.Right), y = .5f * (box.Top + box.Bottom);
            box = { x - .5f * w * scale, y - .5f * h * scale, x + .5f * w * scale, y + .5f * h * scale };
        }
    }

    InlineRenderer InlineRenderer::s_Instance;

    bool InlineRenderer::start(const blackout::ModAPI& api)
    {
        return api.registerHook(TextBatch::DrawText, text, &s_Instance.m_Text) &&
               api.registerHook(TextBatch::Layout, layout, &s_Instance.m_Layout) &&
               api.registerHook(TextBatch::Emit, quads, &s_Instance.m_Quads);
    }

    void InlineRenderer::stop()
    {
        std::lock_guard lock(s_Instance.m_Mutex);
        s_Instance.m_Fonts.clear();
    }

    void InlineRenderer::text(X86Context* cpu, std::uint8_t* base)
    {
        renderText(cpu, base, false);
    }

    void InlineRenderer::layout(X86Context* cpu, std::uint8_t* base)
    {
        renderText(cpu, base, true);
    }

    void InlineRenderer::renderText(X86Context* cpu, std::uint8_t* base, bool pickup)
    {
        auto& self = s_Instance;
        const auto original = pickup ? self.m_Layout : self.m_Text;
        auto& draw = *blackout::GPointer<TextCall>(cpu->esp);
        auto& layout = *blackout::GPointer<LayoutCall>(cpu->esp);
        const auto run = pickup ? layout.Run : blackout::GPointer<InlineFont::Run>{};
        const auto source = pickup && run ? run->Face : draw.Face;
        const auto chars = pickup && run ? run->String : draw.Text;
        if (pickup)
            s_Pickup = false;
        if ((pickup && !run) || !source || !chars)
            return original(cpu, base);
        const std::u16string_view string(chars.resolve());
        if (!InlineFont::containsArt(string))
            return original(cpu, base);

        std::unique_ptr<InlineFont> font;
        {
            std::lock_guard lock(self.m_Mutex);
            if (!self.m_Fonts.empty())
            {
                font = std::move(self.m_Fonts.back());
                self.m_Fonts.pop_back();
            }
        }
        if (!font)
            font = std::make_unique<InlineFont>();
        if (!font->prepare(source, string, pickup))
            return original(cpu, base);
        if (pickup)
        {
            *font->run() = *run;
            font->run()->Face = font->face();
            layout.Run = font->run();
            original(cpu, base);
            layout.Run = run;
            s_Pickup = cpu->eax != 0;
        }
        else
        {
            const bool prior = std::exchange(s_Inline, true);
            draw.Face = font->face();
            original(cpu, base);
            draw.Face = source;
            s_Inline = prior;
        }
        std::lock_guard lock(self.m_Mutex);
        self.m_Fonts.push_back(std::move(font));
    }

    void InlineRenderer::quads(X86Context* cpu, std::uint8_t* base)
    {
        ControlSurface::geometry();
        auto original = [](X86Context* context, std::uint8_t* memory)
        {
            HUDGeometry::quads(context, memory, s_Instance.m_Quads);
        };
        if (!s_Inline && !s_Pickup)
            return original(cpu, base);
        auto& call = *blackout::GPointer<QuadCall>(cpu->esp);
        const Rects points(cpu->eax);
        const bool pickup = s_Pickup && points == TextBatch::Positions && call.UV == TextBatch::Coordinates;
        if (!pickup && !(s_Inline && call.Return == TextBatch::FromDrawText))
            return original(cpu, base);
        const auto data = call;
        auto submit = [&](unsigned first, unsigned count)
        {
            if (!count)
                return;
            const X86Context saved = *cpu;
            cpu->eax = (points + first).address();
            call.UV = data.UV + first;
            call.Count = count;
            original(cpu, base);
            *cpu = saved;
        };
        const auto& atlas = PromptAtlas::instance();
        const auto previous = *TextBatch::Material;
        unsigned start = 0;
        for (unsigned i = 0; i < data.Count; ++i)
        {
            auto& uv = data.UV[i];
            const int image = InlineFont::image(uv);
            if (image < 0)
                continue;
            submit(start, i - start);
            const auto savedUV = uv, savedXY = points[i];
            const auto& ink = atlas.ink(image);
            if (pickup)
            {
                uv = ink;
                fit(points[i], ink);
            }
            else
            {
                const float x = float(image % PromptAtlas::Grid) / PromptAtlas::Grid;
                const float y = float(image / PromptAtlas::Grid) / PromptAtlas::Grid;
                uv = { x, y, x + 1.f / PromptAtlas::Grid, y + 1.f / PromptAtlas::Grid };
            }
            TextBatch::bind(atlas.texture().address());
            submit(i, 1);
            TextBatch::bind(previous);
            uv = savedUV;
            points[i] = savedXY;
            start = i + 1;
        }
        if (!start)
            return original(cpu, base);
        submit(start, data.Count - start);
        call = data;
        cpu->esp += sizeof(std::uint32_t);
    }
}
