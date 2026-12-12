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
        constexpr Colour Curtain = rgba(9, 16, 16, 0xD0);
        constexpr Colour Faint = rgba(0x6F, 0x91, 0x7C, 0xC0);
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

        constexpr const char* buildName(bool debug) noexcept
        {
            return debug ? "debug" : "release";
        }

        // What follows a tag, nearer white than it.
        Colour lighter(Colour tint) noexcept
        {
            return { (tint[0] + 1.f) * 0.5f, (tint[1] + 1.f) * 0.5f, (tint[2] + 1.f) * 0.5f, tint[3] };
        }

        // A scene of the overlays': over the others, leaving the game the input, with its
        // text nodes edited in place.
        class LogScene : public Scene
        {
        public:
            LogScene(runner::LogFeed& feed, text::NativeFont* font) :
                m_Feed(feed),
                m_Font(font ? TextFont(*font) : TextFont())
            {
                setLayer(SceneLayer::Overlay);
                setModal(false);
                setInteractive(false);
                m_Request = m_Feed.request(WatchedJITLogs, WatchedKernelLogs);
            }

            ~LogScene() override
            {
                m_Feed.release(m_Request);
            }

            LogScene(const LogScene&) = delete;
            LogScene& operator=(const LogScene&) = delete;

        protected:
            NodeID text(NodeID parent, std::string_view name, float size, Colour tint, Point align, Length width = Length::fit())
            {
                NodeTree& tree = nodes();
                const NodeID node = tree.create(parent, name);
                Layout& layout = tree.editLayout(node);
                layout.Width = width;
                layout.Height = Length::fit();
                layout.Align = align;
                tree.add<Text>(node, Text{ .Value = {}, .Size = size, .Tint = tint, .Align = align, .Font = m_Font });
                return node;
            }

            // Sets node's text to value and tint where they differ, its string reused.
            void show(NodeID node, std::string_view value, Colour tint)
            {
                const Text* const shown = nodes().get<Text>(node);
                if (shown->Value != value)
                {
                    nodes().edit<Text>(node)->Value.assign(value);
                }
                if (shown->Tint != tint)
                {
                    nodes().edit<Text>(node)->Tint = tint;
                }
            }

            runner::LogFeed& m_Feed;
            TextFont m_Font;
            // The lines read at the last update, their strings reused at the next.
            std::vector<runner::LogLine> m_Batch;
            std::uint64_t m_Read = 0;
            // What each value is formatted into before show compares it.
            std::string m_Scratch;

        private:
            std::uint32_t m_Request = 0;
        };

        class ConsoleScene final : public LogScene
        {
        public:
            ConsoleScene(runner::LogFeed& feed, text::NativeFont* font) :
                LogScene(feed, font)
            {
                build();
            }

        protected:
            void update(const FrameTime&, SceneInput&) override
            {
                m_Read = m_Feed.read(m_Read, m_Batch);
                if (m_Batch.empty())
                {
                    return;
                }
                // Only the lines that still show.
                const std::size_t skipped = m_Batch.size() > ConsoleRows ? m_Batch.size() - ConsoleRows : 0;
                for (std::size_t index = skipped; index < m_Batch.size(); index++)
                {
                    runner::LogLine& kept = m_Recent[m_Next];
                    const runner::LogLine& line = m_Batch[index];
                    kept.Sequence = line.Sequence;
                    kept.Source = line.Source;
                    kept.Category = line.Category;
                    kept.Seconds = line.Seconds;
                    kept.Text.assign(line.Text);
                    m_Next = (m_Next + 1) % ConsoleRows;
                    m_Count = std::min(m_Count + 1, ConsoleRows);
                }
                for (std::size_t row = 0; row < ConsoleRows; row++)
                {
                    showRow(row);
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
            void showRow(std::size_t row)
            {
                const Row& nodes = m_Rows[row];
                const std::size_t empty = ConsoleRows - m_Count;
                if (row < empty)
                {
                    show(nodes.Time, {}, Faint);
                    show(nodes.Tag, {}, White);
                    show(nodes.Message, {}, White);
                    return;
                }
                const runner::LogLine& line = m_Recent[(m_Next + ConsoleRows - m_Count + row - empty) % ConsoleRows];
                const LogStyle style = LogStyle::of(line);
                m_Scratch.clear();
                std::format_to(std::back_inserter(m_Scratch), "{:9.3f}", line.Seconds);
                show(nodes.Time, m_Scratch, Faint);
                show(nodes.Tag, style.Tag, style.Tint);
                m_Scratch.clear();
                appendCut(m_Scratch, style.Message, ConsoleChars);
                show(nodes.Message, m_Scratch, lighter(style.Tint));
            }

            void build()
            {
                NodeTree& tree = nodes();
                const NodeID panel = tree.create(tree.root(), "console");
                Layout& panelLayout = tree.editLayout(panel);
                panelLayout.Width = Length::fixed(ConsoleWidth);
                panelLayout.Height = Length::fit();
                panelLayout.Margin = Edges::all(ScreenMargin);
                panelLayout.Align = { 1.f, 0.f };
                tree.add<Fill>(tree.create(panel, "curtain"), Fill{ .Tint = Curtain });

                const NodeID frame = tree.create(panel, "frame");
                Layout& frameLayout = tree.editLayout(frame);
                frameLayout.Height = Length::fit();
                frameLayout.Padding = ConsolePadding;
                tree.add<Stack>(frame, Stack{ .Spacing = 6.f });

                const NodeID heading = tree.create(frame, "heading");
                tree.editLayout(heading).Height = Length::fit();
                show(text(heading, "title", ConsoleHeading, White, { 0.f, 0.5f }), "LOG", White);
                show(text(heading, "keys", ConsoleText, Faint, { 1.f, 0.5f }), "F8", Faint);
                if (m_Feed.builtJITCategories() == 0)
                {
                    show(text(frame, "note", ConsoleText, Faint, { 0.f, 0.f }), "bJIT log not built in: -DBJIT_LOGGING=ON", Faint);
                }

                const NodeID lines = tree.create(frame, "lines");
                tree.editLayout(lines).Height = Length::fit();
                tree.add<Stack>(lines, Stack{});
                for (std::size_t row = 0; row < ConsoleRows; row++)
                {
                    const NodeID line = tree.create(lines, "line");
                    tree.editLayout(line).Height = Length::fixed(ConsoleLine);
                    tree.add<Stack>(line, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 8.f });
                    m_Rows[row] = { .Time = text(line, "time", ConsoleText, Faint, { 1.f, 0.5f }, Length::fixed(TimeWidth)), .Tag = text(line, "tag", ConsoleText, White, { 0.f, 0.5f }, Length::fixed(TagWidth)), .Message = text(line, "message", ConsoleText, White, { 0.f, 0.5f }) };
                }
            }

            std::array<Row, ConsoleRows> m_Rows = {};
            // The lines shown, a ring whose next slot is m_Next.
            std::array<runner::LogLine, ConsoleRows> m_Recent = {};
            std::size_t m_Next = 0;
            std::size_t m_Count = 0;
        };

        class ToastScene final : public LogScene
        {
        public:
            ToastScene(runner::LogFeed& feed, text::NativeFont* font) :
                LogScene(feed, font)
            {
                // Only what comes from now.
                m_Read = m_Feed.last();
                NodeTree& tree = nodes();
                m_List = tree.create(tree.root(), "toasts");
                Layout& layout = tree.editLayout(m_List);
                layout.Width = Length::fixed(ToastWidth);
                layout.Height = Length::fit();
                layout.Margin = Edges::all(ScreenMargin);
                layout.Align = { 1.f, 1.f };
                tree.add<Stack>(m_List, Stack{ .Spacing = ToastSpacing });
            }

        protected:
            void update(const FrameTime& time, SceneInput&) override
            {
                m_Read = m_Feed.read(m_Read, m_Batch);
                for (std::size_t index = 0; index < m_Batch.size(); index++)
                {
                    note(m_Batch[index], index, time.Time);
                }
                for (Toast& toast : m_Toasts)
                {
                    if (toast.Line != NoLine)
                    {
                        showToast(toast);
                        toast.Line = NoLine;
                    }
                }
                fade(time.Time);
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
            static bool merges(runner::LogSource source) noexcept
            {
                return source == runner::LogSource::JIT || source == runner::LogSource::Kernel;
            }

            // A line's leading word, where it starts with a letter: "lifted", "lowered",
            // "opened". Lines that start with an address are of one kind.
            static std::string_view kindOf(std::string_view text) noexcept
            {
                if (text.empty() || !std::isalpha(static_cast<unsigned char>(text.front())))
                {
                    return {};
                }
                return text.substr(0, text.find(' '));
            }

            void note(const runner::LogLine& line, std::size_t index, double now)
            {
                if (merges(line.Source))
                {
                    const auto same = std::ranges::find_if(m_Toasts, [&](const Toast& toast)
                    {
                        return toast.Source == line.Source && toast.Category == line.Category && toast.Kind == kindOf(line.Text) && now - toast.Last < Merge;
                    });
                    if (same != m_Toasts.end())
                    {
                        same->Count++;
                        same->Last = now;
                        same->Line = index;
                        return;
                    }
                }
                if (m_Toasts.size() == ToastCount)
                {
                    nodes().destroy(m_Toasts.front().Node);
                    m_Toasts.erase(m_Toasts.begin());
                }
                m_Toasts.push_back(make(line, index, now));
            }

            Toast make(const runner::LogLine& line, std::size_t index, double now)
            {
                NodeTree& tree = nodes();
                const NodeID node = tree.create(m_List, "toast");
                tree.editLayout(node).Height = Length::fit();
                tree.editTransform(node).Opacity = 0.f;
                tree.add<Fill>(tree.create(node, "curtain"), Fill{ .Tint = Curtain });
                const NodeID row = tree.create(node, "row");
                Layout& rowLayout = tree.editLayout(row);
                rowLayout.Height = Length::fit();
                rowLayout.Padding = ToastPadding;
                tree.add<Stack>(row, Stack{ .Direction = Stack::Axis::Horizontal, .Spacing = 10.f });
                const NodeID bar = tree.create(row, "bar");
                tree.editLayout(bar).Width = Length::fixed(ToastBar);
                tree.add<Fill>(bar, Fill{ .Tint = White });
                return { .Node = node, .Bar = bar, .Tag = text(row, "tag", ToastText, White, { 0.f, 0.5f }), .Message = text(row, "message", ToastText, White, { 0.f, 0.5f }), .Source = line.Source, .Category = line.Category, .Kind = std::string(kindOf(line.Text)), .Count = 1, .Born = now, .Last = now, .Line = index };
            }

            void showToast(const Toast& toast)
            {
                const LogStyle style = LogStyle::of(m_Batch[toast.Line]);
                if (nodes().get<Fill>(toast.Bar)->Tint != style.Tint)
                {
                    nodes().edit<Fill>(toast.Bar)->Tint = style.Tint;
                }
                m_Scratch.assign(style.Tag);
                if (toast.Count > 1)
                {
                    std::format_to(std::back_inserter(m_Scratch), " x{}", toast.Count);
                }
                show(toast.Tag, m_Scratch, style.Tint);
                m_Scratch.clear();
                appendCut(m_Scratch, style.Message, ToastChars);
                show(toast.Message, m_Scratch, lighter(style.Tint));
            }

            void fade(double now)
            {
                std::erase_if(m_Toasts, [&](const Toast& toast)
                {
                    const double left = Life - (now - toast.Last);
                    if (left <= 0.0)
                    {
                        nodes().destroy(toast.Node);
                        return true;
                    }
                    const auto opacity = static_cast<float>(std::min({ 1.0, (now - toast.Born) / FadeIn, left / FadeOut }));
                    if (nodes().transform(toast.Node).Opacity != opacity)
                    {
                        nodes().editTransform(toast.Node).Opacity = opacity;
                    }
                    return false;
                });
            }

            NodeID m_List;
            // Oldest first, as their nodes are.
            std::vector<Toast> m_Toasts;
        };
    }

    LogOverlays::LogOverlays(FrameEnd& frameEnd, scene::SceneManager& scenes, runner::LogFeed* feed, runner::Input* input, text::NativeFont* font) :
        m_Scenes(scenes),
        m_Feed(feed),
        m_Input(input),
        m_Font(font)
    {
        frameEnd.add("the log overlays", [this]
        {
            frame();
        });
    }

    LogOverlays::~LogOverlays()
    {
        hide(m_Console);
        hide(m_Toasts);
    }

    bool LogOverlays::pressed(Toggle& toggle, input::KeyCode key)
    {
        const bool held = m_Input->keyHeld(key);
        const bool pressed = held && !toggle.Held;
        toggle.Held = held;
        return pressed;
    }

    void LogOverlays::hide(Toggle& toggle)
    {
        if (toggle.Shown && m_Scenes.contains(toggle.Shown))
        {
            m_Scenes.remove(*toggle.Shown);
        }
        toggle.Shown = nullptr;
    }

    void LogOverlays::frame()
    {
        if (!m_Feed)
        {
            return;
        }
        // Debug builds start with the toasts shown, as does a runtime built apart from
        // bRunner, which would otherwise run slower with nothing to say why: the warning
        // comes once the toasts show, to be their first.
        if (!std::exchange(m_Started, true))
        {
            const bool mismatched = foundry::runner().DebugBuild != DebugBuild;
            if (ToastsAtStart || mismatched)
            {
                m_Toasts.Shown = &m_Scenes.push<ToastScene>(*m_Feed, m_Font);
            }
            if (mismatched)
            {
                Logger::warn("bFoundry is a {} build but bRunner is a {} one, so the game runs slower: build both with the same preset", buildName(DebugBuild), buildName(foundry::runner().DebugBuild));
            }
        }
        if (!m_Input)
        {
            return;
        }
        // Taken off by the stack: forgotten at once, before another scene can be made where
        // it was.
        for (Toggle* const toggle : { &m_Console, &m_Toasts })
        {
            if (toggle->Shown && !m_Scenes.contains(toggle->Shown))
            {
                toggle->Shown = nullptr;
            }
        }
        if (pressed(m_Console, input::keys::F8))
        {
            if (m_Console.Shown)
            {
                hide(m_Console);
                Logger::info("ui: log console closed");
            }
            else
            {
                m_Console.Shown = &m_Scenes.push<ConsoleScene>(*m_Feed, m_Font);
                Logger::info("ui: log console open");
            }
        }
        if (pressed(m_Toasts, input::keys::F9))
        {
            if (m_Toasts.Shown)
            {
                hide(m_Toasts);
                Logger::info("ui: log toasts closed");
            }
            else
            {
                m_Toasts.Shown = &m_Scenes.push<ToastScene>(*m_Feed, m_Font);
                Logger::info("ui: log toasts open");
            }
        }
    }
}
