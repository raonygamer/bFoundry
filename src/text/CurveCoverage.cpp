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
            CurveWriter(ShaderWriter& codeWriter, ShaderWriter::ID curveSampler) :
                writer(codeWriter),
                sampler(curveSampler)
            {
            }

            ShaderValue SampleMaterial(ShaderValue uv, ShaderValue parameters);

        private:
            // The glyph's coverage integrated from its record's curves.
            ShaderValue Integrated(ShaderValue record, ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue strength, ShaderValue filtered, ShaderValue parameters);
            // White, its alpha coverage with the sharpness applied.
            ShaderValue Shaped(ShaderValue coverage, ShaderValue parameters);

            ShaderValue F(float value)
            {
                return writer.Constant(value);
            }

            ShaderValue U(std::uint32_t value)
            {
                return writer.ConstantUInt(value);
            }

            ShaderValue X(ShaderValue v)
            {
                return writer.Component(v, 0);
            }

            ShaderValue Y(ShaderValue v)
            {
                return writer.Component(v, 1);
            }

            ShaderValue Lerp(ShaderValue a, ShaderValue b, ShaderValue t)
            {
                return writer.Mix(a, b, t);
            }

            ShaderValue Saturate(ShaderValue v)
            {
                return writer.Clamp(v, 0.0f, 1.0f);
            }

            // HLSL's clamp, max(low, min(high, v)), which a low above high leaves at low.
            ShaderValue ClampBetween(ShaderValue v, ShaderValue low, ShaderValue high)
            {
                return writer.Maximum(low, writer.Minimum(high, v));
            }

            ShaderValue Less(ShaderValue a, ShaderValue b)
            {
                return writer.Compare(Op::OpFOrdLessThan, a, b);
            }

            ShaderValue LessEqual(ShaderValue a, ShaderValue b)
            {
                return writer.Compare(Op::OpFOrdLessThanEqual, a, b);
            }

            ShaderValue Greater(ShaderValue a, ShaderValue b)
            {
                return writer.Compare(Op::OpFOrdGreaterThan, a, b);
            }

            ShaderValue GreaterEqual(ShaderValue a, ShaderValue b)
            {
                return writer.Compare(Op::OpFOrdGreaterThanEqual, a, b);
            }

            ShaderValue Equal(ShaderValue a, ShaderValue b)
            {
                return writer.Compare(Op::OpFOrdEqual, a, b);
            }

            ShaderValue Any(std::initializer_list<ShaderValue> conditions)
            {
                ShaderValue result = *conditions.begin();
                for (auto it = conditions.begin() + 1; it != conditions.end(); ++it)
                {
                    result = writer.LogicalOr(result, *it);
                }
                return result;
            }

            // condition ? then() : otherwise(), of components floats, evaluating only the
            // branch taken.
            template <typename Then, typename Otherwise>
            ShaderValue Branch(ShaderValue condition, std::uint32_t components, Then&& then, Otherwise&& otherwise)
            {
                const ShaderWriter::ID result = writer.Variable(ScalarKind::Float, components, writer.Resize(F(0.0f), components));
                writer.IfElse(condition, [&]
                {
                    writer.Store(result, writer.Resize(then(), components));
                }, [&]
                {
                    writer.Store(result, writer.Resize(otherwise(), components));
                });
                return writer.Load(result, ScalarKind::Float, components);
            }

            // The atlas's 32-bit word at index, its texels read as BGRA8.
            ShaderValue Word(ShaderValue index)
            {
                const ShaderValue texel = writer.Compose({ writer.Integer(Op::OpUMod, index, width), writer.Integer(Op::OpUDiv, index, width) });
                const ShaderValue bytes = writer.Bitcast(writer.ConvertToInt(writer.Round(writer.Multiply(writer.Fetch(sampler, writer.Bitcast(texel, ScalarKind::Int)), F(255.0f)))), ScalarKind::UInt);
                const auto byte = [&](std::uint32_t channel, std::uint32_t shift)
                {
                    return writer.Integer(Op::OpShiftLeftLogical, writer.Component(bytes, channel), U(shift));
                };
                return writer.Integer(Op::OpBitwiseOr, writer.Integer(Op::OpBitwiseOr, byte(2, 0), byte(1, 8)), writer.Integer(Op::OpBitwiseOr, byte(0, 16), byte(3, 24)));
            }

            ShaderValue PointAt(ShaderValue index)
            {
                const ShaderValue v = Word(index);
                return writer.Subtract(writer.Divide(writer.ConvertToFloat(writer.Compose({ writer.Bits(v, 0, 16), writer.Bits(v, 16, 16) })), F(128.0f)), F(1.0f));
            }

            ShaderValue Cross2(ShaderValue a, ShaderValue b)
            {
                return writer.Subtract(writer.Multiply(X(a), Y(b)), writer.Multiply(Y(a), X(b)));
            }

            ShaderValue DevicePoint(ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue inverse)
            {
                return writer.Multiply(writer.Compose({ Cross2(p, dy), Cross2(dx, p) }), inverse);
            }

            ShaderValue Bezier(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue t)
            {
                return Lerp(Lerp(a, b, t), Lerp(b, c, t), t);
            }

            // Parameter of a coordinate on a monotone Bézier span, clamped to its endpoints.
            ShaderValue Crossing(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue value)
            {
                const ShaderValue flat = Equal(a, c);
                const ShaderValue span = writer.Select(flat, F(1.0f), writer.Subtract(c, a));
                const ShaderValue t = Saturate(writer.Divide(writer.Subtract(value, a), span));
                const ShaderValue m = Saturate(writer.Divide(writer.Subtract(b, a), span));
                const ShaderValue rest = writer.Subtract(F(1.0f), m);
                const ShaderValue solved = writer.Divide(t, writer.Add(m, writer.SquareRoot(Lerp(writer.Multiply(m, m), writer.Multiply(rest, rest), t))));
                const ShaderValue end = writer.LogicalOr(Equal(t, F(0.0f)), Equal(t, F(1.0f)));
                return writer.Select(flat, F(0.0f), writer.Select(end, t, solved));
            }

            ShaderValue SpanCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                return Branch(Equal(Y(a), Y(c)), 1, [&]
                {
                    return F(0.0f);
                }, [&]
                {
                    return Branch(filtered, 1, [&]
                    {
                        return FilteredSpan(a, b, c);
                    }, [&]
                    {
                        return PointSpan(a, b, c);
                    });
                });
            }

            // Without a footprint: whether the span crosses the pixel's centre's row to its
            // right; a shared vertex belongs only to the span that starts at its lower y.
            ShaderValue PointSpan(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue outside = writer.LogicalOr(Greater(writer.Minimum(Y(a), Y(c)), F(0.0f)), LessEqual(writer.Maximum(Y(a), Y(c)), F(0.0f)));
                return Branch(outside, 1, [&]
                {
                    return F(0.0f);
                }, [&]
                {
                    const ShaderValue t = Crossing(Y(a), Y(b), Y(c), F(0.0f));
                    return writer.Select(Greater(X(Bezier(a, b, c, t)), F(0.0f)), writer.Sign(writer.Subtract(Y(c), Y(a))), F(0.0f));
                });
            }

            ShaderValue FilteredSpan(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue y0 = writer.Clamp(Y(a), -0.5f, 0.5f);
                const ShaderValue y1 = writer.Clamp(Y(c), -0.5f, 0.5f);
                const ShaderValue height = writer.Subtract(y1, y0);
                const ShaderValue missed = writer.LogicalOr(Equal(y0, y1), LessEqual(writer.Maximum(X(a), X(c)), F(-0.5f)));
                return Branch(missed, 1, [&]
                {
                    return F(0.0f);
                }, [&]
                {
                    return Branch(GreaterEqual(writer.Minimum(X(a), X(c)), F(0.5f)), 1, [&]
                    {
                        return height;
                    }, [&]
                    {
                        return Branch(Equal(X(a), X(c)), 1, [&]
                        {
                            return writer.Multiply(Saturate(writer.Add(X(a), F(0.5f))), height);
                        }, [&]
                        {
                            return ClippedSpan(a, b, c, y0, y1);
                        });
                    });
                });
            }

            ShaderValue ClippedSpan(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue y0, ShaderValue y1)
            {
                const ShaderValue start = Crossing(Y(a), Y(b), Y(c), y0);
                const ShaderValue end = Crossing(Y(a), Y(b), Y(c), y1);
                const ShaderValue left = ClampBetween(Crossing(X(a), X(b), X(c), F(-0.5f)), start, end);
                const ShaderValue right = ClampBetween(Crossing(X(a), X(b), X(c), F(0.5f)), start, end);
                const ShaderValue t0 = writer.Minimum(left, right);
                const ShaderValue t1 = writer.Maximum(left, right);
                const ShaderValue p = Bezier(a, b, c, t0);
                const ShaderValue r = Bezier(a, b, c, t1);
                // The part to the right of the pixel contributes its full signed height.
                const ShaderValue area = writer.Select(Greater(X(c), X(a)), writer.Subtract(y1, Y(r)), writer.Subtract(Y(p), y0));
                // Integral of (x + .5) dy over the interior: Simpson's rule is exact for this
                // cubic integrand. q is the middle control of the clipped quadratic.
                const ShaderValue q = Lerp(Lerp(a, b, t0), Lerp(b, c, t0), t1);
                const ShaderValue middle = writer.Add(writer.Multiply(F(0.25f), writer.Add(writer.Add(X(p), writer.Multiply(F(2.0f), X(q))), X(r))), F(0.5f));
                const ShaderValue integral = writer.Add(writer.Add(writer.Multiply(writer.Add(X(p), F(0.5f)), writer.Subtract(Y(q), Y(p))), writer.Multiply(writer.Multiply(F(2.0f), middle), writer.Subtract(Y(r), Y(p)))), writer.Multiply(writer.Add(X(r), F(0.5f)), writer.Subtract(Y(r), Y(q))));
                return writer.Add(area, writer.Divide(integral, F(3.0f)));
            }

            ShaderValue Extremum(ShaderValue a, ShaderValue b, ShaderValue c)
            {
                const ShaderValue ab = writer.Subtract(b, a);
                const ShaderValue bc = writer.Subtract(c, b);
                const ShaderValue turns = writer.LogicalOr(writer.LogicalAnd(Greater(ab, F(0.0f)), Less(bc, F(0.0f))), writer.LogicalAnd(Less(ab, F(0.0f)), Greater(bc, F(0.0f))));
                const ShaderValue denominator = writer.Subtract(ab, bc);
                return writer.Select(turns, writer.Divide(ab, writer.Select(Equal(denominator, F(0.0f)), F(1.0f), denominator)), F(1.0f));
            }

            ShaderValue CurveCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                const ShaderValue halfWidth = writer.Select(filtered, F(0.5f), F(0.0f));
                const ShaderValue low = writer.Minimum(a, writer.Minimum(b, c));
                const ShaderValue high = writer.Maximum(a, writer.Maximum(b, c));
                const ShaderValue missed = Any({ LessEqual(X(high), writer.Negate(halfWidth)), Less(Y(high), writer.Negate(halfWidth)), Greater(Y(low), halfWidth) });
                return Branch(missed, 1, [&]
                {
                    return F(0.0f);
                }, [&]
                {
                    return Branch(Greater(X(low), halfWidth), 1, [&]
                    {
                        const ShaderValue clipped = writer.Subtract(writer.Clamp(Y(c), -0.5f, 0.5f), writer.Clamp(Y(a), -0.5f, 0.5f));
                        const ShaderValue crossed = writer.Subtract(writer.ToFloat(Greater(Y(c), F(0.0f))), writer.ToFloat(Greater(Y(a), F(0.0f))));
                        return writer.Select(filtered, clipped, crossed);
                    }, [&]
                    {
                        return SplitCoverage(a, b, c, filtered);
                    });
                });
            }

            // Split at the span's extrema in x (with a footprint) and y, so that each piece is
            // monotone.
            ShaderValue SplitCoverage(ShaderValue a, ShaderValue b, ShaderValue c, ShaderValue filtered)
            {
                const ShaderValue tx = writer.Select(filtered, Extremum(X(a), X(b), X(c)), F(1.0f));
                const ShaderValue ty = Extremum(Y(a), Y(b), Y(c));
                const ShaderValue first = writer.Minimum(tx, ty);
                const ShaderValue second = writer.Maximum(tx, ty);
                return Branch(GreaterEqual(first, F(1.0f)), 1, [&]
                {
                    return SpanCoverage(a, b, c, filtered);
                }, [&]
                {
                    const ShaderValue p = Lerp(a, b, first);
                    const ShaderValue q = Lerp(b, c, first);
                    const ShaderValue split = Lerp(p, q, first);
                    const ShaderValue area = SpanCoverage(a, p, split, filtered);
                    const ShaderValue twice = writer.LogicalAnd(Greater(second, first), Less(second, F(1.0f)));
                    return writer.Add(area, Branch(twice, 1, [&]
                    {
                        const ShaderValue t = writer.Divide(writer.Subtract(second, first), writer.Subtract(F(1.0f), first));
                        const ShaderValue near = Lerp(split, q, t);
                        const ShaderValue far = Lerp(q, c, t);
                        const ShaderValue middle = Lerp(near, far, t);
                        return writer.Add(SpanCoverage(split, near, middle, filtered), SpanCoverage(middle, far, c, filtered));
                    }, [&]
                    {
                        return SpanCoverage(split, q, c, filtered);
                    }));
                });
            }

            ShaderWriter& writer;
            ShaderWriter::ID sampler;
            ShaderValue width;
        };

        ShaderValue CurveWriter::SampleMaterial(ShaderValue uv, ShaderValue parameters)
        {
            const ShaderValue dimensions = writer.Bitcast(writer.QuerySize(sampler), ScalarKind::UInt);
            width = X(dimensions);
            const ShaderValue header = Word(U(0));
            const ShaderValue tiles = Word(U(1));
            const ShaderValue sourceWidth = writer.Bits(header, 0, 16);
            const ShaderValue sourceHeight = writer.Bits(header, 16, 16);
            const ShaderValue tileExtent = writer.ConvertToFloat(writer.Bits(tiles, 0, 16));
            const ShaderValue scaleShift = writer.Bits(tiles, 16, 4);
            const ShaderValue textureSize = writer.ConvertToFloat(dimensions);
            const ShaderValue size = writer.ConvertToFloat(writer.Compose({ sourceWidth, sourceHeight }));
            const ShaderValue expanded = writer.LogicalAnd(GreaterEqual(X(uv), F(2.0f)), GreaterEqual(Y(uv), F(2.0f)));
            const ShaderValue anchor = writer.Subtract(writer.Floor(uv), F(2.0f));
            const ShaderValue inTile = writer.Multiply(writer.Subtract(uv, writer.Floor(uv)), tileExtent);
            const ShaderValue scale = writer.Select(expanded, writer.Resize(tileExtent, 2), size);
            // Taken here, where every pixel of the quad runs the same code.
            const ShaderValue dx = writer.Multiply(writer.DerivativeX(uv), scale);
            const ShaderValue dy = writer.Multiply(writer.DerivativeY(uv), scale);
            const ShaderValue p = writer.Select(expanded, writer.Subtract(writer.Add(anchor, inTile), F(4.0f)), writer.Multiply(uv, size));
            const ShaderValue cellPosition = ClampBetween(writer.Select(expanded, anchor, writer.Floor(p)), F(0.0f), writer.Subtract(size, F(1.0f)));
            const ShaderValue cell = writer.Bitcast(writer.ConvertToInt(cellPosition), ScalarKind::UInt);
            const ShaderValue map = writer.Multiply(writer.Add(U(1), sourceHeight), width);
            const ShaderValue record = Word(writer.Add(map, writer.Add(writer.Multiply(Y(cell), sourceWidth), X(cell))));
            return Branch(writer.Compare(Op::OpIEqual, record, U(0)), 4, [&]
            {
                // Artwork and empty texels: the bitmap as it is, one row down.
                const ShaderValue artwork = writer.Add(writer.Maximum(writer.Minimum(p, writer.Subtract(size, F(0.5f))), F(0.5f)), writer.Compose({ F(0.0f), F(1.0f) }));
                return writer.SampleLevel(sampler, spv::Dim::Dim2D, writer.Divide(artwork, textureSize), 0.0f);
            }, [&]
            {
                const ShaderValue strength = writer.Add(F(1.0f), X(parameters));
                const ShaderValue filtered = Greater(strength, F(0.0f));
                // The footprint in the coverage tiles' texels picks their level; finer than
                // the first, or coarser than the last, it is integrated instead.
                const ShaderValue tileScale = writer.ConvertToFloat(writer.Integer(Op::OpShiftLeftLogical, U(1), scaleShift));
                const ShaderValue reach = writer.Maximum(writer.SquareRoot(writer.Dot(dx, dx)), writer.SquareRoot(writer.Dot(dy, dy)));
                const ShaderValue level = writer.Log2(writer.Multiply(writer.Multiply(reach, tileScale), strength));
                const ShaderValue mostLevel = writer.ConvertToFloat(writer.Add(scaleShift, U(1)));
                const ShaderValue cached = writer.LogicalAnd(writer.LogicalAnd(filtered, expanded), writer.LogicalAnd(GreaterEqual(level, F(0.0f)), LessEqual(level, mostLevel)));
                return Branch(cached, 4, [&]
                {
                    // The tile starts 2 texels left of and above the cell.
                    const ShaderValue tile = Word(record);
                    const ShaderValue origin = writer.ConvertToFloat(writer.Compose({ writer.Bits(tile, 0, 14), writer.Bits(tile, 14, 14) }));
                    const ShaderValue at = writer.Add(origin, writer.Multiply(writer.Subtract(inTile, F(2.0f)), tileScale));
                    const ShaderValue texel = writer.SampleLevel(sampler, spv::Dim::Dim2D, writer.Divide(at, textureSize), level);
                    return Shaped(writer.ComponentAt(texel, writer.Bits(tile, 28, 2)), parameters);
                }, [&]
                {
                    return Integrated(record, p, dx, dy, strength, filtered, parameters);
                });
            });
        }

        ShaderValue CurveWriter::Integrated(ShaderValue record, ShaderValue p, ShaderValue dx, ShaderValue dy, ShaderValue strength, ShaderValue filtered, ShaderValue parameters)
        {
            const ShaderValue determinant = Cross2(dx, dy);
            return Branch(Less(writer.Absolute(determinant), F(1e-12f)), 4, [&]
            {
                return F(0.0f);
            }, [&]
            {
                // Integrates the outline across a footprint measured in output pixels.
                const ShaderValue inverse = writer.Divide(F(1.0f), writer.Multiply(determinant, writer.Select(filtered, strength, F(1.0f))));
                const ShaderWriter::ID area = writer.Variable(ScalarKind::Float, 1, F(0.0f));
                const ShaderValue first = writer.Add(record, U(2));
                const ShaderValue count = Word(writer.Add(record, U(1)));
                writer.Loop(writer.Bitcast(count, ScalarKind::Int), [&](ShaderValue edge)
                {
                    const ShaderValue at = writer.Add(first, writer.Multiply(writer.Bitcast(edge, ScalarKind::UInt), U(3)));
                    const ShaderValue a = DevicePoint(writer.Subtract(PointAt(at), p), dx, dy, inverse);
                    const ShaderValue b = DevicePoint(writer.Subtract(PointAt(writer.Add(at, U(1))), p), dx, dy, inverse);
                    const ShaderValue c = DevicePoint(writer.Subtract(PointAt(writer.Add(at, U(2))), p), dx, dy, inverse);
                    writer.Store(area, writer.Add(writer.Load(area, ScalarKind::Float, 1), CurveCoverage(a, b, c, filtered)));
                });
                return Shaped(Saturate(writer.Absolute(writer.Load(area, ScalarKind::Float, 1))), parameters);
            });
        }

        ShaderValue CurveWriter::Shaped(ShaderValue coverage, ShaderValue parameters)
        {
            // Steepens partial coverage around the contour, keeping its midpoint.
            const ShaderValue sharpened = Lerp(coverage, writer.SmoothStep(F(0.0f), F(1.0f), coverage), Y(parameters));
            return writer.Compose({ F(1.0f), F(1.0f), F(1.0f), sharpened });
        }
    }

    ShaderValue WriteCurveCoverage(ShaderWriter& writer, ShaderWriter::ID sampler, ShaderValue coordinates, ShaderValue parameters)
    {
        return CurveWriter(writer, sampler).SampleMaterial(coordinates, parameters);
    }
}
