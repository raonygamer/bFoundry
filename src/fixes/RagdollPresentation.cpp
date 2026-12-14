#include <foundry/fixes/RagdollPresentation.hpp>

#include <foundry/GAllocator.hpp>
#include <foundry/HookGroup.hpp>
#include <foundry/Runner.hpp>
#include <foundry/black/Character.hpp>
#include <foundry/game/CodeSearch.hpp>
#include <foundry/game/CodeSite.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numeric>

namespace foundry::fixes
{
    namespace
    {
        /// ECX is the palette from the character skin. The draw descriptor retains it at +8.
        constexpr game::CodeSite Skin = { { 0x001C61C5 }, "89 48 08 8B 8F 28 03 00 00 8B 49 50" };
        /// The default model transform is EDI+0x70. An explicit override takes the other branch.
        constexpr game::CodeSite Root = { { 0x001C5B55 }, "8B 35 ? ? ? ? 81 C6 20 CB 00 00 8B C5 E8" };

        /// Extracts the largest quaternion component first to avoid division by a small
        /// number, including at half turns.
        ///
        /// @param matrix Three unit basis vectors stored in the title's row order.
        /// @return Rotation in XYZW order.
        black::Vector4 Rotation(const black::CameraMatrix& matrix) noexcept
        {
            const auto& x = matrix.Right.Direction;
            const auto& y = matrix.Up.Direction;
            const auto& z = matrix.Forward.Direction;
            const black::Vector4 diagonal = {
                1.f + x[0] - y[1] - z[2], 1.f - x[0] + y[1] - z[2],
                1.f - x[0] - y[1] + z[2], 1.f + x[0] + y[1] + z[2]
            };
            const auto largest = std::ranges::max_element(diagonal);
            const float scale = .5f / std::sqrt(*largest);
            const float component = *largest * scale;
            switch (largest - diagonal.begin())
            {
            case 0:
                return { component, (x[1] + y[0]) * scale, (x[2] + z[0]) * scale, (y[2] - z[1]) * scale };
            case 1:
                return { (x[1] + y[0]) * scale, component, (y[2] + z[1]) * scale, (z[0] - x[2]) * scale };
            case 2:
                return { (x[2] + z[0]) * scale, (y[2] + z[1]) * scale, component, (x[1] - y[0]) * scale };
            default:
                return { (y[2] - z[1]) * scale, (z[0] - x[2]) * scale, (x[1] - y[0]) * scale, component };
            }
        }
    }

    black::CameraMatrix RagdollPresentation::Blend(const black::CameraMatrix& start, const black::CameraMatrix& end, float progress) noexcept
    {
        black::CameraMatrix result = end;
        if (start.Right.Direction != end.Right.Direction || start.Up.Direction != end.Up.Direction || start.Forward.Direction != end.Forward.Direction)
        {
            auto rotation = Rotation(start);
            const auto target = Rotation(end);
            const float weight = std::inner_product(rotation.begin(), rotation.end(), target.begin(), 0.f) < 0.f ? -progress : progress;
            for (std::size_t i = 0; i < rotation.size(); ++i)
                rotation[i] = (1.f - progress) * rotation[i] + weight * target[i];

            const float norm = std::inner_product(rotation.begin(), rotation.end(), rotation.begin(), 0.f);
            if (!(norm > 0.f) || !std::isfinite(norm))
                return end;
            const float scale = 2.f / norm;
            const auto [x, y, z, w] = rotation;
            result.Right.Direction = { 1.f - scale * (y * y + z * z), scale * (x * y + w * z), scale * (x * z - w * y) };
            result.Up.Direction = { scale * (x * y - w * z), 1.f - scale * (x * x + z * z), scale * (y * z + w * x) };
            result.Forward.Direction = { scale * (x * z + w * y), scale * (y * z - w * x), 1.f - scale * (x * x + y * y) };
        }
        for (std::size_t i = 0; i < 3; ++i)
            result.Position.Direction[i] = std::lerp(start.Position.Direction[i], end.Position.Direction[i], progress);
        return result;
    }

    RagdollPresentation::~RagdollPresentation()
    {
        GAllocator::Free(allocation);
    }

    void RagdollPresentation::Reset() noexcept
    {
        for (auto& entry : history)
        {
            entry.Owner = nullptr;
            entry.Ready = false;
        }
    }

    void RagdollPresentation::Update(black::PhysicsSystem& system, float progress, bool stepping)
    {
        for (std::size_t i = 0; i < history.size(); ++i)
        {
            auto& entry = history[i];
            auto& slot = system.Ragdolls[i];
            entry.Ready = false;
            const auto actor = system.Occupied[i] ? slot.Owner : nullptr;
            if (!actor || actor->Dynamics.Get() != &slot || !actor->Model || !actor->Model->Skin || !actor->Model->Skin->Palette ||
                !slot.Skeleton || !*slot.Skeleton || (*slot.Skeleton)->Count != entry.Previous.Bones.size())
            {
                entry.Owner = nullptr;
                continue;
            }

            const auto source = actor->Model->Skin->Palette;
            if (entry.Owner == actor && entry.Source == source && slot.Started && poses)
            {
                auto& display = poses[i];
                display.Root = Blend(entry.Previous.Root, source[-1], progress);
                for (std::size_t bone = 0; bone < display.Bones.size(); ++bone)
                    display.Bones[bone] = Blend(entry.Previous.Bones[bone], source[bone], progress);
                entry.Ready = true;
            }
            if (!stepping)
                continue;

            if (!allocation && !entry.Owner)
            {
                constexpr std::uint32_t Mask = alignof(Pose) - 1;
                allocation = GAllocator::Allocate<std::byte>(sizeof(Pose) * history.size() + Mask);
                if (allocation)
                {
                    poses = (allocation + ((0u - allocation.GetAddress()) & Mask)).As<Pose>();
                    for (std::size_t index = 0; index < history.size(); ++index)
                        std::construct_at(poses.Get() + index);
                }
            }
            entry.Owner = actor;
            entry.Source = source;
            entry.Previous.Root = source[-1];
            std::copy_n(source.Get(), entry.Previous.Bones.size(), entry.Previous.Bones.begin());
        }
    }

    GPointer<RagdollPresentation::Pose> RagdollPresentation::GetPose(GPointer<black::Character> actor) const noexcept
    {
        if (actor && actor->Dynamics)
        {
            for (std::size_t i = 0; i < history.size(); ++i)
            {
                const auto& entry = history[i];
                if (entry.Ready && entry.Owner == actor && actor->Model && actor->Model->Skin && actor->Model->Skin->Palette == entry.Source)
                    return poses + i;
            }
        }
        return nullptr;
    }

    bool RagdollPresentation::Install(HookGroup& hooks)
    {
        using bjit::guest::Register;
        if (!game::Present(game::CodeSearch(*GetRunner().Machine), "character drawing", std::array{ Skin, Root }))
            return false;

        hooks.HookInstruction(Skin.Address, [this](bjit::hook::InstructionContext& context)
        {
            const auto actor = GPointer<black::Character>(context.GetRegister(Register::EDI));
            if (const auto pose = GetPose(actor); pose && context.GetRegister(Register::ECX) == actor->Model->Skin->Palette.GetAddress())
                context.GetRegister(Register::ECX) = GPointer<black::CameraMatrix>::Of(pose->Bones.data()).GetAddress();
        });
        hooks.HookInstruction(Root.Address, [this](bjit::hook::InstructionContext& context)
        {
            const auto actor = GPointer<black::Character>(context.GetRegister(Register::EDI));
            if (const auto pose = GetPose(actor); pose && context.GetRegister(Register::EBP) == GPointer<black::Vector4>::Of(&actor->Right).GetAddress())
                context.GetRegister(Register::EBP) = pose.GetAddress();
        });
        return true;
    }
}
