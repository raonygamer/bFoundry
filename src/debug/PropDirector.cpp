#include <foundry/debug/PropDirector.hpp>

namespace foundry::debug
{
    PropDirector::PropDirector() = default;

    PropDirector::~PropDirector() = default;

    void PropDirector::Install(HookGroup& hooks)
    {
        props.Install(hooks);
    }

    void PropDirector::Frame()
    {
        props.Frame();
    }

    std::vector<std::uint64_t> PropDirector::GetModels(const black::UnitSlot& slot)
    {
        return assets::Props::GetModels(slot);
    }

    black::UnitProp* PropDirector::Find(std::uint64_t key) const
    {
        return props.Find(key);
    }

    black::UnitSlot* PropDirector::FindSlot(int unit)
    {
        return assets::Props::FindSlot(unit);
    }

    bool PropDirector::Add(black::UnitSlot& slot, std::uint64_t key, std::uint64_t model, const Matrix& matrix)
    {
        return props.Add(slot, key, model, matrix);
    }

    bool PropDirector::Move(std::uint64_t key, const Matrix& matrix)
    {
        return props.Move(key, matrix);
    }

    bool PropDirector::Remove(std::uint64_t key)
    {
        return props.Remove(key);
    }

    bool PropDirector::Restore(std::uint64_t key)
    {
        return props.Restore(key);
    }

    void PropDirector::Show(black::UnitProp& prop)
    {
        assets::Props::Show(prop);
    }

    void PropDirector::Hide(black::UnitProp& prop)
    {
        assets::Props::Hide(prop);
    }
}
