#include <foundry/display/CasingBatch.hpp>

#include <foundry/black/Character.hpp>
#include <foundry/black/Muzzle.hpp>
#include <foundry/display/Skinning.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace foundry::display
{
    namespace
    {
        /// @param model Relocated casing resource.
        /// @return First rigid mesh and selected surface, or an empty entry.
        black::DrawEntry Mesh(GPointer<const black::CasingModel> model) noexcept
        {
            if (!model || !model->Mesh || !model->Selection || !model->Materials)
                return {};
            const auto material = (model->Materials + model->Selection->Material).As<const black::DrawMaterial>();
            if (material->Kind != 2 && material->Kind != 4)
                return {};
            black::DrawEntry entry = {};
            entry.Mesh = model->Mesh;
            entry.Material = material;
            if (model->Parameters)
                entry.Parameters = model->Parameters + model->Selection->Parameters;
            return entry;
        }

        /// @param slot Flying cartridge still relative to the weapon until released.
        /// @return Composed world matrix, following USA 0x1C6060.
        graphics::Affine Placement(const black::CasingList::Moving& slot) noexcept
        {
            if (!slot.Owner)
                return SceneTransform(slot.Pose);
            const auto& owner = *slot.Owner;
            const auto rig = owner.Rig;
            const auto* socket = rig && rig->Bones && rig->Bones->Weapon >= 0 && rig->Weapon ? &rig->Weapon->World : nullptr;
            const auto& eye = owner.View;
            graphics::Affine result;
            for (std::size_t i = 0; i < 3; ++i)
            {
                const auto x = socket ? socket->Right[i] : eye.Right.Direction[i];
                const auto y = socket ? socket->Up[i] : eye.Up.Direction[i];
                const auto z = socket ? socket->Forward[i] : eye.Forward.Direction[i];
                for (std::size_t j = 0; j < 4; ++j)
                {
                    const auto& row = slot.Pose.Rows[j];
                    result.Rows[i * 4 + j] = x * row[0] + y * row[1] + z * row[2];
                }
                result.Rows[i * 4 + 3] += socket ? socket->Position[i] : eye.Position.Direction[i];
            }
            if (!socket && owner.Type == 1)
                result.Rows[7] -= 0.25f;
            return result;
        }
    }

    void CollectCasings(std::vector<CasingDraw>& draws, const black::CasingList& pool, GPointer<const black::DrawLighting> lighting)
    {
        draws.clear();
        for (std::size_t i = 0; i < pool.Models.size(); ++i)
        {
            black::DrawEntry entry = {};
            for (const auto& slot : pool.Slots)
            {
                if (!slot.Active || slot.Model != i)
                    continue;
                if (!entry.Mesh)
                {
                    entry = Mesh(pool.Models[i]);
                    if (!entry.Mesh)
                        break;
                    entry.Auxiliary = lighting;
                }
                draws.push_back({ entry, Placement(slot), bjit::guest::ToAddress(&slot) });
            }
        }
        for (const auto& group : pool.Groups)
        {
            if (!group.Active || !group.Visible)
                continue;
            for (std::size_t i = 0; i < group.Items.size(); ++i)
            {
                if (!group.Counts[i])
                    continue;
                const auto entry = Mesh(pool.Models[1 + i * 2]);
                if (!entry.Mesh)
                    continue;
                const auto& items = group.Items[i];
                const auto count = std::min<std::size_t>(group.Counts[i], items.size());
                for (const auto& item : std::span(items).first(count))
                {
                    const auto angle = item.Angle * (std::numbers::pi_v<float> / 180.f);
                    const auto c = std::cos(angle);
                    const auto s = std::sin(angle);
                    const auto& p = item.Position;
                    graphics::Affine pose = { { c, 0, s, p[0], 0, 1, 0, p[1], -s, 0, c, p[2] } };
                    draws.push_back({ entry, pose, bjit::guest::ToAddress(&item) });
                }
            }
        }
    }
}
