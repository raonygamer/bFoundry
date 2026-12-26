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

#include <foundry/host/Input.hpp>
#include <foundry/host/Presentation.hpp>

#include <algorithm>
#include <exception>

namespace foundry::ui::scene
{
    namespace
    {
        constexpr float LongestDelta = 0.1f; ///< Upper bound in seconds for one scene update after a stall.

        /// Adapts the game canvas's text measurements for tree layout.
        class CanvasTextMeasure final : public TextMeasure
        {
        public:
            /// Borrows the same metrics source used for drawing.
            ///
            /// @param gameCanvas Canvas that outlives the adapter.
            explicit CanvasTextMeasure(interface::GameCanvas& gameCanvas) noexcept :
                canvas(gameCanvas)
            {
            }

            /// Measures a line with the rendering font.
            ///
            /// @param text UTF-8 line.
            /// @param size Requested font size.
            /// @param font Game or native face.
            /// @return Width in layout units, zero when game metrics are unavailable.
            float Width(std::string_view text, float size, TextFont font) const override
            {
                return canvas.Measure(text, size, font);
            }

            /// Finds the font's capital ink band.
            ///
            /// @param size Requested font size.
            /// @param font Game or native face.
            /// @return Top and height, using the full line for missing game metrics.
            CapitalBand Capitals(float size, TextFont font) const override
            {
                return canvas.Capitals(size, font);
            }

        private:
            interface::GameCanvas& canvas; ///< Borrowed text metrics provider.
        };
    }

    SceneManager::SceneManager(FrameEnd& frameEnd, interface::GameCanvas* gameCanvas, foundry::host::Presentation* display, foundry::host::Input* hostInput, input::Controls* playerControls) :
        canvas(gameCanvas),
        presentation(display),
        input(hostInput),
        controls(playerControls),
        sampler(std::make_unique<InputSampler>(hostInput, playerControls)),
        textMeasure(gameCanvas ? std::make_unique<CanvasTextMeasure>(*gameCanvas) : nullptr),
        drawList(std::make_unique<DrawList>()),
        start(std::chrono::steady_clock::now()),
        last(start)
    {
        frameEnd.Add("scenes", [this]
        {
            Frame();
        });
    }

    SceneManager::~SceneManager()
    {
        pending.clear();
        Clear();
        if (controls)
        {
            controls->GetPorts().SetCaptured(input::ControllerPorts::Capturer::Scenes, false);
            controls->GetWindow().SetSceneCapture(false, false);
        }
        if (textInput)
        {
            SetTextInput(false);
        }
    }

    Scene& SceneManager::Push(std::unique_ptr<Scene> scene)
    {
        Scene& pushed = *scene;
        if (inFrame)
        {
            pending.push_back({ .Type = Change::Kind::Push, .Added = std::move(scene) });
        }
        else
        {
            Add(std::move(scene));
        }
        return pushed;
    }

    void SceneManager::Pop()
    {
        if (inFrame)
        {
            pending.push_back({ .Type = Change::Kind::Pop });
        }
        else if (!stack.empty())
        {
            Erase(stack.size() - 1);
        }
    }

    bool SceneManager::Remove(const Scene& scene)
    {
        const auto onStack = std::ranges::find_if(stack, [&scene](const std::unique_ptr<Scene>& entry)
        {
            return entry.get() == &scene;
        });
        if (inFrame)
        {
            const bool queued = std::ranges::any_of(pending, [&scene](const Change& change)
            {
                return change.Added.get() == &scene;
            });
            if (onStack == stack.end() && !queued)
            {
                return false;
            }
            pending.push_back({ .Type = Change::Kind::Remove, .Removed = &scene });
            return true;
        }
        if (onStack == stack.end())
        {
            return false;
        }
        Erase(static_cast<std::size_t>(onStack - stack.begin()));
        return true;
    }

    bool SceneManager::Contains(const Scene* scene) const noexcept
    {
        return std::ranges::any_of(stack, [scene](const std::unique_ptr<Scene>& entry)
        {
            return entry.get() == scene;
        });
    }

    Scene& SceneManager::Replace(std::unique_ptr<Scene> scene)
    {
        Pop();
        return Push(std::move(scene));
    }

    void SceneManager::Clear()
    {
        if (inFrame)
        {
            pending.push_back({ .Type = Change::Kind::Clear });
            return;
        }
        while (!stack.empty())
        {
            Erase(stack.size() - 1);
        }
    }

    Scene* SceneManager::GetTop() const noexcept
    {
        return stack.empty() ? nullptr : stack.back().get();
    }

    bool SceneManager::HidesMenus() const noexcept
    {
        return std::ranges::any_of(stack, [](const std::unique_ptr<Scene>& scene)
        {
            return scene->HidesMenus();
        });
    }

    float SceneManager::GetWidth() const noexcept
    {
        return canvas ? canvas->GetWidth() : 640.f;
    }

    Surface SceneManager::GetSurface() const noexcept
    {
        constexpr float Lines = 480.f;
        // The picture is fitted to the window at the display's shape, letterboxed.
        float pixels = 0.f;
        if (presentation)
        {
            const auto [width, height] = presentation->GetOutputSize();
            pixels = std::min(static_cast<float>(height), static_cast<float>(width) / interface::GameCanvas::GetAspect());
        }
        if (pixels <= 0.f)
        {
            pixels = static_cast<float>(interface::GameCanvas::GetViewport()[1]);
        }
        // Text is measured once the game has its font, and again then where it was laid out
        // before.
        const TextMeasure* const text = canvas && canvas->Measures() ? textMeasure.get() : nullptr;
        return { .Size = { GetWidth(), Lines }, .PixelsPerUnit = pixels > 0.f ? pixels / Lines : 1.f, .UIScale = uiScale, .Text = text };
    }

    void SceneManager::Add(std::unique_ptr<Scene> scene)
    {
        if (stack.empty())
        {
            sampler->Reset();
        }
        // On top of its layer, under the layers above it.
        const SceneLayer layer = scene->GetLayer();
        const auto above = std::ranges::find_if(stack, [layer](const std::unique_ptr<Scene>& entry)
        {
            return entry->GetLayer() > layer;
        });
        const auto index = static_cast<std::size_t>(above - stack.begin());
        if (index > 0 && stack[index - 1]->GetLayer() == layer)
        {
            stack[index - 1]->Pause();
        }
        scene->manager = this;
        Scene& added = **stack.insert(above, std::move(scene));
        added.Enter();
    }

    void SceneManager::Erase(std::size_t index)
    {
        const SceneLayer layer = stack[index]->GetLayer();
        // The top of its layer.
        const bool wasTop = index + 1 == stack.size() || stack[index + 1]->GetLayer() != layer;
        std::unique_ptr<Scene> scene = std::move(stack[index]);
        stack.erase(stack.begin() + static_cast<std::ptrdiff_t>(index));
        scene->Exit();
        scene->manager = nullptr;
        scene.reset();
        if (wasTop && index > 0 && stack[index - 1]->GetLayer() == layer)
        {
            stack[index - 1]->Resume();
        }
    }

    void SceneManager::Apply(Change change)
    {
        switch (change.Type)
        {
        case Change::Kind::Push:
            Add(std::move(change.Added));
            break;
        case Change::Kind::Pop:
            Pop();
            break;
        case Change::Kind::Remove:
            Remove(*change.Removed);
            break;
        case Change::Kind::Clear:
            Clear();
            break;
        }
    }

    void SceneManager::Frame()
    {
        using Clock = std::chrono::steady_clock;
        const Clock::time_point now = Clock::now();
        if (stack.empty() && !capturing && !textInput)
        {
            last = now;
            return;
        }
        const FrameTime time = { .Delta = std::min(std::chrono::duration<float>(now - last).count(), LongestDelta), .Time = std::chrono::duration<double>(now - start).count() };
        last = now;

        const bool text = IsTextWanted();
        SceneInput sampled = sampler->Sample(time.Delta, GetWidth(), text);

        inFrame = true;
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
                inFrame = false;
                throw;
            }
            catch (const std::exception& error)
            {
                Logger::Error("ui: scene {} failed: {}", stage, error.what());
                pending.push_back({ .Type = Change::Kind::Remove, .Removed = &scene });
            }
        };
        const Surface laidOn = GetSurface();
        for (std::size_t index = stack.size(); index-- > 0;)
        {
            Scene& scene = *stack[index];
            guarded(scene, "update", [&]
            {
                // Scenes position moving parts from their slots. Resolve a new canvas
                // before the first update, including a page pushed between frames.
                if (scene.nodes.GetSurface() != laidOn)
                {
                    scene.nodes.Update(laidOn);
                }
                if (!scene.IsInteractive())
                {
                    SceneInput none;
                    scene.Update(time, none);
                    Animate(scene.nodes, time.Delta);
                    scene.nodes.Update(laidOn);
                    return;
                }
                scene.Update(time, sampled);
                Animate(scene.nodes, time.Delta);
                // Where its nodes are now, for the pointer and the directions.
                scene.nodes.Update(laidOn);
                Navigate(scene, sampled);
            });
            if (scene.IsModal())
            {
                sampled.ConsumeAll();
            }
        }
        if (!stack.empty() && canvas && canvas->IsAvailable())
        {
            drawList->Clear();
            const auto cover = std::ranges::find_if(stack.rbegin(), stack.rend(), [](const std::unique_ptr<Scene>& scene)
            {
                return scene->IsOpaque();
            });
            const std::size_t first = cover == stack.rend() ? 0 : static_cast<std::size_t>(stack.rend() - cover) - 1;
            Painter painter(*drawList, *canvas, glyphs);
            const Surface shown = GetSurface();
            // The glyphs the scenes recorded may have changed with the device in use.
            const std::uint64_t currentGlyphState = glyphs ? glyphs->GetState() : 0;
            const bool glyphsChanged = currentGlyphState != glyphState;
            glyphState = currentGlyphState;
            for (std::size_t index = first; index < stack.size(); ++index)
            {
                Scene& scene = *stack[index];
                painter.SetTransform({});
                painter.SetOpacity(1.f);
                painter.SetColourTransform({});
                painter.SetTint({ 1.f, 1.f, 1.f, 1.f });
                guarded(scene, "draw", [&]
                {
                    // Its nodes, recorded again only where they changed.
                    if (scene.nodes.Update(shown) || !scene.recorded || glyphsChanged)
                    {
                        scene.drawn->Clear();
                        Painter recorder(*scene.drawn, *canvas, glyphs);
                        scene.nodes.Draw(recorder);
                        scene.recorded = true;
                    }
                    drawList->Append(*scene.drawn);
                    scene.Draw(painter, time);
                });
            }
            // One pass of the game's 2D drawing for the whole stack.
            if (!drawList->IsEmpty() && canvas->Begin())
            {
                drawList->Replay(*canvas);
                canvas->End();
            }
        }
        inFrame = false;

        std::vector<Change> queued = std::move(pending);
        pending.clear();
        for (Change& change : queued)
        {
            Apply(std::move(change));
        }
        Capture(sampler->IsAnythingHeld());
    }

    void SceneManager::Capture(bool anythingHeld)
    {
        const bool modal = std::ranges::any_of(stack, [](const std::unique_ptr<Scene>& scene)
        {
            return scene->IsModal();
        });
        if (modal)
        {
            capturing = true;
        }
        else if (capturing && !anythingHeld)
        {
            capturing = false;
        }
        if (controls)
        {
            controls->GetPorts().SetCaptured(input::ControllerPorts::Capturer::Scenes, capturing);
            const bool overlay = std::ranges::any_of(stack, [](const std::unique_ptr<Scene>& scene)
            {
                return scene->IsModal() && scene->GetLayer() == SceneLayer::Overlay;
            });
            controls->GetWindow().SetSceneCapture(modal, overlay);
        }
        const bool text = IsTextWanted();
        if (text != textInput)
        {
            SetTextInput(text);
        }
        textInput = text;
    }

    bool SceneManager::IsTextWanted() const noexcept
    {
        // The top scene that wants text, where no modal scene is over it.
        for (auto scene = stack.rbegin(); scene != stack.rend(); ++scene)
        {
            if ((*scene)->WantsText())
            {
                return true;
            }
            if ((*scene)->IsModal())
            {
                return false;
            }
        }
        return false;
    }

    void SceneManager::SetTextInput(bool on)
    {
        // Through the window, where there is one, so that the keys type and press nothing
        // of the controller's.
        if (controls)
        {
            controls->GetWindow().SetTextEntry(on);
        }
        else if (input)
        {
            input->SetTextInput(on);
        }
    }
}
