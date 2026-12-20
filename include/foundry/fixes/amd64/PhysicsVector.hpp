#pragma once

#include <emmintrin.h>

/// Four single-precision components in title order. Scalar operations preserve
/// the left operand's upper lanes. Comparisons return bit masks, including for
/// unordered inputs where the title uses a negated predicate.
namespace foundry::fixes::simd
{
    using Lanes = __m128; ///< One SSE register.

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
        return _mm_shuffle_ps(a, b, _MM_SHUFFLE(W, Z, Y, X));
    }

    /// @param values Four adjacent floats in guest memory.
    /// @return The four values, with no alignment requirement.
    inline Lanes Read(const float* values)
    {
        return _mm_loadu_ps(values);
    }

    /// @param values Address of the first component.
    /// @param lanes Four components to store.
    inline void Store(float* values, Lanes lanes)
    {
        _mm_storeu_ps(values, lanes);
    }

    /// @param x First component.
    /// @param y Second component.
    /// @param z Third component.
    /// @param w Fourth component.
    /// @return A packed direction or basis column.
    inline Lanes Components(float x, float y, float z, float w)
    {
        return _mm_setr_ps(x, y, z, w);
    }

    /// @param value Component to repeat.
    /// @return The same value in every lane.
    inline Lanes Broadcast(float value)
    {
        return _mm_set1_ps(value);
    }

    /// @param value Effective mass denominators.
    /// @return Reciprocals matching bJIT's RCPPS on the same host.
    inline Lanes Reciprocal(Lanes value)
    {
        return _mm_rcp_ps(value);
    }

    /// @param value Packed result.
    /// @return First component.
    inline float FirstLane(Lanes value)
    {
        return _mm_cvtss_f32(value);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Sum.
    inline Lanes Add(Lanes a, Lanes b)
    {
        return _mm_add_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Difference.
    inline Lanes Subtract(Lanes a, Lanes b)
    {
        return _mm_sub_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Product.
    inline Lanes Multiply(Lanes a, Lanes b)
    {
        return _mm_mul_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Smaller component, taking b on ties.
    inline Lanes Minimum(Lanes a, Lanes b)
    {
        return _mm_min_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Larger component, taking b on ties.
    inline Lanes Maximum(Lanes a, Lanes b)
    {
        return _mm_max_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Mask for a less than b.
    inline Lanes Less(Lanes a, Lanes b)
    {
        return _mm_cmplt_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Complement of the less-than mask.
    inline Lanes NotLess(Lanes a, Lanes b)
    {
        return _mm_cmpnlt_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits set in both operands.
    inline Lanes Mask(Lanes a, Lanes b)
    {
        return _mm_and_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits of b outside the mask a.
    inline Lanes Exclude(Lanes a, Lanes b)
    {
        return _mm_andnot_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Bits of a toggled by b.
    inline Lanes Toggle(Lanes a, Lanes b)
    {
        return _mm_xor_ps(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Sum in the first lane.
    inline Lanes AddFirst(Lanes a, Lanes b)
    {
        return _mm_add_ss(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Difference in the first lane.
    inline Lanes SubtractFirst(Lanes a, Lanes b)
    {
        return _mm_sub_ss(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Product in the first lane.
    inline Lanes MultiplyFirst(Lanes a, Lanes b)
    {
        return _mm_mul_ss(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return Smaller first component, taking b on ties.
    inline Lanes MinimumFirst(Lanes a, Lanes b)
    {
        return _mm_min_ss(a, b);
    }

    /// @param a Left operand.
    /// @param b Right operand.
    /// @return First-lane mask for greater or unordered.
    inline Lanes AboveFirst(Lanes a, Lanes b)
    {
        return _mm_cmpnle_ss(a, b);
    }
}
