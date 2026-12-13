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
        explicit TranslationRules(bjit::guest::Machine& recompiler);
        ~TranslationRules();

        TranslationRules(const TranslationRules&) = delete;
        TranslationRules& operator=(const TranslationRules&) = delete;

    private:
        bjit::guest::Machine& m_Recompiler;
        std::vector<bjit::translate::RuleID> m_Rules;
    };
}
