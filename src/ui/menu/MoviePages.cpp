#include "MoviePages.hpp"
#include "OptionScenes.hpp"
#include "runtime/mods/lifecycle/ModManager.hpp"
#include "ui/flash/MovieBindings.hpp"
#include "ui/flash/MovieMembers.hpp"
#include "ui/flash/MoviePlayback.hpp"
#include "ui/flash/MoviePlayer.hpp"
#include <array>
#include <blackout/Context.hpp>
#include <blackout/GFunction.hpp>
#include <blackout/MenuNavigation.hpp>
#include <blackout/MenuPage.hpp>
#include <blackout/MovieInputPass.hpp>
#include <blackout/ServiceRef.hpp>
#include <blackout/TextPresentation.hpp>
#include <string>
#include <windows.h>

namespace ui
{
    namespace
    {
        using namespace blackout;

        struct Movie
        {
            static constexpr unsigned ReadInput = 0x118b70, AfterInput = 0x124374, Sound = 0x11a610;
            static constexpr GFunction<void(unsigned)> RunActions{ 0x10f180 };
            static constexpr GFunction<void(unsigned, unsigned, unsigned, unsigned)> CallValues{ 0x101260 };
        };

        struct TextTable
        {
            static constexpr GPointer<const unsigned> Current{ 0x2d45d8 };
            static constexpr GFunction<unsigned(unsigned)> Lookup{ 0x1f3a80 };
            static constexpr GFunction<void()> SetBinding{ 0x11a4a0 };
        };

        struct SoundCall
        {
            unsigned Return, ID;
        };

        using PageKey = std::array<char, sizeof("menu.page.2.") + sizeof(retail::MenuRequest::Page)>;

        PageKey pageKey(const retail::MenuRequest& page)
        {
            constexpr std::string_view prefix = "menu.page.2.";
            PageKey key{};
            const auto length = strnlen(page.Page, sizeof(page.Page));
            if (!length || length == sizeof(page.Page))
                return key;
            std::ranges::copy(prefix, key.begin());
            for (std::size_t i = 0; i < length; ++i)
            {
                const auto c = page.Page[i];
                key[prefix.size() + i] = c >= 'A' && c <= 'Z' ? c + 'a' - 'A' : c;
            }
            return key;
        }

        bool makeButton(X86Context& cpu, unsigned clip, unsigned model)
        {
            const auto frame = MovieMembers::get(cpu, model, "HighlightFrame");
            const auto on = MovieMembers::method(cpu, model, "HighLight");
            const auto off = MovieMembers::method(cpu, model, "UnHighLight");
            return frame && on && off && MovieMembers::set(cpu, clip, "movieClip", clip) && MovieMembers::set(cpu, clip, "HighlightFrame", frame) &&
                   MovieMembers::set(cpu, clip, "HighLight", on) && MovieMembers::set(cpu, clip, "UnHighLight", off);
        }
    }

    const ModAPI* MoviePages::s_API{};
    GuestFunction MoviePages::s_Input{}, MoviePages::s_Sound{};

    bool MoviePages::start(const ModAPI& api)
    {
        s_API = &api;
        return api.registerHook(Movie::ReadInput, input, &s_Input) && api.registerHook(Movie::Sound, sound, &s_Sound);
    }

    void MoviePages::input(X86Context* cpu, std::uint8_t* base)
    {
        const auto caller = *GPointer<const unsigned>(cpu->esp);
        const GPointer<MovieFrontend> frontend(cpu->ebp);
        s_Input(cpu, base);
        if (caller == Movie::AfterInput && frontend)
            dispatch(*cpu, frontend);
    }

    void MoviePages::sound(X86Context* cpu, std::uint8_t* base)
    {
        const auto frontend = *retail::MenuRequest::Current;
        if (frontend)
        {
            const auto key = pageKey(*frontend);
            if (key[0])
                if (const ServiceRef<MenuPage> page(*s_API, key.data()); page && page->Sound)
                {
                    auto& id = GPointer<SoundCall>(cpu->esp)->ID;
                    id = page->sound(id);
                }
        }
        s_Sound(cpu, base);
    }

    void MoviePages::dispatch(X86Context& cpu, GPointer<MovieFrontend> frontend)
    {
        auto scratch = cpu;
        const auto root = MoviePlayer::level(4).address();
        if (const ServiceRef<MovieInputPass> pointer(*s_API, MovieInputPassService); pointer)
            pointer->tick({ MoviePlayback::frame(scratch, root, 0), MovieMembers::table, MovieMembers::find, frontend.address() });
        auto& request = frontend->Page;
        if (request.PageState != 2 || *MoviePlayer::Ready != 1 || !root)
        {
            OptionScenes::releaseInput();
            return;
        }
        const bool accepts = frontend->Ready && request.InputEnabled && !request.InputHeldOff;
        MenuScript script{ scratch, root, request.Requested == 1 ? request.TargetPage : nullptr, bool(request.Leaving), accepts && request.Input == menu::Confirm,
                           MovieMembers::get, MovieMembers::duplicate, [](X86Context& cpu, unsigned clip, const char* key, const char* text)
        {
            return MovieBindings::script().setMemberString(cpu, clip, key, text);
        }, makeButton, [](X86Context& cpu, unsigned above, unsigned below)
        {
            MovieMembers::set(cpu, above, "buttonDown", below);
            MovieMembers::set(cpu, below, "buttonUp", above);
        }, [](unsigned clip)
        {
            return MovieBindings::field(clip);
        }, [](X86Context&)
        {
            Movie::RunActions((*MoviePlayer::Current).address());
        }, [](X86Context&, unsigned binding, unsigned id)
        {
            const auto text = TextTable::Lookup.withRegisters({ { GuestRegister::ECX, *TextTable::Current } }, id);
            TextTable::SetBinding.withRegisters({ { GuestRegister::EAX, binding }, { GuestRegister::EBX, text } });
        }, []
        {
            PostMessageW(static_cast<HWND>(mods::host().window()), WM_CLOSE, 0, 0);
        }, MovieBindings::bind, [](FlashText field, const char* text, bool translated)
        {
            if (text && translated)
                if (const ServiceRef<TextPresentation> captions(*s_API, TextPresentationService); captions)
                {
                    std::string result;
                    captions->caption(text, std::strlen(text), true, &result, [](void* out, const char* content, std::size_t size)
                    {
                        static_cast<std::string*>(out)->assign(content, size);
                    });
                    return MovieBindings::write(field, result.c_str());
                }
            MovieBindings::write(field, text);
        }, [](X86Context&, unsigned button)
        {
            const auto path = MovieMembers::literal("_level4.MyMenu"), method = MovieMembers::literal("SetFocusButton");
            if (path && method)
                Movie::CallValues.withRegisters({ { GuestRegister::EAX, path.address() } }, method.address(), 0, 1, button);
        }, MovieMembers::set, MovieMembers::method, [](X86Context&)
        {
            MovieBindings::script().call("_level4.MyMenu", "PlayChangeSound");
        }, accepts ? request.Input : 0u, [](X86Context&)
        {
            MovieBindings::script().call("_level4.MyMenu", "PlayBackSound");
        }, [](X86Context&)
        {
            MovieBindings::script().call("_level4.MyMenu", "PlayErrorSound");
        } };
        if (const ServiceRef<NativeSceneProvider> scene(*s_API, NativeSceneService); scene && scene->active())
            if (scene->tick(request.Page, script) == SceneResult::Consume)
                request.Input = 0;
        const auto key = pageKey(request);
        if (!key[0])
            return;
        const ServiceRef<MenuPage> page(*s_API, key.data());
        if (page && page->Tick)
        {
            script.Input = accepts ? request.Input : 0;
            script.ConfirmPressed = script.Input == menu::Confirm;
            script.Leaving = request.Leaving;
            script.RequestedPage = request.Requested == 1 ? request.TargetPage : nullptr;
            if (page->tick(script))
                request.Input = 0;
        }
    }
}
