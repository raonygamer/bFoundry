#pragma once

#include <arm_neon.h>

/// Four single-precision components in title order. Scalar operations preserve
/// the left operand's upper lanes. Comparisons return bit masks, including for
/// unordered inputs where the title uses a negated predicate.
namespace foundry::fixes::simd
{
    using Lanes = float32x4_t; ///< One NEON register.

    /// @tparam X First lane in a.
    /// @tparam Y Second lane in a.
    /// @tparam Z First lane in b.
    /// @tparam W Second lane in b.
    /// @param a Source of the low pair.
    /// @param b Source of the high pair.
    /// @return Four components in the order specified.
    template <int X, int Y, int Z, int W>
    inline Lanes Shuffle(Lanes a, Lanes b)
    {
        return __builtin_shufflevector(a, b, X, Y, Z + 4, W + 4);
    }

    /// @param values Four adjacent floats in guest memory.
    /// @return The four values, with no alignment requirement.
    inline Lanes Read(const float* values)
    {
        return vld1q_f32(values);
    }

    /// @param values Address of the first component.
    /// @param lanes Four components to store.
    inline void Store(float* values, Lanes lanes)
    {
        vst1q_f32(values, lanes);
    }

    /// @param x First component.
    /// @param y Second component.
    /// @param z Third component.
    /// @param w Fourth component.
    /// @return A packed direction or basis column.
    inline Lanes Components(float x, float y, float z, float w)
    {
        return { x, y, z, w };
    }

    /// @param value Component to repeat.
    /// @return The same value in every lane.
    inline Lanes Broadcast(float value)
    {
        return vdupq_n_f32(value);
    }

    /// @param value Effective mass denominators.
    /// @return Reciprocals matching bJIT's RCPPS on the same host.
    inline Lanes Reciprocal(Lanes value)
    {
        return vdivq_f32(Broadcast(1.f), value);
    }

    /// @param value Packed result.
    /// @return First component.
    inline float FirstLane(Lanes value)
    {
        return vgetq_lane_f32(value, 0);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Sum.
    inline Lanes Add(Lanes a, Lanes b)
    {
        return vaddq_f32(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Difference.
    inline Lanes Subtract(Lanes a, Lanes b)
    {
        return vsubq_f32(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Product.
    inline Lanes Multiply(Lanes a, Lanes b)
    {
        return vmulq_f32(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Smaller component, taking b on ties.
    inline Lanes Minimum(Lanes a, Lanes b)
    {
        return vbslq_f32(vcltq_f32(a, b), a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Larger component, taking b on ties.
    inline Lanes Maximum(Lanes a, Lanes b)
    {
        return vbslq_f32(vcgtq_f32(a, b), a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Mask for a less than b.
    inline Lanes Less(Lanes a, Lanes b)
    {
        return vreinterpretq_f32_u32(vcltq_f32(a, b));
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Complement of the less-than mask.
    inline Lanes NotLess(Lanes a, Lanes b)
    {
        return vreinterpretq_f32_u32(vmvnq_u32(vcltq_f32(a, b)));
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits set in both operands.
    inline Lanes Mask(Lanes a, Lanes b)
    {
        return vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(a), vreinterpretq_u32_f32(b)));
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits of b outside the mask a.
    inline Lanes Exclude(Lanes a, Lanes b)
    {
        return vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(b), vreinterpretq_u32_f32(a)));
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits of a toggled by b.
    inline Lanes Toggle(Lanes a, Lanes b)
    {
        return vreinterpretq_f32_u32(veorq_u32(vreinterpretq_u32_f32(a), vreinterpretq_u32_f32(b)));
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Sum in the first lane.
    inline Lanes AddFirst(Lanes a, Lanes b)
    {
        return vsetq_lane_f32(a[0] + b[0], a, 0);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Difference in the first lane.
    inline Lanes SubtractFirst(Lanes a, Lanes b)
    {
        return vsetq_lane_f32(a[0] - b[0], a, 0);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Product in the first lane.
    inline Lanes MultiplyFirst(Lanes a, Lanes b)
    {
        return vsetq_lane_f32(a[0] * b[0], a, 0);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Smaller first component, taking b on ties.
    inline Lanes MinimumFirst(Lanes a, Lanes b)
    {
        return vsetq_lane_f32(a[0] < b[0] ? a[0] : b[0], a, 0);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return First-lane mask for greater or unordered.
    inline Lanes AboveFirst(Lanes a, Lanes b)
    {
        return vsetq_lane_f32(vreinterpretq_f32_u32(vmvnq_u32(vcleq_f32(a, b)))[0], a, 0);
    }
}
