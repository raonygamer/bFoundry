#include <foundry/ui/hud/HealthPanel.hpp>
#include <foundry/ui/hud/StrokeGauge.hpp>
#include <foundry/ui/hud/WeaponPanel.hpp>
#include <foundry/ui/scene/NodeTree.hpp>
#include <foundry/ui/scene/components/Text.hpp>

#include <runner/tests/Suite.hpp>

#include <string>
#include <string_view>

/// What the health and weapon panels show as the player's state changes.
namespace
{
    using namespace foundry::ui::hud;
    using foundry::ui::scene::NodeID;
    using foundry::ui::scene::NodeTree;
    using runner::tests::Suite;

    /// A panel with its nodes, outside of any scene.
    ///
    /// @tparam T The panel's type.
    template <typename T>
    struct Fixture
    {
        /// Builds the panel.
        Fixture() :
            Root(Tree.Create(Tree.GetRoot(), "panel"))
        {
            Panel.Construct(Tree, Root);
        }

        /// Lets time pass in steps of a sixtieth of a second.
        ///
        /// @param state What the player has.
        /// @param seconds Time to pass, zero for one update without any.
        void Pass(const HUDState& state, float seconds = 0.f)
        {
            constexpr float Step = 1.f / 60.f;
            Panel.Update(Tree, state, seconds > 0.f ? Step : 0.f);
            for (float passed = Step; passed < seconds; passed += Step)
                Panel.Update(Tree, state, Step);
        }

        /// @return The panel's strokes.
        const StrokeGauge& Gauge() const
        {
            return *Tree.GetComponent<StrokeGauge>(Tree.Find(Root, "top/gauge"));
        }

        /// @param path Path of a number from the panel's node.
        /// @return The number.
        const std::string& Digits(std::string_view path) const
        {
            return Tree.GetComponent<foundry::ui::scene::Text>(Tree.Find(Root, path))->Value;
        }

        NodeTree Tree; ///< Owner of the nodes.
        T Panel;       ///< The panel.
        NodeID Root;   ///< Its node.
    };

    /// Health shows at once in a new level, goes at once when lost and comes back stroke by stroke.
    void Health()
    {
        Fixture<HealthPanel> fixture;
        fixture.Pass({ .Health = 1.f });
        RUNNER_CHECK(fixture.Gauge().Count == 22 && fixture.Gauge().Lit == 22 && fixture.Gauge().LitTint == fixture.Panel.Style.Healthy);
        fixture.Pass({ .Health = 0.5f }, 1.f / 60.f);
        RUNNER_CHECK(fixture.Gauge().Lit == 11 || fixture.Gauge().Lit == 12);
        const unsigned hurt = fixture.Gauge().Lit;
        fixture.Pass({ .Health = 1.f }, 0.21f);
        RUNNER_CHECK(fixture.Gauge().Lit >= hurt + 4 && fixture.Gauge().Lit <= hurt + 5);
        fixture.Pass({ .Health = 1.f }, 1.f);
        RUNNER_CHECK(fixture.Gauge().Lit == 22);
        // Any health left keeps a stroke, in the colour of a wounded player.
        fixture.Pass({ .Health = 0.01f }, 1.f / 60.f);
        RUNNER_CHECK(fixture.Gauge().Lit >= 1 && fixture.Gauge().LitTint != fixture.Panel.Style.Healthy);
        fixture.Pass({ .Health = 0.f }, 1.f / 60.f);
        RUNNER_CHECK(fixture.Gauge().Lit == 0);
    }

    /// The gauge follows shots at once, drains and fills around a reload, and has a stroke for each round of a small
    /// magazine.
    void Rounds()
    {
        Fixture<WeaponPanel> fixture;
        HUDState state = { .Health = 1.f, .Weapon = 3, .AmmoKind = 3, .Rounds = 30, .MagazineSize = 30, .Reserve = 90, .Grenades = 4 };
        fixture.Pass(state);
        RUNNER_CHECK(fixture.Gauge().Count == 15 && fixture.Gauge().Lit == 15 && fixture.Digits("top/rounds") == "030");
        RUNNER_CHECK(fixture.Digits("bottom/counts/reserve/digits") == "090" && fixture.Digits("bottom/counts/grenades/digits") == "4");
        state.Rounds = 10;
        fixture.Pass(state, 1.f / 60.f);
        RUNNER_CHECK(fixture.Gauge().Lit == 5 && fixture.Digits("top/rounds") == "010");
        state.Reloading = true;
        fixture.Pass(state, fixture.Panel.Style.SwapHalf - 0.05f);
        RUNNER_CHECK(fixture.Gauge().Lit <= 1);
        fixture.Pass(state, 0.1f + fixture.Panel.Style.SwapHalf);
        // The title still counts ten, and the rounds on their way show until it has put them in or gives up.
        RUNNER_CHECK(fixture.Digits("top/rounds") == "030");
        fixture.Pass(state, 1.f);
        RUNNER_CHECK(fixture.Digits("top/rounds") == "030" && fixture.Gauge().Lit == 15);
        state.Reloading = false;
        fixture.Pass(state, 1.f / 60.f);
        RUNNER_CHECK(fixture.Digits("top/rounds") == "010");
        state = { .Health = 1.f, .Weapon = 9, .AmmoKind = 9, .Rounds = 6, .MagazineSize = 6, .Reserve = 1200, .Grenades = 12 };
        fixture.Pass(state, 2.f * fixture.Panel.Style.SwapHalf + 0.05f);
        RUNNER_CHECK(fixture.Gauge().Count == 6 && fixture.Gauge().Lit == 6);
        RUNNER_CHECK(fixture.Digits("bottom/counts/reserve/digits") == "999" && fixture.Digits("bottom/counts/grenades/digits") == "*");
        state.Rounds = 5;
        fixture.Pass(state, 1.f / 60.f);
        RUNNER_CHECK(fixture.Gauge().Lit == 5);
    }

    const Suite Hurt(BRUNNER_TEST_NAME, "health", Health);   ///< The bar of health.
    const Suite Loaded(BRUNNER_TEST_NAME, "rounds", Rounds); ///< The gauge and counts of the weapon.
}
