#include "fonts/FontLibrary.hpp"
#include "render/TextRenderer.hpp"
#include "retail/FontBinding.hpp"

namespace
{
    template <class T>
    auto guard(T&& operation) noexcept -> decltype(operation())
    {
        try
        {
            return operation();
        }
        catch (...)
        {
            return {};
        }
    }
    const blackout::OutputPass s_Output{ [](const blackout::OutputFrame& frame)
    {
        retail::FontBinding::instance().viewport(frame.ViewWidth, frame.ViewHeight);
        fonts::TextRenderer::instance().record(frame);
    } };
    const blackout::Fonts s_Fonts{
        [](const blackout::ModAPI& owner)
    {
        return guard([&]
        {
            return fonts::FontLibrary::instance().attach(owner);
        });
    },
        [](blackout::FontClient client, const char* name, const char* file, std::uint32_t face)
    {
        return guard([&]
        {
            return fonts::FontLibrary::instance().file(client, name, file, face, false);
        });
    },
        [](blackout::FontClient client, const char* name, const char* file, std::uint32_t face)
    {
        return guard([&]
        {
            return fonts::FontLibrary::instance().file(client, name, file, face, true);
        });
    },
        [](blackout::FontClient client, const char* name, const void* bytes, std::size_t size, std::uint32_t face)
    {
        return guard([&]
        {
            return fonts::FontLibrary::instance().memory(client, name, bytes, size, face);
        });
    },
        [](blackout::FontClient client, blackout::FontID id)
    {
        return fonts::FontLibrary::instance().remove(client, id);
    },
        [](const char* name) -> blackout::FontID
    {
        return name ? fonts::FontLibrary::instance().find(name) : 0;
    },
        [](blackout::FontID id, blackout::FaceMetrics* result)
    {
        auto f = fonts::FontLibrary::instance().face(id);
        if (!f || !result)
            return false;
        *result = f->metrics();
        return true;
    },
        [](blackout::FontID id, std::uint32_t c, float size, blackout::GlyphMetrics* result)
    {
        auto f = fonts::FontLibrary::instance().face(id);
        return f && result && f->glyph(c, size, *result);
    },
        [](blackout::FontClient client, const char* text, std::size_t size, const blackout::TextLayoutOptions& options) -> blackout::TextLayoutID
    {
        if (size && !text)
            return 0;
        return guard([&]
        {
            return fonts::FontLibrary::instance().layout(client, { text ? text : "", size }, options);
        });
    },
        [](blackout::TextLayoutID id, blackout::TextMetrics* result)
    {
        auto layout = fonts::FontLibrary::instance().text(id);
        if (!layout || !result)
            return false;
        *result = layout->metrics();
        return true;
    },
        [](blackout::FontClient client, blackout::TextLayoutID id)
    {
        return fonts::FontLibrary::instance().release(client, id);
    },
        [](blackout::TextLayoutID id, const blackout::TextPaint& paint)
    {
        return guard([&]
        {
            return fonts::TextRenderer::instance().enqueue(fonts::FontLibrary::instance().text(id), paint);
        });
    }
    };
}
BLACKOUT_EXPORT bool BlackoutLoad(const blackout::ModAPI* api, const char* directory)
{
    return api && api->Version == blackout::APIVersion && api->Size >= sizeof(*api) && directory && guard([&]
    {
        if (!fonts::FontLibrary::instance().start(*api, std::filesystem::path(reinterpret_cast<const char8_t*>(directory))))
            return false;
        retail::FontBinding::instance().start(*api);
        return api->publishService("render.output.1.blackout-truetype", &s_Output) && api->publishService(blackout::FontsService, &s_Fonts);
    });
}
BLACKOUT_EXPORT void BlackoutEvent(const blackout::EventInfo* event)
{
    if (event && event->Type == blackout::Event::Frame)
        guard([]
        {
            retail::FontBinding::instance().tick();
            return true;
        });
}
BLACKOUT_EXPORT void BlackoutUnload()
{
    retail::FontBinding::instance().stop();
    fonts::TextRenderer::instance().stop();
    fonts::FontLibrary::instance().stop();
}
