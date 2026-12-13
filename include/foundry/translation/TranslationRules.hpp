#pragma once

#include <foundry/Export.hpp>

#include <bjit/translate/Rule.hpp>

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
        /// Registers the mesh and trigonometric rules and the conversion rule where its code matches.
        ///
        /// @param guestMachine Translator for the running release, kept alive until the rules are removed.
        explicit TranslationRules(bjit::guest::Machine& guestMachine);
        /// Withdraws all rules from the machine.
        ~TranslationRules();

        /// Keeps removal of the registrations with their original owner.
        TranslationRules(const TranslationRules&) = delete;
        /// Keeps removal of the registrations with their original owner.
        TranslationRules& operator=(const TranslationRules&) = delete;

    private:
        bjit::guest::Machine& machine;              ///< The translator owning the registrations.
        std::vector<bjit::translate::RuleID> rules; ///< Registrations owned by the runtime.
    };
}
