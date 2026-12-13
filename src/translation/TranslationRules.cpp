#include <foundry/translation/TranslationRules.hpp>

#include <foundry/GAddress.hpp>
#include <foundry/Logger.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>
#include <foundry/translation/CollisionVertex.hpp>
#include <foundry/translation/FloatToInteger.hpp>
#include <foundry/translation/SineCosine.hpp>

#include <bjit/guest/Machine.hpp>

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

    TranslationRules::TranslationRules(bjit::guest::Machine& recompiler) :
        m_Recompiler(recompiler)
    {
        m_Rules.push_back(recompiler.AddTranslationRule(std::make_shared<SineCosine>()));
        m_Rules.push_back(recompiler.AddTranslationRule(std::make_shared<CollisionVertex>(CollisionVertexStart)));
        if (game::present(game::CodeSearch(recompiler), "ftol2 rule", std::array{ FloatToIntegerEntry }))
        {
            m_Rules.push_back(recompiler.AddTranslationRule(std::make_shared<FloatToInteger>(FloatToIntegerEntry.Address)));
        }
        Logger::info("translation: {} rules", m_Rules.size());
    }

    TranslationRules::~TranslationRules()
    {
        for (const bjit::translate::RuleID id : m_Rules)
        {
            static_cast<void>(m_Recompiler.RemoveTranslationRule(id));
        }
    }
}
