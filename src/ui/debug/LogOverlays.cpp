#include <foundry/ui/debug/LogOverlays.hpp>

#include <foundry/text/NativeFont.hpp>
#include <foundry/ui/FrameEnd.hpp>
#include <foundry/ui/debug/LogStyle.hpp>
#include <foundry/ui/scene/SceneManager.hpp>
#include <foundry/ui/scene/components/Fill.hpp>
#include <foundry/ui/scene/components/Stack.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <foundry/Logger.hpp>
#include <foundry/Runner.hpp>

#include <runner/Input.hpp>
#include <runner/LogFeed.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace foundry::ui::debug
{
    namespace
    {
        using namespace scene;

        // On the scene's canvas, 1080 lines high.
        constexpr float ScreenMargin = 28.f;
        constexpr Colour Curtain = RGBA(9, 16, 16, 0xD0);
        constexpr Colour Faint = RGBA(0x6F, 0x91, 0x7C, 0xC0);
        constexpr Colour White = { 1.f, 1.f, 1.f, 1.f };

        // The console: its lines, newest at the bottom, each cut to fit its width.
        constexpr std::size_t ConsoleRows = 30;
        constexpr float ConsoleWidth = 900.f;
        constexpr Edges ConsolePadding = { 14.f, 10.f, 14.f, 12.f };
        constexpr float ConsoleHeading = 18.f;
        constexpr float ConsoleText = 14.f;
        constexpr float ConsoleLine = 16.f;
        constexpr float TimeWidth = 70.f;
        constexpr float TagWidth = 90.f;
        constexpr std::size_t ConsoleChars = 100;

        // The toasts: at most ToastCount, newest at the bottom.
        constexpr std::size_t ToastCount = 8;
        constexpr float ToastWidth = 620.f;
        constexpr Edges ToastPadding = { 10.f, 6.f, 12.f, 6.f };
        constexpr float ToastSpacing = 6.f;
        constexpr float ToastText = 15.f;
        constexpr float ToastBar = 3.f;
        constexpr std::size_t ToastChars = 64;
        // In seconds: a line within Merge of its kind's last joins its note, which fades in
        // over FadeIn, and out over FadeOut up to Life after its last line.
        constexpr double Merge = 0.75;
        constexpr double FadeIn = 0.15;
        constexpr double FadeOut = 1.0;
        constexpr double Life = 4.0;

#ifdef NDEBUG
        constexpr bool DebugBuild = false;
#else
        constexpr bool DebugBuild = true;
#endif
        constexpr bool ToastsAtStart = DebugBuild;

        constexpr const char* BuildName(bool debug) noexcept
        {
            return debug ? "debug" : "release";
        }

        // What follows a tag, nearer white than it.
        Colour Lighter(Colour tint) noexcept
        {
            return { (tint[0] + 1.f) * 0.5f, (tint[1] + 1.f) * 0.5f, (tint[2] + 1.f) * 0.5f, tint[3] };
        }

        // A scene of the overlays': over the others, leaving the game the input, with its
        // text nodes edited in place.
        class LogScene : public Scene
        {
        public:
            LogScene(runner::LogFeed& logFeed, text::NativeFont* nativeFont) :
                feed(logFeed),
                font(nativeFont ? TextFont(*nativeFont) : TextFont())
            {
                SetLayer(SceneLayer::Overlay);
                SetModal(false);
                SetInteractive(false);
                request = feed.Request(WatchedJITLogs, WatchedKernelLogs);
            }

            ~LogScene() override
            {
                feed.Release(request);
            }

            LogScene(const LogScene&) = delete;
            LogScene& operator=(const LogScene&) = delete;

        protected:
            NodeID AddText(NodeID parent, std::string_view name, float size, Colour tint, Point align, Length width = Length::Fit())
            {
                NodeTree& tree = GetNodes();
                const NodeID node = tree.Create(parent, name);
                Layout& layout = tree.EditLayout(node);
                layout.Width = width;
                layout.Height = Length::Fit();
                layout.Align = align;
                tree.Add<Text>(node, Text{ .Value = {}, .Size = size, .Tint = tint, .Align = align, .Font = font });
                return node;
            }

            // Sets node's text to value and tint where they differ, its string reused.
            void Show(NodeID node, std::string_view value, Colour tint)
            {
                const Text* const shown = GetNodes().GetComponent<Text>(node);
                if (shown->Value != value)
                {
                    GetNodes().Edit<Text>(node)->Value.assign(value);
                }
                if (shown->Tint != tint)
                {
                    GetNodes().Edit<Text>(node)->Tint = tint;
                }
            }

            runner::LogFeed& feed;
            TextFont font;
            // The lines read at the last update, their strings reused at the next.
            std::vector<runner::LogEntry> batch;
            std::uint64_t read = 0;
            // What each value is formatted into before show compares it.
            std::string scratch;

        private:
            std::uint32_t request = 0;
        };

        class ConsoleScene final : public LogScene
        {
        public:
            ConsoleScene(runner::LogFeed& logFeed, text::NativeFont* nativeFont) :
                LogScene(logFeed, nativeFont)
            {
                Build();
            }

        protected:
            void Update(const FrameTime&, SceneInput&) override
            {
                read = feed.Read(read, batch);
                if (batch.empty())
                {
                    return;
                }
                // Only the lines that still show.
                const std::size_t skipped = batch.size() > ConsoleRows ? batch.size() - ConsoleRows : 0;
                for (std::size_t index = skipped; index < batch.size(); index++)
                {
                    runner::LogEntry& kept = recent[next];
                    const runner::LogEntry& line = batch[index];
                    kept.Sequence = line.Sequence;
                    kept.Source = line.Source;
                    kept.Category = line.Category;
                    kept.Seconds = line.Seconds;
                    kept.Text.assign(line.Text);
                    next = (next + 1) % ConsoleRows;
                    count = std::min(count + 1, ConsoleRows);
                }
                for (std::size_t row = 0; row < ConsoleRows; row++)
                {
                    ShowRow(row);
                }
            }

        private:
            struct Row
            {
                NodeID Time;
                NodeID Tag;
                NodeID Message;
            };

            // The rows are filled from the bottom, the newest line last.
            void ShowRow(std::size_t row)
            {
                const Row& rowNodes = rows[row];
                const std::size_t empty = ConsoleRows - count;
                if (row < empty)
                {
                    Show(rowNodes.Time, {}, Faint);
                    Show(rowNodes.Tag, {}, White);
                    Show(rowNodes.Message, {}, White);
                    return;
                }
                const runner::LogEntry& line = recent[(next + ConsoleRows - count + row - empty) % ConsoleRows];
                const LogStyle style = LogStyle::Of(line);
                scratch.clear();
                std::format_to(std::back_inserter(scratch), "{:9.3f}", line.Seconds);
                Show(rowNodes.Time, scratch, Faint);
                Show(rowNodes.Tag, style.Tag, style.Tint);
                scratch.clear();
                AppendCut(scratch, style.Message, ConsoleChars);
                Show(rowNodes.Message, scratch, Lighter(style.Tint));
            }

            void Build()
            {
                NodeTree& tree = GetNodes();
                const NodeID panel = tree.Create(tree.GetRoot(), "console");
                Layout& panelLayout = tree.EditLayout(panel);
                panelLayout.Width = Length::Fixed(ConsoleWidth);
                panelLayout.Height = Length::Fit();
                panelLayout.Margin = Edges::All(ScreenMargin);
                panelLayout.Align = { 1.f, 0.f };
                tree.Add<Fill>(tree.Create(panel, "curtain"), Fill{ .Tint = Curtain });

                const NodeID frame = tree.Create(panel, "frame");
                Layout& frameLayout = tree.EditLayout(frame);
                frameLayout.Height = Length::Fit();
                frameLayout.Padding = ConsolePadding;
                tree.Add<Stack>(frame, Stack{ .Spacing = 6.f });

                const NodeID heading = tree.Create(frame, "heading");
                tree.EditLayout(heading).Height = Length::Fit();
                Show(AddText(heading, "title", ConsoleHeading, White, { 0.f, 0.5f }), "LOG", White);
                Show(AddText(heading, "keys", ConsoleText, Faint, { 1.f, 0.5f }), "F8", Faint);
                if (feed.GetBuiltJITCategories() == 0)
                {
                    Show(AddText(frame, "note", ConsoleText, Faint, { 0.f, 0.f }), "bJIT log not built in: -DBJIT_LOGGING=ON", Faint);
                }

                const NodeID lines = tree.Create(frame, "lines");
                tree.EditLayout(lines).Height = Length::Fit();
                tree.Add<Stack>(lines, Stack{});
                for (std::size_t row = 0; row < ConsoleRows; row++)
                {
                    const NodeID line = tree.Create(lines, "line");
                    tree.EditLayout(line).Height = Length::Fixed(ConsoleLine);
                    tree.Add<Stack>(line, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 8.f });
                    rows[row] = { .Time = AddText(line, "time", ConsoleText, Faint, { 1.f, 0.5f }, Length::Fixed(TimeWidth)), .Tag = AddText(line, "tag", ConsoleText, White, { 0.f, 0.5f }, Length::Fixed(TagWidth)), .Message = AddText(line, "message", ConsoleText, White, { 0.f, 0.5f }) };
                }
            }

            std::array<Row, ConsoleRows> rows = {};
            // The lines shown, a ring whose next slot is next.
            std::array<runner::LogEntry, ConsoleRows> recent = {};
            std::size_t next = 0;
            std::size_t count = 0;
        };

        class ToastScene final : public LogScene
        {
        public:
            ToastScene(runner::LogFeed& logFeed, text::NativeFont* nativeFont) :
                LogScene(logFeed, nativeFont)
            {
                // Only what comes from now.
                read = feed.GetLast();
                NodeTree& tree = GetNodes();
                list = tree.Create(tree.GetRoot(), "toasts");
                Layout& layout = tree.EditLayout(list);
                layout.Width = Length::Fixed(ToastWidth);
                layout.Height = Length::Fit();
                layout.Margin = Edges::All(ScreenMargin);
                layout.Align = { 1.f, 1.f };
                tree.Add<Stack>(list, Stack{ .Spacing = ToastSpacing });
            }

        protected:
            void Update(const FrameTime& time, SceneInput&) override
            {
                read = feed.Read(read, batch);
                for (std::size_t index = 0; index < batch.size(); index++)
                {
                    Note(batch[index], index, time.Time);
                }
                for (Toast& toast : toasts)
                {
                    if (toast.Line != NoLine)
                    {
                        ShowToast(toast);
                        toast.Line = NoLine;
                    }
                }
                Fade(time.Time);
            }

        private:
            static constexpr std::size_t NoLine = static_cast<std::size_t>(-1);

            struct Toast
            {
                NodeID Node;
                NodeID Bar;
                NodeID Tag;
                NodeID Message;
                runner::LogSource Source = runner::LogSource::Runner;
                std::uint32_t Category = 0;
                // The message's leading word, which tells lines of a category apart.
                std::string Kind;
                std::uint32_t Count = 0;
                double Born = 0.0;
                double Last = 0.0;
                // The batch's line it shows next, NoLine once shown.
                std::size_t Line = NoLine;
            };

            // bJIT's and bKRNL's lines come in kinds, many at a time; bRunner's and the mods'
            // are each worth a note.
            static bool Merges(runner::LogSource source) noexcept
            {
                return source == runner::LogSource::JIT || source == runner::LogSource::Kernel;
            }

            // A line's leading word, where it starts with a letter: "lifted", "lowered",
            // "opened". Lines that start with an address are of one kind.
            static std::string_view KindOf(std::string_view text) noexcept
            {
                if (text.empty() || !std::isalpha(static_cast<unsigned char>(text.front())))
                {
                    return {};
                }
                return text.substr(0, text.find(' '));
            }

            void Note(const runner::LogEntry& line, std::size_t index, double now)
            {
                if (Merges(line.Source))
                {
                    const auto same = std::ranges::find_if(toasts, [&](const Toast& toast)
                    {
                        return toast.Source == line.Source && toast.Category == line.Category && toast.Kind == KindOf(line.Text) && now - toast.Last < Merge;
                    });
                    if (same != toasts.end())
                    {
                        same->Count++;
                        same->Last = now;
                        same->Line = index;
                        return;
                    }
                }
                if (toasts.size() == ToastCount)
                {
                    GetNodes().Destroy(toasts.front().Node);
                    toasts.erase(toasts.begin());
                }
                toasts.push_back(Make(line, index, now));
            }

            Toast Make(const runner::LogEntry& line, std::size_t index, double now)
            {
                NodeTree& tree = GetNodes();
                const NodeID node = tree.Create(list, "toast");
                tree.EditLayout(node).Height = Length::Fit();
                tree.EditTransform(node).Opacity = 0.f;
                tree.Add<Fill>(tree.Create(node, "curtain"), Fill{ .Tint = Curtain });
                const NodeID row = tree.Create(node, "row");
                Layout& rowLayout = tree.EditLayout(row);
                rowLayout.Height = Length::Fit();
                rowLayout.Padding = ToastPadding;
                tree.Add<Stack>(row, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 10.f });
                const NodeID bar = tree.Create(row, "bar");
                tree.EditLayout(bar).Width = Length::Fixed(ToastBar);
                tree.Add<Fill>(bar, Fill{ .Tint = White });
                return { .Node = node, .Bar = bar, .Tag = AddText(row, "tag", ToastText, White, { 0.f, 0.5f }), .Message = AddText(row, "message", ToastText, White, { 0.f, 0.5f }), .Source = line.Source, .Category = line.Category, .Kind = std::string(KindOf(line.Text)), .Count = 1, .Born = now, .Last = now, .Line = index };
            }

            void ShowToast(const Toast& toast)
            {
                const LogStyle style = LogStyle::Of(batch[toast.Line]);
                if (GetNodes().GetComponent<Fill>(toast.Bar)->Tint != style.Tint)
                {
                    GetNodes().Edit<Fill>(toast.Bar)->Tint = style.Tint;
                }
                scratch.assign(style.Tag);
                if (toast.Count > 1)
                {
                    std::format_to(std::back_inserter(scratch), " x{}", toast.Count);
                }
                Show(toast.Tag, scratch, style.Tint);
                scratch.clear();
                AppendCut(scratch, style.Message, ToastChars);
                Show(toast.Message, scratch, Lighter(style.Tint));
            }

            void Fade(double now)
            {
                std::erase_if(toasts, [&](const Toast& toast)
                {
                    const double left = Life - (now - toast.Last);
                    if (left <= 0.0)
                    {
                        GetNodes().Destroy(toast.Node);
                        return true;
                    }
                    const auto opacity = static_cast<float>(std::min({ 1.0, (now - toast.Born) / FadeIn, left / FadeOut }));
                    if (GetNodes().GetTransform(toast.Node).Opacity != opacity)
                    {
                        GetNodes().EditTransform(toast.Node).Opacity = opacity;
                    }
                    return false;
                });
            }

            NodeID list;
            // Oldest first, as their nodes are.
            std::vector<Toast> toasts;
        };
    }

    LogOverlays::LogOverlays(FrameEnd& frameEnd, scene::SceneManager& sceneManager, runner::LogFeed* logFeed, runner::Input* hostInput, text::NativeFont* nativeFont) :
        scenes(sceneManager),
        feed(logFeed),
        input(hostInput),
        font(nativeFont)
    {
        frameEnd.Add("the log overlays", [this]
        {
            Frame();
        });
    }

    LogOverlays::~LogOverlays()
    {
        Hide(console);
        Hide(toasts);
    }

    bool LogOverlays::Pressed(Toggle& toggle, input::KeyCode key)
    {
        const bool held = input->IsKeyHeld(key);
        const bool pressed = held && !toggle.Held;
        toggle.Held = held;
        return pressed;
    }

    void LogOverlays::Hide(Toggle& toggle)
    {
        if (toggle.Shown && scenes.Contains(toggle.Shown))
        {
            scenes.Remove(*toggle.Shown);
        }
        toggle.Shown = nullptr;
    }

    void LogOverlays::Frame()
    {
        if (!feed)
        {
            return;
        }
        // Debug builds start with the toasts shown, as does a runtime built apart from
        // bRunner, which would otherwise run slower with nothing to say why: the warning
        // comes once the toasts show, to be their first.
        if (!std::exchange(started, true))
        {
            const bool mismatched = foundry::GetRunner().DebugBuild != DebugBuild;
            if (ToastsAtStart || mismatched)
            {
                toasts.Shown = &scenes.Push<ToastScene>(*feed, font);
            }
            if (mismatched)
            {
                Logger::Warn("runtime: {} build loaded by {} bRunner", BuildName(DebugBuild), BuildName(foundry::GetRunner().DebugBuild));
            }
        }
        if (!input)
        {
            return;
        }
        // Taken off by the stack: forgotten at once, before another scene can be made where
        // it was.
        for (Toggle* const toggle : { &console, &toasts })
        {
            if (toggle->Shown && !scenes.Contains(toggle->Shown))
            {
                toggle->Shown = nullptr;
            }
        }
        if (Pressed(console, input::keys::F8))
        {
            if (console.Shown)
            {
                Hide(console);
                Logger::Info("ui: log console closed");
            }
            else
            {
                console.Shown = &scenes.Push<ConsoleScene>(*feed, font);
                Logger::Info("ui: log console open");
            }
        }
        if (Pressed(toasts, input::keys::F9))
        {
            if (toasts.Shown)
            {
                Hide(toasts);
                Logger::Info("ui: log toasts closed");
            }
            else
            {
                toasts.Shown = &scenes.Push<ToastScene>(*feed, font);
                Logger::Info("ui: log toasts open");
            }
        }
    }
}
