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
    // The runtime's translation rules, which translate BLACK's slow x87 code faster: added
    // as it is made, before the title runs, and removed as it is destroyed. Each that
    // depends on the game's code checks it, and is left out where it differs.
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
