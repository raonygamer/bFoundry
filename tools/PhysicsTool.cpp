#include <foundry/debug/SolverReplay.hpp>

#include <nlohmann/json.hpp>

#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
    using foundry::debug::ReplayMetrics;
    using foundry::debug::SolverCapture;
    using foundry::debug::SolverReplay;
    using nlohmann::json;

    /// Command line controls for one reproducible replay.
    struct Options
    {
        foundry::debug::ReplayOptions Solve; ///< Material and row changes.
        std::uint32_t Steps = 1;             ///< Number of simulation updates.
        std::uint32_t Every = 1;             ///< Sample interval.
        std::vector<float> Durations;        ///< Repeating sequence of step lengths.
        std::optional<std::uint32_t> Body;   ///< Optional response slot to follow.
    };

    /// @tparam T Integer or real output.
    /// @param token Entire argument value.
    /// @return Parsed number without implicit trailing characters.
    template <typename T>
    T Number(std::string_view token)
    {
        T value;
        const auto end = token.data() + token.size();
        const auto result = std::from_chars(token.data(), end, value);
        if (result.ec != std::errc() || result.ptr != end || !std::isfinite(value))
            throw std::invalid_argument("invalid number");
        return value;
    }

    /// @tparam T Element type.
    /// @param list Comma-separated values.
    /// @return One or more numbers.
    template <typename T>
    std::vector<T> Numbers(std::string_view list)
    {
        std::vector<T> values;
        for (;;)
        {
            const auto cut = list.find(',');
            values.push_back(Number<T>(list.substr(0, cut)));
            if (cut == std::string_view::npos)
                return values;
            list.remove_prefix(cut + 1);
        }
    }

    /// @param value Row indices or the word none.
    /// @return Selected indices, empty to exclude the entire pool.
    std::vector<std::uint32_t> Rows(std::string_view value)
    {
        if (value == "none")
            return {};
        return Numbers<std::uint32_t>(value);
    }

    /// @param arguments Options after the capture filename.
    /// @return Validated replay parameters.
    Options Parse(std::span<char*> arguments)
    {
        Options options;
        for (const std::string_view argument : arguments)
        {
            const auto split = argument.find('=');
            const auto key = argument.substr(0, split);
            const auto value = split == std::string_view::npos ? std::string_view() : argument.substr(split + 1);
            if (key == "--steps")
                options.Steps = Number<std::uint32_t>(value);
            else if (key == "--every")
                options.Every = Number<std::uint32_t>(value);
            else if (key == "--hz")
            {
                options.Durations = Numbers<float>(value);
                for (auto& rate : options.Durations)
                {
                    if (rate < 30.f / foundry::fixes::FrameClock::MaximumSteps || rate > 1000000.f)
                        throw std::invalid_argument("frequency outside 5 to 1000000 Hz");
                    rate = 1.f / rate;
                }
            }
            else if (key == "--iterations")
                options.Solve.Iterations = Number<std::uint32_t>(value);
            else if (key == "--contacts")
                options.Solve.Contacts = Rows(value);
            else if (key == "--joints")
                options.Solve.Joints = Rows(value);
            else if (key == "--island")
                options.Solve.Island = Number<std::uint32_t>(value);
            else if (key == "--body")
                options.Body = Number<std::uint32_t>(value);
            else if (key == "--friction")
                options.Solve.Friction = Number<float>(value);
            else if (key == "--penetration")
                options.Solve.Penetration = Number<float>(value);
            else if (key == "--damping")
                options.Solve.Damping = Number<float>(value);
            else if (key == "--solver" && (value == "original" || value == "split"))
                options.Solve.Split = value == "split";
            else if (argument == "--unique")
                options.Solve.UniqueContacts = true;
            else if (argument == "--no-angular-limits")
                options.Solve.AngularLimits = false;
            else
                throw std::invalid_argument("unrecognized replay option");
        }
        if (!options.Steps || !options.Every)
            throw std::invalid_argument("zero step count or output interval");
        return options;
    }

    /// @param path Named JSON capture produced by the debugger.
    /// @return Simulation input with validated identifiers and vector lengths.
    SolverCapture Read(const std::filesystem::path& path)
    {
        if (std::filesystem::file_size(path) > 64 * 1024 * 1024)
            throw std::invalid_argument("capture exceeds 64 MiB");
        std::ifstream input(path);
        if (!input)
            throw std::runtime_error("cannot open capture");
        const auto data = json::parse(input, [](int depth, json::parse_event_t, json&)
        {
            if (depth > 12)
                throw std::invalid_argument("excessive capture nesting");
            return true;
        });
        return SolverCapture::Decode(data);
    }

    /// @param metrics Solver and body measurements.
    /// @param replay Current simulation for optional state reads.
    /// @param id Optional body slot.
    /// @return One record in the output stream.
    json Sample(const ReplayMetrics& metrics, const SolverReplay& replay, std::optional<std::uint32_t> id)
    {
        json result = {
            { "step", metrics.Index },
            { "time", metrics.Time },
            { "seconds", metrics.Seconds },
            { "contacts", metrics.Contacts },
            { "joints", metrics.Joints },
            { "height", metrics.Height },
            { "vertical_speed", metrics.VerticalSpeed },
            { "linear_energy", metrics.LinearEnergy },
            { "angular_energy", metrics.AngularEnergy },
            { "max_spin", metrics.PeakSpin },
            { "max_overlap", metrics.Penetration },
            { "max_anchor_gap", metrics.AnchorGap },
            { "last_linear_change", metrics.LinearChange },
            { "last_angular_change", metrics.AngularChange },
        };
        if (id)
        {
            const auto& body = replay.GetBody(*id);
            result["body"] = {
                { "id", body.ID },
                { "position", body.Position },
                { "orientation", body.Orientation },
                { "linear_step", body.Linear },
                { "angular_step", body.Angular },
                { "rest_count", body.RestCount },
            };
        }
        return result;
    }

    /// @param capture World and recorded references.
    /// @param options Independent experiment controls.
    /// @return Success after the control and every requested step complete.
    int Run(SolverCapture capture, const Options& options)
    {
        const auto control = SolverReplay(capture).Step();
        if (control.ResponseDifferences || control.IntegrationDifferences)
        {
            std::cerr << "physics: reference mismatch, responses " << control.ResponseDifferences << ", integrated bodies " << control.IntegrationDifferences << '\n';
            return 2;
        }
        SolverReplay replay(std::move(capture), options.Solve);
        std::cerr << "physics: reference matched, " << control.Contacts << " contacts, " << control.Joints << " active joints\n";
        if (options.Steps > 1)
            std::cerr << "physics: continuing with captured points and normals, collision detection disabled\n";
        for (std::uint32_t i = 0; i < options.Steps; ++i)
        {
            std::optional<float> duration;
            if (!options.Durations.empty())
                duration = options.Durations[i % options.Durations.size()];
            const auto metrics = replay.Step(duration);
            if (i % options.Every == 0 || i + 1 == options.Steps)
                std::cout << Sample(metrics, replay, options.Body).dump() << '\n';
        }
        return 0;
    }
}

/// Runs a solver capture without a live title.
/// @param argc Number of command line words.
/// @param argv Capture file followed by optional replay parameters.
/// @return Zero on success, two on a reference mismatch and one on error.
int main(int argc, char** argv)
{
    if (argc < 2 || std::string_view(argv[1]) == "--help")
    {
        std::cout << "bPhysics CAPTURE.json [--steps=N] [--every=N] [--hz=10,20,30,60,...] [--iterations=N]\n"
                     "  [--contacts=I,J|none] [--joints=I,J|none] [--island=ID] [--body=ID] [--unique]\n"
                     "  [--friction=F] [--damping=F] [--penetration=0..1] [--no-angular-limits]\n";
        return argc < 2 ? 1 : 0;
    }
    try
    {
        return Run(Read(argv[1]), Parse(std::span(argv + 2, static_cast<std::size_t>(argc - 2))));
    }
    catch (const std::exception& error)
    {
        std::cerr << "physics: " << error.what() << '\n';
        return 1;
    }
}
