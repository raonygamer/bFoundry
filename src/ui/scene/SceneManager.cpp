#include <foundry/ui/scene/SceneManager.hpp>

#include <foundry/ui/scene/DrawList.hpp>
#include <foundry/ui/scene/InputSampler.hpp>
#include <foundry/ui/scene/Navigation.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Title.hpp>
#include <foundry/input/Controls.hpp>
#include <foundry/interface/GameCanvas.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/scene/Animation.hpp>
#include <foundry/ui/scene/ButtonGlyphs.hpp>

#include <runner/Input.hpp>
#include <runner/Presentation.hpp>

#include <algorithm>
#include <exception>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr float LongestDelta = 0.1f;

        class CanvasTextMeasure final : public TextMeasure
        {
        public:
            explicit CanvasTextMeasure(interface::GameCanvas& canvas) noexcept :
                m_Canvas(canvas)
            {
            }

            float width(std::string_view text, float size, TextFont font) const override
            {
                return m_Canvas.measure(text, size, font);
            }

            CapitalBand capitals(float size, TextFont font) const override
            {
                return m_Canvas.capitals(size, font);
            }

        private:
            interface::GameCanvas& m_Canvas;
        };
    }

    SceneManager::SceneManager(FrameEnd& frameEnd, interface::GameCanvas* canvas, runner::Presentation* presentation, runner::Input* input, input::Controls* controls) :
        m_Canvas(canvas),
        m_Presentation(presentation),
        m_Input(input),
        m_Controls(controls),
        m_Sampler(std::make_unique<InputSampler>(input, controls)),
        m_TextMeasure(canvas ? std::make_unique<CanvasTextMeasure>(*canvas) : nullptr),
        m_DrawList(std::make_unique<DrawList>()),
        m_Start(std::chrono::steady_clock::now()),
        m_Last(m_Start)
    {
        frameEnd.add("scenes", [this]
        {
            frame();
        });
    }

    SceneManager::~SceneManager()
    {
        m_Pending.clear();
        clear();
        if (m_Controls)
        {
            m_Controls->ports().setCaptured(input::ControllerPorts::Capturer::Scenes, false);
        }
        if (m_TextInput)
        {
            setTextInput(false);
        }
    }

    Scene& SceneManager::push(std::unique_ptr<Scene> scene)
    {
        Scene& pushed = *scene;
        if (m_InFrame)
        {
            m_Pending.push_back({ .Type = Change::Kind::Push, .Added = std::move(scene) });
        }
        else
        {
            add(std::move(scene));
        }
        return pushed;
    }

    void SceneManager::pop()
    {
        if (m_InFrame)
        {
            m_Pending.push_back({ .Type = Change::Kind::Pop });
        }
        else if (!m_Stack.empty())
        {
            erase(m_Stack.size() - 1);
        }
    }

    bool SceneManager::remove(const Scene& scene)
    {
        const auto onStack = std::ranges::find_if(m_Stack, [&scene](const std::unique_ptr<Scene>& entry)
        {
            return entry.get() == &scene;
        });
        if (m_InFrame)
        {
            const bool pending = std::ranges::any_of(m_Pending, [&scene](const Change& change)
            {
                return change.Added.get() == &scene;
            });
            if (onStack == m_Stack.end() && !pending)
            {
                return false;
            }
            m_Pending.push_back({ .Type = Change::Kind::Remove, .Removed = &scene });
            return true;
        }
        if (onStack == m_Stack.end())
        {
            return false;
        }
        erase(static_cast<std::size_t>(onStack - m_Stack.begin()));
        return true;
    }

    bool SceneManager::contains(const Scene* scene) const noexcept
    {
        return std::ranges::any_of(m_Stack, [scene](const std::unique_ptr<Scene>& entry)
        {
            return entry.get() == scene;
        });
    }

    Scene& SceneManager::replace(std::unique_ptr<Scene> scene)
    {
        pop();
        return push(std::move(scene));
    }

    void SceneManager::clear()
    {
        if (m_InFrame)
        {
            m_Pending.push_back({ .Type = Change::Kind::Clear });
            return;
        }
        while (!m_Stack.empty())
        {
            erase(m_Stack.size() - 1);
        }
    }

    Scene* SceneManager::top() const noexcept
    {
        return m_Stack.empty() ? nullptr : m_Stack.back().get();
    }

    bool SceneManager::hidesMenus() const noexcept
    {
        return std::ranges::any_of(m_Stack, [](const std::unique_ptr<Scene>& scene)
        {
            return scene->hidesMenus();
        });
    }

    float SceneManager::width() const noexcept
    {
        return m_Canvas ? m_Canvas->width() : 640.f;
    }

    Surface SceneManager::surface() const noexcept
    {
        constexpr float Lines = 480.f;
        // The picture is fitted to the window at the display's shape, letterboxed.
        float pixels = 0.f;
        if (m_Presentation)
        {
            const auto [width, height] = m_Presentation->outputSize();
            pixels = std::min(static_cast<float>(height), static_cast<float>(width) / interface::GameCanvas::aspect());
        }
        if (pixels <= 0.f)
        {
            pixels = static_cast<float>(interface::GameCanvas::viewport()[1]);
        }
        // Text is measured once the game has its font, and again then where it was laid out
        // before.
        const TextMeasure* const text = m_Canvas && m_Canvas->measures() ? m_TextMeasure.get() : nullptr;
        return { .Size = { width(), Lines }, .PixelsPerUnit = pixels > 0.f ? pixels / Lines : 1.f, .UIScale = m_UIScale, .Text = text };
    }

    void SceneManager::add(std::unique_ptr<Scene> scene)
    {
        if (m_Stack.empty())
        {
            m_Sampler->reset();
        }
        // On top of its layer, under the layers above it.
        const SceneLayer layer = scene->layer();
        const auto above = std::ranges::find_if(m_Stack, [layer](const std::unique_ptr<Scene>& entry)
        {
            return entry->layer() > layer;
        });
        const auto index = static_cast<std::size_t>(above - m_Stack.begin());
        if (index > 0 && m_Stack[index - 1]->layer() == layer)
        {
            m_Stack[index - 1]->pause();
        }
        scene->m_Manager = this;
        Scene& added = **m_Stack.insert(above, std::move(scene));
        added.enter();
    }

    void SceneManager::erase(std::size_t index)
    {
        const SceneLayer layer = m_Stack[index]->layer();
        // The top of its layer.
        const bool wasTop = index + 1 == m_Stack.size() || m_Stack[index + 1]->layer() != layer;
        std::unique_ptr<Scene> scene = std::move(m_Stack[index]);
        m_Stack.erase(m_Stack.begin() + static_cast<std::ptrdiff_t>(index));
        scene->exit();
        scene->m_Manager = nullptr;
        scene.reset();
        if (wasTop && index > 0 && m_Stack[index - 1]->layer() == layer)
        {
            m_Stack[index - 1]->resume();
        }
    }

    void SceneManager::apply(Change change)
    {
        switch (change.Type)
        {
        case Change::Kind::Push:
            add(std::move(change.Added));
            break;
        case Change::Kind::Pop:
            pop();
            break;
        case Change::Kind::Remove:
            remove(*change.Removed);
            break;
        case Change::Kind::Clear:
            clear();
            break;
        }
    }

    void SceneManager::frame()
    {
        using Clock = std::chrono::steady_clock;
        const Clock::time_point now = Clock::now();
        if (m_Stack.empty() && !m_Capturing && !m_TextInput)
        {
            m_Last = now;
            return;
        }
        const FrameTime time = { .Delta = std::min(std::chrono::duration<float>(now - m_Last).count(), LongestDelta), .Time = std::chrono::duration<double>(now - m_Start).count() };
        m_Last = now;

        const bool text = textWanted();
        SceneInput input = m_Sampler->sample(time.Delta, width(), text);

        m_InFrame = true;
        // A scene that fails is taken off, and the rest go on; a title call that ends the
        // hook goes on to it.
        const auto guarded = [this](Scene& scene, const char* stage, auto&& run)
        {
            try
            {
                run();
            }
            catch (const TitleCallEnded&)
            {
                m_InFrame = false;
                throw;
            }
            catch (const std::exception& error)
            {
                Logger::error("ui: scene {} failed: {}", stage, error.what());
                m_Pending.push_back({ .Type = Change::Kind::Remove, .Removed = &scene });
            }
        };
        const Surface laidOn = surface();
        for (std::size_t index = m_Stack.size(); index-- > 0;)
        {
            Scene& scene = *m_Stack[index];
            guarded(scene, "update", [&]
            {
                if (!scene.interactive())
                {
                    SceneInput none;
                    scene.update(time, none);
                    animate(scene.m_Nodes, time.Delta);
                    scene.m_Nodes.update(laidOn);
                    return;
                }
                scene.update(time, input);
                animate(scene.m_Nodes, time.Delta);
                // Where its nodes are now, for the pointer and the directions.
                scene.m_Nodes.update(laidOn);
                navigate(scene, input);
            });
            if (scene.modal())
            {
                input.consumeAll();
            }
        }
        if (!m_Stack.empty() && m_Canvas && m_Canvas->available())
        {
            m_DrawList->clear();
            const auto cover = std::ranges::find_if(m_Stack.rbegin(), m_Stack.rend(), [](const std::unique_ptr<Scene>& scene)
            {
                return scene->opaque();
            });
            const std::size_t first = cover == m_Stack.rend() ? 0 : static_cast<std::size_t>(m_Stack.rend() - cover) - 1;
            Painter painter(*m_DrawList, *m_Canvas, m_Glyphs);
            const Surface shown = surface();
            // The glyphs the scenes recorded may have changed with the device in use.
            const std::uint64_t glyphState = m_Glyphs ? m_Glyphs->state() : 0;
            const bool glyphsChanged = glyphState != m_GlyphState;
            m_GlyphState = glyphState;
            for (std::size_t index = first; index < m_Stack.size(); ++index)
            {
                Scene& scene = *m_Stack[index];
                painter.setTransform({});
                painter.setOpacity(1.f);
                painter.setColourTransform({});
                painter.setTint({ 1.f, 1.f, 1.f, 1.f });
                guarded(scene, "draw", [&]
                {
                    // Its nodes, recorded again only where they changed.
                    if (scene.m_Nodes.update(shown) || !scene.m_Recorded || glyphsChanged)
                    {
                        scene.m_Drawn->clear();
                        Painter recorder(*scene.m_Drawn, *m_Canvas, m_Glyphs);
                        scene.m_Nodes.draw(recorder);
                        scene.m_Recorded = true;
                    }
                    m_DrawList->append(*scene.m_Drawn);
                    scene.draw(painter, time);
                });
            }
            // One pass of the game's 2D drawing for the whole stack.
            if (!m_DrawList->empty() && m_Canvas->begin())
            {
                m_DrawList->replay(*m_Canvas);
                m_Canvas->end();
            }
        }
        m_InFrame = false;

        std::vector<Change> pending = std::move(m_Pending);
        m_Pending.clear();
        for (Change& change : pending)
        {
            apply(std::move(change));
        }
        capture(m_Sampler->anythingHeld());
    }

    void SceneManager::capture(bool anythingHeld)
    {
        const bool modal = std::ranges::any_of(m_Stack, [](const std::unique_ptr<Scene>& scene)
        {
            return scene->modal();
        });
        if (modal)
        {
            m_Capturing = true;
        }
        else if (m_Capturing && !anythingHeld)
        {
            m_Capturing = false;
        }
        if (m_Controls)
        {
            m_Controls->ports().setCaptured(input::ControllerPorts::Capturer::Scenes, m_Capturing);
            if (m_Capturing)
            {
                m_Controls->window().setMenu(true);
            }
        }
        const bool text = textWanted();
        if (text != m_TextInput)
        {
            setTextInput(text);
        }
        m_TextInput = text;
    }

    bool SceneManager::textWanted() const noexcept
    {
        // The top scene that wants text, where no modal scene is over it.
        for (auto scene = m_Stack.rbegin(); scene != m_Stack.rend(); ++scene)
        {
            if ((*scene)->wantsText())
            {
                return true;
            }
            if ((*scene)->modal())
            {
                return false;
            }
        }
        return false;
    }

    void SceneManager::setTextInput(bool on)
    {
        // Through the window, where there is one, so that the keys type and press nothing
        // of the controller's.
        if (m_Controls)
        {
            m_Controls->window().setTextEntry(on);
        }
        else if (m_Input)
        {
            m_Input->setTextInput(on);
        }
    }
}
