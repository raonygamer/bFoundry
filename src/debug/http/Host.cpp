#include <foundry/debug/http/Command.hpp>

#include <bjit/Magnum.hpp>
#include <bjit/guest/Machine.hpp>
#include <foundry/Runner.hpp>
#include <foundry/Runtime.hpp>
#include <foundry/debug/MissionTools.hpp>
#include <foundry/debug/Performance.hpp>
#include <foundry/debug/http/ModCommand.hpp>

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace foundry::debug::http
{
    namespace
    {
        using namespace bjit::guest;

        /// @param state Immutable guest stop.
        /// @return JSON using guest values and an explicitly labelled host resume address.
        JSON Snapshot(const DebugSnapshot& state)
        {
            constexpr std::array Reasons = { "pause", "breakpoint", "step" };
            const auto& r = state.Registers;
            JSON result = {
                { "thread", state.Thread },
                { "sequence", state.Sequence },
                { "next", state.Next },
                { "host_resume", state.HostResume },
                { "eax", r.EAX },
                { "ecx", r.ECX },
                { "edx", r.EDX },
                { "ebx", r.EBX },
                { "esp", r.ESP },
                { "ebp", r.EBP },
                { "esi", r.ESI },
                { "edi", r.EDI },
                { "eip", r.EIP },
                { "eflags", r.EFLAGS },
                { "mxcsr", state.MXCSR },
                { "fpu_control", state.FPUControl },
                { "fpu_status", state.FPUStatus },
                { "fpu_tags", state.FPUTags },
                { "st", state.ST },
            };
            result["reason"] = Reasons.at(std::to_underlying(state.Reason));
            for (const auto& lane : state.XMM)
            {
                result["xmm"].push_back({ lane.U32[0], lane.U32[1], lane.U32[2], lane.U32[3] });
            }
            return result;
        }

        /// @param source On-demand process sampler.
        /// @return Latest reading including heap occupancy and per-thread percentages.
        JSON System(Performance& source)
        {
            const auto sample = source.GetLatest();
            if (!sample || sample->History.empty())
                return { { "sampling", true } };
            const auto& point = sample->History.back();
            JSON result = { { "threads", JSON::array() } };
            if (point.CPU)
                result["cpu"] = *point.CPU;
            if (point.Resident)
                result["resident"] = *point.Resident;
            if (point.Heap)
            {
                const auto& h = *point.Heap;
                result["heap"] = {
                    { "address", h.Address },
                    { "reserved", h.Reserved },
                    { "committed", h.Committed },
                    { "free", h.Free },
                    { "occupied", h.Committed - h.Free },
                    { "segments", h.Segments },
                    { "large_blocks", h.LargeBlocks },
                };
            }
            for (const auto& thread : sample->Threads)
            {
                auto& row = result["threads"].emplace_back(JSON{ { "id", thread.ID }, { "name", thread.Name }, { "runner", thread.Runner }, { "pinned", thread.Pinned } });
                if (thread.Percent)
                    row["cpu"] = *thread.Percent;
            }
            return result;
        }

        /// @param trace Published immutable step.
        /// @return Motion, contacts and joint graph at a single solver boundary.
        JSON Physics(const std::shared_ptr<const PhysicsStep>& trace)
        {
            if (!trace)
                return { { "error", "no recorded step at that offset" } };
            JSON result = {
                { "sequence", trace->Sequence },
                { "world", trace->World },
                { "fixed", trace->Fixed },
                { "rest_limit", trace->RestLimit },
                { "seconds", trace->Seconds },
                { "gravity", trace->Gravity },
                { "pairs", trace->Candidates },
                { "body_count", trace->BodyCount },
                { "joint_count", trace->JointCount },
                { "contact_count", trace->ContactCount },
                { "bodies", JSON::array() },
                { "joints", JSON::array() },
                { "contacts", JSON::array() },
            };
            for (const auto& body : trace->Bodies)
            {
                result["bodies"].push_back({
                    { "address", body.Address },
                    { "id", body.ID },
                    { "flags", body.Flags },
                    { "position", body.Position },
                    { "linear", body.Linear },
                    { "angular", body.Angular },
                    { "impulse", body.Impulse },
                });
            }
            for (const auto& joint : trace->Joints)
            {
                result["joints"].push_back({ { "a", joint.A }, { "b", joint.B }, { "position_a", joint.PositionA }, { "position_b", joint.PositionB } });
            }
            for (const auto& point : trace->Contacts)
            {
                result["contacts"].push_back({
                    { "a", point.A },
                    { "b", point.B },
                    { "point_a", point.PointA },
                    { "point_b", point.PointB },
                    { "normal", point.Normal },
                    { "relative", point.Relative },
                });
            }
            return result;
        }
    }

    std::uint32_t Command::Number(const char* key) const
    {
        const auto& value = Arguments.at(key);
        if (!value.is_number_unsigned() || value.get<std::uint64_t>() > UINT32_MAX)
        {
            throw std::invalid_argument(key);
        }
        return value.get<std::uint32_t>();
    }

    bool Command::ReadOnly() const
    {
        if (ModCommand::IsRoute(Name))
        {
            return ModCommand::OnlyReads(Name);
        }
        return Name == "commands" || Name == "functions" || Name == "function" || Name == "status" || Name == "breakpoints" || Name == "threads" || Name == "snapshot" || Name == "code" || Name == "memory" ||
               Name == "system" || Name == "blocks" || Name == "rules" || Name == "physics" || Name == "mission" || Name == "scene" || Name == "missions" || Name == "films" ||
               Name == "enemies" || Name == "spawns" || Name == "settings" || Name == "hooks" || Name == "pages";
    }

    bool Command::OnTitle() const
    {
        return ModCommand::IsRoute(Name) || Name == "mission" || Name == "scene" || Name == "missions" || Name == "films" || Name == "enemies" || Name == "spawns" || Name == "settings" ||
               Name == "hooks" || Name == "pages" || Name == "record" || Name == "hook" || Name == "option" || Name == "start" || Name == "scenario" ||
               Name == "film" || Name == "camera" || Name == "player" || Name == "enemy" || Name == "experiment" || Name == "page";
    }

    JSON Command::Host() const
    {
        auto& machine = *GetRunner().Machine;
        auto* debugger = machine.GetDebugger();
        const auto id = Arguments.contains("thread") ? Number("thread") : 0;
        if (Name == "status")
            return { { "api", 1 }, { "debugger", debugger != nullptr }, { "version", GetRunner().Startup.RunnerVersion } };
        if (Name == "commands")
            return ModCommand::Describe();
        if (Name == "system")
            return System(Owner.GetPerformance());
        if (Name == "physics")
        {
            const auto& trace = Owner.GetMissionTools().GetPhysics();
            if (Arguments.value("capture", false))
            {
                const auto result = trace.GetCapture();
                if (result.Error)
                    return { { "error", result.Error } };
                if (!result.Data)
                    return { { "pending", true } };
                return result.Data->Encode();
            }
            return Physics(trace.GetStep(Arguments.contains("ago") ? Number("ago") : 0));
        }
        if (Name == "functions" || Name == "function" || Name == "emitfunction" || Name == "invalidatefunction")
        {
            return Functions();
        }
        if (Name == "code")
        {
            Address address = Number("address");
            const auto count = Arguments.contains("count") ? Number("count") : 16;
            if (!count || count > 128)
                throw std::invalid_argument("count");
            auto instructions = JSON::array();
            for (std::uint32_t i = 0; i < count; ++i)
            {
                const auto decoded = machine.Disassemble(address);
                if (!decoded)
                    break;
                instructions.push_back({ { "address", address }, { "length", decoded->Length }, { "text", decoded->Text } });
                if (address > UINT32_MAX - decoded->Length)
                    break;
                address += decoded->Length;
            }
            return instructions;
        }
        if (Name == "memory")
        {
            const auto address = Number("address");
            const auto count = Arguments.contains("bytes") ? Number("bytes") : 16;
            if (!count || count > 4096 || address > UINT32_MAX - (count - 1))
                throw std::invalid_argument("bytes");
            std::vector<std::uint8_t> bytes(count);
            if (!machine.ReadMemory(address, std::as_writable_bytes(std::span(bytes))))
                return { { "error", "guest range unavailable" } };
            return { { "address", address }, { "bytes", bytes } };
        }
        if (Name == "blocks")
        {
            const auto first = Arguments.contains("first") ? Number("first") : 0;
            const auto all = machine.GetTranslations();
            auto entries = JSON::array();
            for (std::size_t i = first; i < all.size() && entries.size() < 128; ++i)
            {
                const auto& block = all[i];
                entries.push_back({ { "entry", block.Entry }, { "size", block.Size }, { "instructions", block.Instructions }, { "original", block.Bypass } });
            }
            return { { "total", all.size() }, { "entries", std::move(entries) } };
        }
        if (Name == "invalidate")
        {
            const auto entry = Number("entry");
            if (!machine.GetTranslationAt(entry))
                return { { "error", "unknown block entry" } };
            machine.Retranslate(entry, 1);
            return { { "ok", true } };
        }
        using namespace bjit::magnum;
        if (Name == "rules")
        {
            auto rules = JSON::array();
            for (const auto& rule : machine.GetTranslationRules())
            {
                rules.push_back({
                    { "id", std::to_underlying(rule.ID) },
                    { "name", rule.Name },
                    { "owner", Owner.OwnsRule(rule.ID) ? "bFoundry" : "external" },
                    { "enabled", rule.Enabled },
                });
            }
            const auto mode = GetMode();
            return { { "t1", UsesT1(mode) }, { "t2", UsesT2(mode) }, { "rules", std::move(rules) }, { "locked", debugger != nullptr } };
        }
        if (Name == "rebuild")
        {
            if (debugger || !Arguments.at("confirm").get<bool>())
            {
                return { { "error", "requires ordinary translations and explicit confirmation" } };
            }
            machine.Retranslate(0, UINT32_MAX);
            return { { "ok", true } };
        }
        if (Name == "rule")
        {
            return { { "ok", machine.SetTranslationRuleEnabled(static_cast<bjit::translate::RuleID>(Number("id")), Arguments.at("enabled").get<bool>()) } };
        }
        if (Name == "magnum")
        {
            if (debugger)
                return { { "error", "instruction debugging requires original boundaries" } };
            const bool t1 = Arguments.at("t1").get<bool>();
            const bool t2 = Arguments.at("t2").get<bool>();
            const auto single = t1 ? Mode::T1Only : Mode::T2Only;
            const auto both = t1 ? Mode::AtTranslation : Mode::Off;
            SetMode(t1 == t2 ? both : single);
            return { { "ok", true } };
        }
        if (!debugger)
            return { { "error", "launch with --debugger for instruction controls" } };
        if (Name == "breakpoints")
        {
            auto result = JSON::array();
            for (const auto& point : debugger->GetBreakpoints())
            {
                result.push_back({ { "address", point.Location }, { "thread", point.Thread } });
            }
            return result;
        }
        if (Name == "threads")
        {
            auto result = JSON::array();
            for (const auto& thread : debugger->GetThreads())
            {
                constexpr std::array States = { "running", "pausing", "paused", "stepping", "paced" };
                result.push_back({
                    { "id", thread.ID },
                    { "state", States.at(std::to_underlying(thread.Status)) },
                    { "sequence", thread.Sequence },
                    { "binding", thread.Binding },
                });
            }
            return result;
        }
        if (Name == "snapshot")
        {
            if (const auto state = debugger->GetSnapshot(id))
                return Snapshot(*state);
            return { { "error", "thread is not stopped" } };
        }
        if (Name == "pause")
            return { { "ok", debugger->Pause(id) } };
        if (Name == "resume")
        {
            const bool resumed = debugger->Resume(id);
            if (resumed && !id)
                Owner.DismissInstructionPanel();
            return { { "ok", resumed } };
        }
        if (Name == "pace" && id)
            return { { "ok", debugger->Pace(id, Number("rate")) } };
        if (Name == "step" && id)
        {
            const auto kind = Arguments.value("kind", "into");
            if (kind == "into")
                return { { "ok", debugger->Step(id, StepKind::Into) } };
            if (kind == "over")
                return { { "ok", debugger->Step(id, StepKind::Over) } };
            if (kind == "out")
                return { { "ok", debugger->Step(id, StepKind::Out) } };
        }
        if (Name == "breakpoint")
        {
            const auto address = Number("address");
            const bool set = Arguments.at("enabled").get<bool>();
            if (set && !machine.Disassemble(address))
                return { { "error", "unreadable guest instruction" } };
            return { { "ok", set ? debugger->AddBreakpoint(address, id) : debugger->RemoveBreakpoint(address, id) } };
        }
        throw std::invalid_argument("command");
    }
}
