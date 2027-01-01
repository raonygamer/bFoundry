#include <foundry/translation/TranslationRules.hpp>

#include <foundry/GAddress.hpp>
#include <foundry/Logger.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/translation/CollisionVertex.hpp>
#include <foundry/translation/FloatToInteger.hpp>
#include <foundry/translation/SineCosine.hpp>

#include <bjit/guest/Machine.hpp>

#include <algorithm>
#include <array>
#include <memory>

namespace foundry::translation
{
    namespace
    {
        /// First cell coordinate load in the USA mesh decoder, after saving ESI.
        constexpr GAddress CollisionVertexStart = { 0x000205AA };
        /// The C runtime conversion starts with its x87 rounding check.
        constexpr game::CodeSite FloatToIntegerEntry = { 0x000A34D4, FloatToInteger::Code };
    }

    TranslationRules::TranslationRules(bjit::guest::Machine& guestMachine, bool cacheGamma) :
        machine(guestMachine)
    {
        if (cacheGamma)
            gammaRamp.emplace(guestMachine);
        rules.push_back(guestMachine.AddTranslationRule(std::make_shared<SineCosine>()));
        rules.push_back(guestMachine.AddTranslationRule(std::make_shared<CollisionVertex>(CollisionVertexStart)));
        if (game::Present(game::CodeSearch(guestMachine), "ftol2 rule", std::array{ FloatToIntegerEntry }))
        {
            rules.push_back(guestMachine.AddTranslationRule(std::make_shared<FloatToInteger>(FloatToIntegerEntry.Address)));
        }
        Logger::Info("translation: {} rules", rules.size());
    }

    bool TranslationRules::Owns(bjit::translate::RuleID id) const
    {
        return std::ranges::contains(rules, id);
    }

    TranslationRules::~TranslationRules()
    {
        for (const bjit::translate::RuleID id : rules)
        {
            static_cast<void>(machine.RemoveTranslationRule(id));
        }
    }
}
