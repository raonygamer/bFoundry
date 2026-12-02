#include "ViewmodelEffects.hpp"
#include "CameraView.hpp"
#include "EffectLayouts.hpp"
#include <blackout/Context.hpp>
#include <iterator>

namespace display
{
    namespace
    {
        using namespace effects;

        struct SpriteFrame
        {
            static constexpr std::uint32_t MatrixReady = 0x16B335;
            Padding<0x40> BeforeMatrix;
            Matrix Local;
        };

        struct SpawnFrame
        {
            static constexpr std::uint32_t StorePosition = 0x15E632, FromLocator = 0x162A52;
            std::uint32_t Previous, Return;
        };

        struct ComposeCall
        {
            static constexpr std::uint32_t Function = 0x14DE0, FromLocator = 0x176D33;
            std::uint32_t Return;
            GPointer<Matrix> Output, Locator;
        };

        struct SubmitCall
        {
            static constexpr std::uint32_t Function = 0x163FD0, FromLocator = 0x176E6C, RawMatrixOffset = 0xA8;
            std::uint32_t Return;
        };

        struct MuzzleCall
        {
            static constexpr std::uint32_t Function = 0x1D2860, FromTracer = 0x1DBAAB, FromSecondTracer = 0x1DC4D4;
            std::uint32_t Return;
            GPointer<Matrix> Output;
        };

        struct TracerCall
        {
            static constexpr std::uint32_t Function = 0x168E20, FromMiss = 0x1E286D;
            std::uint32_t Return;
            GPointer<const Vector> Start, End;
        };

        struct TracerFrame
        {
            TracerCall Call;
            Vector Origin;
        };

        static_assert(offsetof(SpriteFrame, Local) == 0x40 && sizeof(TracerCall) == 12 && offsetof(TracerFrame, Origin) == 16);
        blackout::GuestFunction s_Sprite{}, s_Spawn{}, s_Compose{}, s_Submit{}, s_Muzzle{}, s_Tracer{};

        const Player* localPlayer()
        {
            const auto world = *World::Current;
            return world ? &world->LocalPlayer : nullptr;
        }

        void project(float (&value)[4], const Player& player, bool position)
        {
            float delta[3], depth{};
            for (int i = 0; i < 3; ++i)
            {
                delta[i] = value[i] - (position ? player.Eye.Values[i] : 0.f);
                depth += delta[i] * player.Forward.Values[i];
            }
            const float difference = CameraView::current().ModelScale - 1.f;
            for (int i = 0; i < 3; ++i)
                value[i] += difference * (delta[i] - depth * player.Forward.Values[i]);
        }

        void sprite(X86Context* cpu, std::uint8_t* base)
        {
            if (CameraView::current().ModelScale != 1.f && cpu->eax != Matrix::Identity.address())
            {
                if (const auto* player = localPlayer())
                {
                    auto& local = GPointer<SpriteFrame>(cpu->esp)->Local;
                    for (auto& axis : local.Basis)
                        project(axis.Values, *player, false);
                    project(local.Position.Values, *player, true);
                }
            }
            s_Sprite(cpu, base);
        }

        void spawn(X86Context* cpu, std::uint8_t* base)
        {
            if (CameraView::current().ModelScale != 1.f && GPointer<SpawnFrame>(cpu->ebp)->Return == SpawnFrame::FromLocator && cpu->edx != Matrix::Identity.address())
            {
                const auto owner = GPointer<Effect>(cpu->ebx)->Owner;
                if (owner && owner.resolve() == localPlayer())
                    project(cpu->xmm[1].f, *owner, true);
            }
            s_Spawn(cpu, base);
        }

        void projectLocator(std::uint32_t owner, unsigned index, Matrix& matrix)
        {
            const GPointer<const Player> player(owner);
            if (player && player.resolve() == localPlayer() && player->Model && player->Model->Table && index < std::size(player->Model->Table->Indices) && player->Model->Table->Indices[index] >= 0)
                project(matrix.Position.Values, *player, true);
        }

        void compose(X86Context* cpu, std::uint8_t* base)
        {
            const GPointer<const ComposeCall> call(cpu->esp);
            if (CameraView::current().ModelScale != 1.f && call->Return == ComposeCall::FromLocator)
                projectLocator(cpu->edi, 0, *call->Locator);
            s_Compose(cpu, base);
        }

        void submit(X86Context* cpu, std::uint8_t* base)
        {
            if (CameraView::current().ModelScale != 1.f && GPointer<const SubmitCall>(cpu->esp)->Return == SubmitCall::FromLocator && cpu->eax == cpu->esp + SubmitCall::RawMatrixOffset)
            {
                const auto& indices = GPointer<const EffectList>(cpu->esi)->LocatorIndices;
                if (cpu->ebx < std::size(indices))
                    projectLocator(cpu->edi, indices[cpu->ebx], *GPointer<Matrix>(cpu->eax));
            }
            s_Submit(cpu, base);
        }

        void muzzle(X86Context* cpu, std::uint8_t* base)
        {
            const auto call = *GPointer<const MuzzleCall>(cpu->esp);
            s_Muzzle(cpu, base);
            if (CameraView::current().ModelScale != 1.f && (call.Return == MuzzleCall::FromTracer || call.Return == MuzzleCall::FromSecondTracer))
                if (const auto* player = localPlayer())
                    project(call.Output->Position.Values, *player, true);
        }

        void tracer(X86Context* cpu, std::uint8_t* base)
        {
            const GPointer<const TracerCall> call(cpu->esp);
            if (CameraView::current().ModelScale != 1.f && call->Return == TracerCall::FromMiss)
            {
                const auto shot = GPointer<const Bullet>(cpu->esi)->Fired;
                const auto owner = shot && shot->Weapon ? GPointer<const Player>(shot->Weapon->Owner) : nullptr;
                if (owner && owner.resolve() == localPlayer())
                {
                    // The callee consumes its two arguments synchronously with RET 8.
                    // Give it a private aligned origin while retaining the bullet's simulation position.
                    const GPointer<TracerFrame> frame((cpu->esp - sizeof(TracerFrame)) & ~15u);
                    frame->Call = *call;
                    frame->Origin = *call->Start;
                    project(frame->Origin.Values, *owner, true);
                    frame->Call.Start = GPointer<Vector>(frame.address() + offsetof(TracerFrame, Origin));
                    cpu->esp = frame.address();
                    s_Tracer(cpu, base);
                    cpu->esp = call.address() + sizeof(TracerCall);
                    return;
                }
            }
            s_Tracer(cpu, base);
        }
    }

    bool ViewmodelEffects::start(const blackout::ModAPI& api)
    {
        return api.registerHook(SpriteFrame::MatrixReady, sprite, &s_Sprite) && api.registerHook(SpawnFrame::StorePosition, spawn, &s_Spawn) &&
               api.registerHook(ComposeCall::Function, compose, &s_Compose) && api.registerHook(SubmitCall::Function, submit, &s_Submit) &&
               api.registerHook(MuzzleCall::Function, muzzle, &s_Muzzle) && api.registerHook(TracerCall::Function, tracer, &s_Tracer);
    }
}
