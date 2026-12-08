#include <foundry/text/CurveCoverage.hpp>

#include <spirv/unified1/spirv.hpp11>

namespace foundry::text
{
    namespace
    {
        using runner::shader::ScalarKind;
        using runner::shader::ShaderValue;
        using runner::shader::ShaderWriter;
        using spv::Op;

        // Writes the material's code: each function emits what the function of the same
        // name computes, inline.
        class CurveWriter
        {
        public:
            CurveWriter(ShaderWriter& writer, ShaderWriter::ID sampler) :
                m_Writer(writer),
                m_Sampler(sampler)
            {
            }

            ShaderValue sampleMaterial(ShaderValue uv, ShaderValue parameters);

        private:
            // The glyph's coverage integrated from its record's curves.
            ShaderValue integrated(ShaderValue record, ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue strength, ShaderValue filtered, ShaderValue parameters);
            // White, its alpha coverage with the sharpness applied.
            ShaderValue shaped(ShaderValue coverage, ShaderValue parameters);

            ShaderValue f(float value)
            {
                return m_Writer.constant(value);
            }

            ShaderValue u(std::uint32_t value)
            {
                return m_Writer.constantUInt(value);
            }

            ShaderValue x(ShaderValue v)
            {
                return m_Writer.component(v, 0);
            }

            ShaderValue y(ShaderValue v)
            {
                return m_Writer.component(v, 1);
            }

            ShaderValue lerp(ShaderValue a, ShaderValue b, ShaderValue t)
            {
                return m_Writer.mix(a, b, t);
            }

            ShaderValue saturate(ShaderValue v)
            {
                return m_Writer.clamp(v, 0.0f, 1.0f);
            }

            // HLSL's clamp, max(low, min(high, v)), which a low above high leaves at low.
            ShaderValue clampBetween(ShaderValue v, ShaderValue low, ShaderValue high)
            {
                return m_Writer.maximum(low, m_Writer.minimum(high, v));
            }

            ShaderValue less(ShaderValue a, ShaderValue b)
            {
                return m_Writer.compare(Op::OpFOrdLessThan, a, b);
            }

            ShaderValue lessEqual(ShaderValue a, ShaderValue b)
            {
                return m_Writer.compare(Op::OpFOrdLessThanEqual, a, b);
            }

            ShaderValue greater(ShaderValue a, ShaderValue b)
            {
                return m_Writer.compare(Op::OpFOrdGreaterThan, a, b);
            }

            ShaderValue greaterEqual(ShaderValue a, ShaderValue b)
            {
                return m_Writer.compare(Op::OpFOrdGreaterThanEqual, a, b);
            }

            ShaderValue equal(ShaderValue a, ShaderValue b)
            {
                return m_Writer.compare(Op::OpFOrdEqual, a, b);
            }

            ShaderValue any(std::initializer_list<ShaderValue> conditions)
            {
                ShaderValue result = *conditions.begin();
                for (auto it = conditions.begin() + 1; it != conditions.end(); ++it)
                {
                    result = m_Writer.logicalOr(result, *it);
                }
                return result;
            }

            // condition ? then() : otherwise(), of components floats, evaluating only the
            // branch taken.
            template <typename Then, typename Otherwise>
            ShaderValue branch(ShaderValue condition, std::uint32_t components, Then&& then, Otherwise&& otherwise)
            {
                const ShaderWriter::ID result = m_Writer.variable(ScalarKind::Float, components, m_Writer.resize(f(0.0f), components));
                m_Writer.ifElse(condition, [&]
                {
                    m_Writer.store(result, m_Writer.resize(then(), components));
                }, [&]
                {
                    m_Writer.store(result, m_Writer.resize(otherwise(), components));
                });
                return m_Writer.load(result, ScalarKind::Float, components);
            }

            // The atlas's 32-bit word at index, its texels read as BGRA8.
            ShaderValue word(ShaderValue index)
            {
                const ShaderValue texel = m_Writer.compose({ m_Writer.integer(Op::OpUMod, index, m_Width), m_Writer.integer(Op::OpUDiv, index, m_Width) });
                const ShaderValue bytes = m_Writer.bitcast(m_Writer.convertToInt(m_Writer.round(m_Writer.multiply(m_Writer.fetch(m_Sampler, m_Writer.bitcast(texel, ScalarKind::Int)), f(255.0f)))), ScalarKind::UInt);
                const auto byte = [&](std::uint32_t channel, std::uint32_t shift)
                {
                    return m_Writer.integer(Op::OpShiftLeftLogical, m_Writer.component(bytes, channel), u(shift));
                };
                return m_Writer.integer(Op::OpBitwiseOr, m_Writer.integer(Op::OpBitwiseOr, byte(2, 0), byte(1, 8)), m_Writer.integer(Op::OpBitwiseOr, byte(0, 16), byte(3, 24)));
            }

            ShaderValue pointAt(ShaderValue index)
            {
                const ShaderValue v = word(index);
                return m_Writer.subtract(m_Writer.divide(m_Writer.convertToFloat(m_Writer.compose({ m_Writer.bits(v, 0, 16), m_Writer.bits(v, 16, 16) })), f(128.0f)), f(1.0f));
            }

            ShaderValue cross2(ShaderValue a, ShaderValue b)
            {
                return m_Writer.subtract(m_Writer.multiply(x(a), y(b)), m_Writer.multiply(y(a), x(b)));
            }

            ShaderValue devicePoint(ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue inverse)
            {
                return m_Writer.multiply(m_Writer.compose({ cross2(p, dy), cross2(dx, p) }), inverse);
            }

            ShaderValue bezier(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue t)
            {
                return lerp(lerp(a, b, t), lerp(b, c, t), t);
            }

            // Parameter of a coordinate on a monotone Bézier span, clamped to its endpoints.
            ShaderValue crossing(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue value)
            {
                const ShaderValue flat = equal(a, c);
                const ShaderValue span = m_Writer.select(flat, f(1.0f), m_Writer.subtract(c, a));
                const ShaderValue t = saturate(m_Writer.divide(m_Writer.subtract(value, a), span));
                const ShaderValue m = saturate(m_Writer.divide(m_Writer.subtract(b, a), span));
                const ShaderValue rest = m_Writer.subtract(f(1.0f), m);
                const ShaderValue solved = m_Writer.divide(t, m_Writer.add(m, m_Writer.squareRoot(lerp(m_Writer.multiply(m, m), m_Writer.multiply(rest, rest), t))));
                const ShaderValue end = m_Writer.logicalOr(equal(t, f(0.0f)), equal(t, f(1.0f)));
                return m_Writer.select(flat, f(0.0f), m_Writer.select(end, t, solved));
            }

            ShaderValue spanCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                return branch(equal(y(a), y(c)), 1, [&]
                {
                    return f(0.0f);
                }, [&]
                {
                    return branch(filtered, 1, [&]
                    {
                        return filteredSpan(a, b, c);
                    }, [&]
                    {
                        return pointSpan(a, b, c);
                    });
                });
            }

            // Without a footprint: whether the span crosses the pixel's centre's row to its
            // right; a shared vertex belongs only to the span that starts at its lower y.
            ShaderValue pointSpan(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue outside = m_Writer.logicalOr(greater(m_Writer.minimum(y(a), y(c)), f(0.0f)), lessEqual(m_Writer.maximum(y(a), y(c)), f(0.0f)));
                return branch(outside, 1, [&]
                {
                    return f(0.0f);
                }, [&]
                {
                    const ShaderValue t = crossing(y(a), y(b), y(c), f(0.0f));
                    return m_Writer.select(greater(x(bezier(a, b, c, t)), f(0.0f)), m_Writer.sign(m_Writer.subtract(y(c), y(a))), f(0.0f));
                });
            }

            ShaderValue filteredSpan(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue y0 = m_Writer.clamp(y(a), -0.5f, 0.5f);
                const ShaderValue y1 = m_Writer.clamp(y(c), -0.5f, 0.5f);
                const ShaderValue height = m_Writer.subtract(y1, y0);
                const ShaderValue missed = m_Writer.logicalOr(equal(y0, y1), lessEqual(m_Writer.maximum(x(a), x(c)), f(-0.5f)));
                return branch(missed, 1, [&]
                {
                    return f(0.0f);
                }, [&]
                {
                    return branch(greaterEqual(m_Writer.minimum(x(a), x(c)), f(0.5f)), 1, [&]
                    {
                        return height;
                    }, [&]
                    {
                        return branch(equal(x(a), x(c)), 1, [&]
                        {
                            return m_Writer.multiply(saturate(m_Writer.add(x(a), f(0.5f))), height);
                        }, [&]
                        {
                            return clippedSpan(a, b, c, y0, y1);
                        });
                    });
                });
            }

            ShaderValue clippedSpan(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue y0, ShaderValue y1)
            {
                const ShaderValue start = crossing(y(a), y(b), y(c), y0);
                const ShaderValue end = crossing(y(a), y(b), y(c), y1);
                const ShaderValue left = clampBetween(crossing(x(a), x(b), x(c), f(-0.5f)), start, end);
                const ShaderValue right = clampBetween(crossing(x(a), x(b), x(c), f(0.5f)), start, end);
                const ShaderValue t0 = m_Writer.minimum(left, right);
                const ShaderValue t1 = m_Writer.maximum(left, right);
                const ShaderValue p = bezier(a, b, c, t0);
                const ShaderValue r = bezier(a, b, c, t1);
                // The part to the right of the pixel contributes its full signed height.
                const ShaderValue area = m_Writer.select(greater(x(c), x(a)), m_Writer.subtract(y1, y(r)), m_Writer.subtract(y(p), y0));
                // Integral of (x + .5) dy over the interior: Simpson's rule is exact for this
                // cubic integrand. q is the middle control of the clipped quadratic.
                const ShaderValue q = lerp(lerp(a, b, t0), lerp(b, c, t0), t1);
                const ShaderValue middle = m_Writer.add(m_Writer.multiply(f(0.25f), m_Writer.add(m_Writer.add(x(p), m_Writer.multiply(f(2.0f), x(q))), x(r))), f(0.5f));
                const ShaderValue integral = m_Writer.add(m_Writer.add(m_Writer.multiply(m_Writer.add(x(p), f(0.5f)), m_Writer.subtract(y(q), y(p))), m_Writer.multiply(m_Writer.multiply(f(2.0f), middle), m_Writer.subtract(y(r), y(p)))), m_Writer.multiply(m_Writer.add(x(r), f(0.5f)), m_Writer.subtract(y(r), y(q))));
                return m_Writer.add(area, m_Writer.divide(integral, f(3.0f)));
            }

            ShaderValue extremum(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue ab = m_Writer.subtract(b, a);
                const ShaderValue bc = m_Writer.subtract(c, b);
                const ShaderValue turns = m_Writer.logicalOr(m_Writer.logicalAnd(greater(ab, f(0.0f)), less(bc, f(0.0f))), m_Writer.logicalAnd(less(ab, f(0.0f)), greater(bc, f(0.0f))));
                const ShaderValue denominator = m_Writer.subtract(ab, bc);
                return m_Writer.select(turns, m_Writer.divide(ab, m_Writer.select(equal(denominator, f(0.0f)), f(1.0f), denominator)), f(1.0f));
            }

            ShaderValue curveCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                const ShaderValue halfWidth = m_Writer.select(filtered, f(0.5f), f(0.0f));
                const ShaderValue low = m_Writer.minimum(a, m_Writer.minimum(b, c));
                const ShaderValue high = m_Writer.maximum(a, m_Writer.maximum(b, c));
                const ShaderValue missed = any({ lessEqual(x(high), m_Writer.negate(halfWidth)), less(y(high), m_Writer.negate(halfWidth)), greater(y(low), halfWidth) });
                return branch(missed, 1, [&]
                {
                    return f(0.0f);
                }, [&]
                {
                    return branch(greater(x(low), halfWidth), 1, [&]
                    {
                        const ShaderValue clipped = m_Writer.subtract(m_Writer.clamp(y(c), -0.5f, 0.5f), m_Writer.clamp(y(a), -0.5f, 0.5f));
                        const ShaderValue crossed = m_Writer.subtract(m_Writer.toFloat(greater(y(c), f(0.0f))), m_Writer.toFloat(greater(y(a), f(0.0f))));
                        return m_Writer.select(filtered, clipped, crossed);
                    }, [&]
                    {
                        return splitCoverage(a, b, c, filtered);
                    });
                });
            }

            // Split at the span's extrema in x (with a footprint) and y, so that each piece is
            // monotone.
            ShaderValue splitCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                const ShaderValue tx = m_Writer.select(filtered, extremum(x(a), x(b), x(c)), f(1.0f));
                const ShaderValue ty = extremum(y(a), y(b), y(c));
                const ShaderValue first = m_Writer.minimum(tx, ty);
                const ShaderValue second = m_Writer.maximum(tx, ty);
                return branch(greaterEqual(first, f(1.0f)), 1, [&]
                {
                    return spanCoverage(a, b, c, filtered);
                }, [&]
                {
                    const ShaderValue p = lerp(a, b, first);
                    const ShaderValue q = lerp(b, c, first);
                    const ShaderValue split = lerp(p, q, first);
                    const ShaderValue area = spanCoverage(a, p, split, filtered);
                    const ShaderValue twice = m_Writer.logicalAnd(greater(second, first), less(second, f(1.0f)));
                    return m_Writer.add(area, branch(twice, 1, [&]
                    {
                        const ShaderValue t = m_Writer.divide(m_Writer.subtract(second, first), m_Writer.subtract(f(1.0f), first));
                        const ShaderValue near = lerp(split, q, t);
                        const ShaderValue far = lerp(q, c, t);
                        const ShaderValue middle = lerp(near, far, t);
                        return m_Writer.add(spanCoverage(split, near, middle, filtered), spanCoverage(middle, far, c, filtered));
                    }, [&]
                    {
                        return spanCoverage(split, q, c, filtered);
                    }));
                });
            }

            ShaderWriter& m_Writer;
            ShaderWriter::ID m_Sampler;
            ShaderValue m_Width;
        };

        ShaderValue CurveWriter::sampleMaterial(ShaderValue uv, ShaderValue parameters)
        {
            const ShaderValue dimensions = m_Writer.bitcast(m_Writer.size(m_Sampler), ScalarKind::UInt);
            m_Width = x(dimensions);
            const ShaderValue header = word(u(0));
            const ShaderValue tiles = word(u(1));
            const ShaderValue sourceWidth = m_Writer.bits(header, 0, 16);
            const ShaderValue sourceHeight = m_Writer.bits(header, 16, 16);
            const ShaderValue tileExtent = m_Writer.convertToFloat(m_Writer.bits(tiles, 0, 16));
            const ShaderValue scaleShift = m_Writer.bits(tiles, 16, 4);
            const ShaderValue textureSize = m_Writer.convertToFloat(dimensions);
            const ShaderValue size = m_Writer.convertToFloat(m_Writer.compose({ sourceWidth, sourceHeight }));
            const ShaderValue expanded = m_Writer.logicalAnd(greaterEqual(x(uv), f(2.0f)), greaterEqual(y(uv), f(2.0f)));
            const ShaderValue anchor = m_Writer.subtract(m_Writer.floor(uv), f(2.0f));
            const ShaderValue inTile = m_Writer.multiply(m_Writer.subtract(uv, m_Writer.floor(uv)), tileExtent);
            const ShaderValue scale = m_Writer.select(expanded, m_Writer.resize(tileExtent, 2), size);
            // Taken here, where every pixel of the quad runs the same code.
            const ShaderValue dx = m_Writer.multiply(m_Writer.derivativeX(uv), scale);
            const ShaderValue dy = m_Writer.multiply(m_Writer.derivativeY(uv), scale);
            const ShaderValue p = m_Writer.select(expanded, m_Writer.subtract(m_Writer.add(anchor, inTile), f(4.0f)), m_Writer.multiply(uv, size));
            const ShaderValue cellPosition = clampBetween(m_Writer.select(expanded, anchor, m_Writer.floor(p)), f(0.0f), m_Writer.subtract(size, f(1.0f)));
            const ShaderValue cell = m_Writer.bitcast(m_Writer.convertToInt(cellPosition), ScalarKind::UInt);
            const ShaderValue map = m_Writer.multiply(m_Writer.add(u(1), sourceHeight), m_Width);
            const ShaderValue record = word(m_Writer.add(map, m_Writer.add(m_Writer.multiply(y(cell), sourceWidth), x(cell))));
            return branch(m_Writer.compare(Op::OpIEqual, record, u(0)), 4, [&]
            {
                // Artwork and empty texels: the bitmap as it is, one row down.
                const ShaderValue artwork = m_Writer.add(m_Writer.maximum(m_Writer.minimum(p, m_Writer.subtract(size, f(0.5f))), f(0.5f)), m_Writer.compose({ f(0.0f), f(1.0f) }));
                return m_Writer.sampleLevel(m_Sampler, spv::Dim::Dim2D, m_Writer.divide(artwork, textureSize), 0.0f);
            }, [&]
            {
                const ShaderValue strength = m_Writer.add(f(1.0f), x(parameters));
                const ShaderValue filtered = greater(strength, f(0.0f));
                // The footprint in the coverage tiles' texels picks their level; finer than
                // the first, or coarser than the last, it is integrated instead.
                const ShaderValue tileScale = m_Writer.convertToFloat(m_Writer.integer(Op::OpShiftLeftLogical, u(1), scaleShift));
                const ShaderValue reach = m_Writer.maximum(m_Writer.squareRoot(m_Writer.dot(dx, dx)), m_Writer.squareRoot(m_Writer.dot(dy, dy)));
                const ShaderValue level = m_Writer.log2(m_Writer.multiply(m_Writer.multiply(reach, tileScale), strength));
                const ShaderValue mostLevel = m_Writer.convertToFloat(m_Writer.add(scaleShift, u(1)));
                const ShaderValue cached = m_Writer.logicalAnd(m_Writer.logicalAnd(filtered, expanded), m_Writer.logicalAnd(greaterEqual(level, f(0.0f)), lessEqual(level, mostLevel)));
                return branch(cached, 4, [&]
                {
                    // The tile starts 2 texels left of and above the cell.
                    const ShaderValue tile = word(record);
                    const ShaderValue origin = m_Writer.convertToFloat(m_Writer.compose({ m_Writer.bits(tile, 0, 14), m_Writer.bits(tile, 14, 14) }));
                    const ShaderValue at = m_Writer.add(origin, m_Writer.multiply(m_Writer.subtract(inTile, f(2.0f)), tileScale));
                    const ShaderValue texel = m_Writer.sampleLevel(m_Sampler, spv::Dim::Dim2D, m_Writer.divide(at, textureSize), level);
                    return shaped(m_Writer.componentAt(texel, m_Writer.bits(tile, 28, 2)), parameters);
                }, [&]
                {
                    return integrated(record, p, dx, dy, strength, filtered, parameters);
                });
            });
        }

        ShaderValue CurveWriter::integrated(ShaderValue record, ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue strength, ShaderValue filtered, ShaderValue parameters)
        {
            const ShaderValue determinant = cross2(dx, dy);
            return branch(less(m_Writer.absolute(determinant), f(1e-12f)), 4, [&]
            {
                return f(0.0f);
            }, [&]
            {
                // Integrates the outline across a footprint measured in output pixels.
                const ShaderValue inverse = m_Writer.divide(f(1.0f), m_Writer.multiply(determinant, m_Writer.select(filtered, strength, f(1.0f))));
                const ShaderWriter::ID area = m_Writer.variable(ScalarKind::Float, 1, f(0.0f));
                const ShaderValue first = m_Writer.add(record, u(2));
                const ShaderValue count = word(m_Writer.add(record, u(1)));
                m_Writer.loop(m_Writer.bitcast(count, ScalarKind::Int), [&](ShaderValue edge)
                {
                    const ShaderValue at = m_Writer.add(first, m_Writer.multiply(m_Writer.bitcast(edge, ScalarKind::UInt), u(3)));
                    const ShaderValue a = devicePoint(m_Writer.subtract(pointAt(at), p), dx, dy, inverse);
                    const ShaderValue b = devicePoint(m_Writer.subtract(pointAt(m_Writer.add(at, u(1))), p), dx, dy, inverse);
                    const ShaderValue c = devicePoint(m_Writer.subtract(pointAt(m_Writer.add(at, u(2))), p), dx, dy, inverse);
                    m_Writer.store(area, m_Writer.add(m_Writer.load(area, ScalarKind::Float, 1), curveCoverage(a, b, c, filtered)));
                });
                return shaped(saturate(m_Writer.absolute(m_Writer.load(area, ScalarKind::Float, 1))), parameters);
            });
        }

        ShaderValue CurveWriter::shaped(ShaderValue coverage, ShaderValue parameters)
        {
            // Steepens partial coverage around the contour, keeping its midpoint.
            const ShaderValue sharpened = lerp(coverage, m_Writer.smoothStep(f(0.0f), f(1.0f), coverage), y(parameters));
            return m_Writer.compose({ f(1.0f), f(1.0f), f(1.0f), sharpened });
        }
    }

    ShaderValue writeCurveCoverage(ShaderWriter& writer, ShaderWriter::ID sampler, ShaderValue coordinates, ShaderValue parameters)
    {
        return CurveWriter(writer, sampler).sampleMaterial(coordinates, parameters);
    }
}
