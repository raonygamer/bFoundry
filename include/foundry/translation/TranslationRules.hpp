#pragma once

#include <foundry/Export.hpp>

#include <foundry/translation/GammaRampCache.hpp>

#include <bjit/translate/Rule.hpp>

#include <optional>
#include <vector>

namespace bjit::guest
{
    class Machine;
}

namespace foundry::translation
{
    /// Registers the title's translation rules before execution and removes them at shutdown.
    class FOUNDRY_API TranslationRules
    {
    public:
        /// Installs the mesh, trigonometric, conversion and display optimizations where their code matches.
        ///
        /// @param guestMachine Translator for the running release, kept alive until the rules are removed.
        /// @param cacheGamma Whether the title still builds its own display ramp.
        explicit TranslationRules(bjit::guest::Machine& guestMachine, bool cacheGamma = true);
        /// @param id Registration in the current machine.
        /// @return Whether the runtime installed the rule.
        bool Owns(bjit::translate::RuleID id) const;
        /// Withdraws all rules from the machine.
        ~TranslationRules();

        /// Keeps removal of the registrations with their original owner.
        TranslationRules(const TranslationRules&) = delete;
        /// Keeps removal of the registrations with their original owner.
        TranslationRules& operator=(const TranslationRules&) = delete;

    private:
        bjit::guest::Machine& machine;              ///< The translator owning the registrations.
        std::optional<GammaRampCache> gammaRamp;    ///< Reuses completed title ramps until the hooks are removed.
        std::vector<bjit::translate::RuleID> rules; ///< Registrations owned by the runtime.
    };
}
