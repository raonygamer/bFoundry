#include <foundry/game/Services.hpp>

#include <foundry/Game.hpp>
#include <foundry/Native.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/mods/ModSession.hpp>

namespace foundry::game
{
    namespace
    {
        /// @param owner Active module context.
        /// @param name Registry key.
        /// @return Mapped location or zero.
        std::uint32_t Lookup(void* owner, const char* name) noexcept
        {
            try
            {
                if (name)
                    if (const auto symbol = static_cast<ModContext*>(owner)->Symbols.Find(name))
                        return symbol->GetAddress();
            }
            catch (...)
            {
            }
            return 0;
        }

        /// @param owner Active module context.
        /// @param address USA location.
        /// @param signature Expected pattern or an empty string.
        /// @return Mapped location when verified, zero otherwise.
        std::uint32_t Map(void* owner, std::uint32_t address, const char* signature) noexcept
        {
            if (!address || !signature)
                return 0;
            try
            {
                const auto& context = *static_cast<ModContext*>(owner);
                const auto mapped = context.Host.Address(address);
                if (!*signature || CodeSearch(*context.Runner.Machine).Matches(mapped, signature))
                    return mapped;
            }
            catch (...)
            {
            }
            return 0;
        }

        /// @param owner Active module context.
        /// @param address Mapped location.
        /// @param output Destination in caller memory.
        /// @param bytes Number of bytes requested.
        /// @return One after a complete read.
        std::uint32_t Copy(void* owner, std::uint32_t address, void* output, std::uint32_t bytes) noexcept
        {
            try
            {
                return output && static_cast<ModContext*>(owner)->Runner.Machine->ReadMemory(address, { static_cast<std::byte*>(output), bytes });
            }
            catch (...)
            {
                return 0;
            }
        }

        /// Retain the startup gate alongside the borrowed hook group.
        struct HookRegistration
        {
            mods::ModSession& Session; ///< Registration scope.
            HookGroup& Group;          ///< Drained before module destruction.
            Hooks Table;               ///< Borrowed until unload.
        };

        /// @param owner Hook registration scope.
        /// @param address Verified instruction.
        /// @param object Callback state.
        /// @param callback Register observer.
        /// @return One after registration.
        std::uint32_t Add(void* owner, std::uint32_t address, void* object, Hooks::Callback callback) noexcept
        {
            auto& registration = *static_cast<HookRegistration*>(owner);
            if (!address || !callback || !registration.Session.IsStarting())
                return 0;
            try
            {
                registration.Group.HookInstruction(address, [object, callback](bjit::hook::InstructionContext& state)
                {
                    using enum bjit::guest::Register;
                    const Instruction current = {
                        state.GetAddress(), state.GetThread(),
                        &state.GetRegister(EAX), &state.GetRegister(ECX), &state.GetRegister(EDX), &state.GetRegister(EBX),
                        &state.GetRegister(ESP), &state.GetRegister(EBP), &state.GetRegister(ESI), &state.GetRegister(EDI), &state.GetFlags()
                    };
                    callback(object, &current);
                });
                return 1;
            }
            catch (...)
            {
                return 0;
            }
        }
    }

    void InstallServices(mods::ModSession& activation, ModContext& context)
    {
        activation.Provide(std::make_shared<Symbols>(&context, Lookup, Map));
        activation.Provide(std::make_shared<Memory>(&context, Copy));
        auto registration = std::make_shared<HookRegistration>(activation, context.Hooks, Hooks{});
        registration->Table = { registration.get(), Add };
        activation.Provide(std::shared_ptr<Hooks>(registration, &registration->Table));
    }
}
