using System.Text;
using System.Text.Json;

namespace VeloSim;

public sealed partial class RtlDesign
{
    private readonly record struct SimdLang(
        bool IsRust,
        int Lanes,
        bool TwoState,
        string SelfPrefix,
        string FieldSuffix,
        string U64Suffix,
        string U64Max,
        string LetMut,
        string LetConst)
    {
        public string Ops => TwoState ? "w2s" : "w4s";
        public string WordType => TwoState ? "Lane" : "W4xN";
        public string MaskHex(int w) => w >= 64 ? U64Max : (w <= 0 ? $"0{U64Suffix}" : $"0x{((1UL << w) - 1UL):x}{U64Suffix}");
        public string Sig(int id) => $"{SelfPrefix}s{id}{FieldSuffix}";
        public string Prev(int id) => $"{SelfPrefix}prev{id}{FieldSuffix}";
        public string MemRead(int id, string idx) => $"{SelfPrefix}read_mem_{id}({idx})";
        public string MemLogPush(int id, int depth, string mask, string idx, string val) =>
            $"{SelfPrefix}mem_log{FieldSuffix}.push({id}, {depth}, {mask}, {idx}, {val});";
        public string If(string cond) => IsRust ? $"if {cond} {{" : $"if ({cond}) {{";
        public string Const4(string bits)
        {
            ulong a = 0, b = 0;
            foreach (char c in bits)
            {
                a <<= 1; b <<= 1;
                if (c == '1') a |= 1;
                else if (c == 'x') { a |= 1; b |= 1; }
                else if (c == 'z') b |= 1;
            }
            if (a == 0 && b == 0) return "W4xN::zero()";
            return b == 0 ? $"W4xN::lit(0x{a:x}{U64Suffix})" : $"W4xN::splat(0x{a:x}{U64Suffix}, 0x{b:x}{U64Suffix})";
        }
        public string Const2(string bits)
        {
            ulong v = 0;
            foreach (char c in bits) { v <<= 1; if (c == '1') v |= 1; }
            return v == 0 ? "Lane::zero()" : $"Lane::splat(0x{v:x}{U64Suffix})";
        }
    }

    private string RcSimdStore(string expr, RtlSignal sig, SimdLang lang, int knownWidth = -1)
    {
        if (lang.TwoState)
        {
            if (sig.Width >= 64 || knownWidth == sig.Width) return expr;
            return $"w2s::mask({expr}, {lang.MaskHex(sig.Width)})";
        }
        string m = lang.MaskHex(sig.Width);
        if (sig.TwoState) return $"w4s::two_state({expr}, {m})";
        return knownWidth == sig.Width ? expr : $"w4s::resize({expr}, {m})";
    }

    private string RcSimdMemIdx(JsonElement access, int id, SimdLang lang)
    {
        string idx = RcSimdExpr(access.GetProperty("index"), lang);
        if (Memories[id].LowerBound == 0) return idx;
        return $"{lang.Ops}::mem_idx({idx}, {Memories[id].LowerBound})";
    }

    private string RcSimdExpr(JsonElement e, SimdLang lang, int context = 0, bool? forceSigned = null)
    {
        string ops = lang.Ops;
        string kind = Kind(e);
        int ew = ExpressionWidth(e);
        bool signed = forceSigned ?? ExpressionSigned(e);
        string Extend(string val) => signed && context > ew
            ? $"{ops}::sresize({val}, {ew}, {lang.MaskHex(ew)}, {lang.MaskHex(context)})"
            : val;

        if (kind == "ref") return Extend(lang.Sig(SignalId(Name(e))));
        if (kind == "const") return Extend(lang.TwoState ? lang.Const2(e.GetProperty("bits").GetString()!) : lang.Const4(e.GetProperty("bits").GetString()!));
        if (kind == "index")
        {
            int id = MemoryId(Name(e));
            return Extend(lang.MemRead(id, RcSimdMemIdx(e, id, lang)));
        }
        if (kind == "bitselect")
        {
            var valEl = e.GetProperty("value");
            var idxEl = e.GetProperty("index");
            int aw = ExpressionWidth(valEl);
            if (TryConstShift(idxEl, out int bi) && bi < aw)
                return bi == 0
                    ? (lang.TwoState ? $"w2s::mask({RcSimdExpr(valEl, lang)}, 0x1{lang.U64Suffix})" : $"w4s::resize({RcSimdExpr(valEl, lang)}, 0x1{lang.U64Suffix})")
                    : $"{ops}::sel_part_fast({RcSimdExpr(valEl, lang)}, {bi}, 0x1{lang.U64Suffix})";
            return $"{ops}::sel_bit({RcSimdExpr(valEl, lang)}, {aw}, {RcSimdExpr(idxEl, lang)})";
        }
        if (kind == "partselect")
        {
            var valEl = e.GetProperty("value");
            int aw = ExpressionWidth(valEl), left = e.GetProperty("left").GetInt32(), right = e.GetProperty("right").GetInt32();
            if (right >= 0 && left < aw)
            {
                string m = lang.MaskHex(left - right + 1);
                return right == 0
                    ? (lang.TwoState ? $"w2s::mask({RcSimdExpr(valEl, lang)}, {m})" : $"w4s::resize({RcSimdExpr(valEl, lang)}, {m})")
                    : $"{ops}::sel_part_fast({RcSimdExpr(valEl, lang)}, {right}, {m})";
            }
            return $"{ops}::sel_part({RcSimdExpr(valEl, lang)}, {aw}, {left}, {right})";
        }
        if (kind == "indexedselect")
        {
            var valEl = e.GetProperty("value");
            return $"{ops}::sel_idx({RcSimdExpr(valEl, lang)}, {ExpressionWidth(valEl)}, {RcSimdExpr(e.GetProperty("base"), lang)}, {e.GetProperty("width").GetInt32()}, {(e.GetProperty("descending").GetBoolean() ? "true" : "false")})";
        }
        if (kind == "resolve")
        {
            int nk = ParseNetKind(e.GetProperty("net").GetString()!);
            int rw = Math.Max(context, ew);
            var drvEls = e.GetProperty("args").EnumerateArray().ToArray();
            if (lang.TwoState)
            {
                string acc = $"w2s::mask({RcSimdExpr(drvEls[0], lang, rw)}, {lang.MaskHex(rw)})";
                for (int i = 1; i < drvEls.Length; ++i)
                    acc = nk == 1 ? $"w2s::bit_and({acc}, {RcSimdExpr(drvEls[i], lang, rw)}, {lang.MaskHex(rw)})"
                        : $"w2s::bit_or({acc}, {RcSimdExpr(drvEls[i], lang, rw)}, {lang.MaskHex(rw)})";
                return Extend(acc);
            }
            string a4 = $"w4s::resize({RcSimdExpr(drvEls[0], lang, rw)}, {lang.MaskHex(rw)})";
            for (int i = 1; i < drvEls.Length; ++i)
                a4 = $"w4s::resolve_pair({a4}, {RcSimdExpr(drvEls[i], lang, rw)}, {nk}, {lang.MaskHex(rw)})";
            return Extend($"w4s::resolve_finalize({a4}, {nk}, {lang.MaskHex(rw)})");
        }
        if (kind == "inside")
        {
            var valEl = e.GetProperty("value");
            bool vSigned = ExpressionSigned(valEl);
            int vw = ExpressionWidth(valEl);
            var parts = new List<string>();
            foreach (var it in e.GetProperty("items").EnumerateArray())
            {
                if (it.TryGetProperty("lo", out var loEl) && it.TryGetProperty("hi", out var hiEl))
                {
                    int cw = Math.Max(vw, Math.Max(ExpressionWidth(loEl), ExpressionWidth(hiEl)));
                    bool cs = vSigned && ExpressionSigned(loEl) && ExpressionSigned(hiEl);
                    string loC = cs ? $"{ops}::scmp({RcSimdExpr(valEl, lang, cw, true)}, {RcSimdExpr(loEl, lang, cw, true)}, {cw}, 3)" : $"{ops}::cmp({RcSimdExpr(valEl, lang, cw, false)}, {RcSimdExpr(loEl, lang, cw, false)}, 3)";
                    string hiC = cs ? $"{ops}::scmp({RcSimdExpr(valEl, lang, cw, true)}, {RcSimdExpr(hiEl, lang, cw, true)}, {cw}, 1)" : $"{ops}::cmp({RcSimdExpr(valEl, lang, cw, false)}, {RcSimdExpr(hiEl, lang, cw, false)}, 1)";
                    parts.Add($"{ops}::land({loC}, {hiC})");
                }
                else
                {
                    int cw = Math.Max(vw, ExpressionWidth(it));
                    bool cs = vSigned && ExpressionSigned(it);
                    parts.Add($"{ops}::wild_eq({RcSimdExpr(valEl, lang, cw, cs)}, {RcSimdExpr(it, lang, cw, cs)}, {lang.MaskHex(cw)})");
                }
            }
            string acc = parts[0];
            for (int i = 1; i < parts.Count; ++i) acc = $"{ops}::lor({acc}, {parts[i]})";
            return acc;
        }

        var args = e.GetProperty("args").EnumerateArray().ToArray();
        int width = Math.Max(context, ew);
        string wm = lang.MaskHex(width);
        return kind switch
        {
            "castsigned" or "castunsigned" => Extend(RcSimdExpr(args[0], lang)),
            "countones" => Extend($"{ops}::countones({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))})"),
            "onehot" => $"{ops}::onehot({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))})",
            "onehot0" => $"{ops}::onehot0({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))})",
            "isunknown" => lang.TwoState ? "Lane::zero()" : $"w4s::isunknown({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))})",
            "clog2" => Extend($"{ops}::clog2({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))})"),
            "bitnot" => Extend($"{ops}::bit_not({RcSimdExpr(args[0], lang, width, signed)}, {wm})"),
            "neg" => Extend($"{ops}::neg({RcSimdExpr(args[0], lang, width, signed)}, {wm})"),
            "pos" => Extend(lang.TwoState ? $"w2s::mask({RcSimdExpr(args[0], lang, width, signed)}, {wm})" : $"w4s::resize({RcSimdExpr(args[0], lang, width, signed)}, {wm})"),
            "not" => $"{ops}::lnot({RcSimdExpr(args[0], lang)})",
            "bitand" => Extend($"{ops}::bit_and({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "bitor" => Extend($"{ops}::bit_or({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "bitxor" => Extend($"{ops}::bit_xor({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "bitxnor" => Extend($"{ops}::bit_xnor({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "and" => $"{ops}::land({RcSimdExpr(args[0], lang)}, {RcSimdExpr(args[1], lang)})",
            "or" => $"{ops}::lor({RcSimdExpr(args[0], lang)}, {RcSimdExpr(args[1], lang)})",
            "add" => Extend($"{ops}::add({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "sub" => Extend($"{ops}::sub({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang, width, signed)}, {wm})"),
            "mul" => Extend(signed ? $"{ops}::sproduct({RcSimdExpr(args[0], lang, width, true)}, {RcSimdExpr(args[1], lang, width, true)}, {width}, 0)" : $"{ops}::product({RcSimdExpr(args[0], lang, width)}, {RcSimdExpr(args[1], lang, width)}, {wm}, 0)"),
            "div" => Extend(signed ? $"{ops}::sproduct({RcSimdExpr(args[0], lang, width, true)}, {RcSimdExpr(args[1], lang, width, true)}, {width}, 1)" : $"{ops}::product({RcSimdExpr(args[0], lang, width)}, {RcSimdExpr(args[1], lang, width)}, {wm}, 1)"),
            "mod" => Extend(signed ? $"{ops}::sproduct({RcSimdExpr(args[0], lang, width, true)}, {RcSimdExpr(args[1], lang, width, true)}, {width}, 2)" : $"{ops}::product({RcSimdExpr(args[0], lang, width)}, {RcSimdExpr(args[1], lang, width)}, {wm}, 2)"),
            "shl" or "ashl" => Extend(TryConstShift(args[1], out int kShl) ? $"{ops}::shl_c({RcSimdExpr(args[0], lang, width, signed)}, {kShl}, {wm})" : $"{ops}::shl({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang)}, {wm})"),
            "shr" => Extend(TryConstShift(args[1], out int kShr) ? $"{ops}::shr_c({RcSimdExpr(args[0], lang, width, signed)}, {kShr}, {wm})" : $"{ops}::shr({RcSimdExpr(args[0], lang, width, signed)}, {RcSimdExpr(args[1], lang)}, {wm})"),
            "ashr" => Extend(signed ? $"{ops}::ashr({RcSimdExpr(args[0], lang, width, true)}, {RcSimdExpr(args[1], lang)}, {width}, {wm})" : $"{ops}::shr({RcSimdExpr(args[0], lang, width)}, {RcSimdExpr(args[1], lang)}, {wm})"),
            "eq" or "neq" or "caseeq" or "caseneq" or "wildeq" or "wildneq" => RcSimdEqExpr(kind, args, lang),
            "lt" or "le" or "gt" or "ge" => RcSimdCmpExpr(kind, args, lang),
            "redand" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 0)",
            "rednand" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 1)",
            "redor" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 2)",
            "rednor" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 3)",
            "redxor" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 4)",
            "redxnor" => $"{ops}::red({RcSimdExpr(args[0], lang)}, {lang.MaskHex(ExpressionWidth(args[0]))}, 5)",
            "cond" => Extend($"{ops}::cond({RcSimdExpr(args[0], lang)}, {RcSimdExpr(args[1], lang, width, signed)}, {RcSimdExpr(args[2], lang, width, signed)}, {wm})"),
            "concat" => Extend(RcSimdConcatExpr(args, lang)),
            _ => throw new ArgumentException("Unsupported SIMD RTL expression kind: " + kind)
        };
    }

    private string RcSimdEqExpr(string kind, JsonElement[] args, SimdLang lang)
    {
        int cw = Math.Max(ExpressionWidth(args[0]), ExpressionWidth(args[1]));
        bool cs = ExpressionSigned(args[0]) && ExpressionSigned(args[1]);
        string a = RcSimdExpr(args[0], lang, cw, cs), b = RcSimdExpr(args[1], lang, cw, cs), cm = lang.MaskHex(cw);
        string ops = lang.Ops;
        return kind switch
        {
            "eq" => $"{ops}::eq({a}, {b}, {cm})",
            "neq" => $"{ops}::lnot({ops}::eq({a}, {b}, {cm}))",
            "caseeq" => $"{ops}::case_eq({a}, {b}, {cm})",
            "caseneq" => $"{ops}::lnot({ops}::case_eq({a}, {b}, {cm}))",
            "wildeq" => $"{ops}::wild_eq({a}, {b}, {cm})",
            _ => $"{ops}::lnot({ops}::wild_eq({a}, {b}, {cm}))"
        };
    }

    private string RcSimdCmpExpr(string kind, JsonElement[] args, SimdLang lang)
    {
        int cw = Math.Max(ExpressionWidth(args[0]), ExpressionWidth(args[1]));
        bool cs = ExpressionSigned(args[0]) && ExpressionSigned(args[1]);
        int op = kind switch { "lt" => 0, "le" => 1, "gt" => 2, _ => 3 };
        string a = RcSimdExpr(args[0], lang, cw, cs), b = RcSimdExpr(args[1], lang, cw, cs);
        return cs ? $"{lang.Ops}::scmp({a}, {b}, {cw}, {op})" : $"{lang.Ops}::cmp({a}, {b}, {op})";
    }

    private string RcSimdConcatExpr(JsonElement[] args, SimdLang lang)
    {
        string acc = RcSimdExpr(args[0], lang);
        for (int i = 1; i < args.Length; ++i)
        {
            int bw = ExpressionWidth(args[i]);
            acc = $"{lang.Ops}::concat({acc}, {RcSimdExpr(args[i], lang)}, {bw}, {lang.MaskHex(bw)})";
        }
        return acc;
    }

    private void EmitRcSimdWordWrite(StringBuilder sb, JsonElement target, string value, string indent, string activeMask, SimdLang lang, int knownWidth = -1)
    {
        int sid = SignalId(TargetOwner(target));
        string ops = lang.Ops;
        if (Kind(target) == "ref")
        {
            string v = RcSimdStore(value, Signals[sid], lang, knownWidth);
            sb.AppendLine($"{indent}_next{sid} = {ops}::sel({activeMask}, {v}, _next{sid});");
            return;
        }
        int width = Kind(target) == "bitselect" ? 1
            : (Kind(target) == "indexedselect" ? target.GetProperty("width").GetInt32()
            : target.GetProperty("left").GetInt32() - target.GetProperty("right").GetInt32() + 1);
        bool desc = Kind(target) == "indexedselect" && target.GetProperty("descending").GetBoolean();
        string basis = Kind(target) == "bitselect" ? RcSimdExpr(target.GetProperty("index"), lang)
            : Kind(target) == "indexedselect" ? RcSimdExpr(target.GetProperty("base"), lang)
            : (lang.TwoState ? $"Lane::splat({target.GetProperty("right").GetInt32()}{lang.U64Suffix})" : $"W4xN::lit({target.GetProperty("right").GetInt32()}{lang.U64Suffix})");
        string dep = $"{ops}::dep_idx(_next{sid}, {Signals[sid].Width}, {basis}, {width}, {(desc ? "true" : "false")}, {value})";
        if (!lang.TwoState && Signals[sid].TwoState) dep = $"w4s::two_state({dep}, {lang.MaskHex(Signals[sid].Width)})";
        sb.AppendLine($"{indent}_next{sid} = {ops}::sel({activeMask}, {dep}, _next{sid});");
    }

    private void EmitRcSimdStatement(StringBuilder sb, JsonElement s, string indent, string activeMask, SimdLang lang, ref int tmp)
    {
        string kind = Kind(s);
        string ops = lang.Ops;
        if (kind == "block")
        {
            foreach (var item in s.GetProperty("items").EnumerateArray())
                EmitRcSimdStatement(sb, item, indent, activeMask, lang, ref tmp);
            return;
        }
        if (kind == "repeat")
        {
            int count = s.GetProperty("count").GetInt32();
            int id = tmp++;
            sb.AppendLine(lang.IsRust ? $"{indent}for _rep{id} in 0..{count} {{" : $"{indent}for (int _rep{id} = 0; _rep{id} < {count}; ++_rep{id}) {{");
            EmitRcSimdStatement(sb, s.GetProperty("body"), indent + "    ", activeMask, lang, ref tmp);
            sb.AppendLine($"{indent}}}");
            return;
        }
        if (kind == "if")
        {
            int id = tmp++;
            string cond = $"_c{id}", tMask = $"_mt{id}", eMask = $"_me{id}";
            sb.AppendLine($"{indent}{lang.LetConst} {cond} = {ops}::yes_mask({RcSimdExpr(s.GetProperty("condition"), lang)});");
            sb.AppendLine($"{indent}{lang.LetConst} {tMask} = Lane::band({activeMask}, {cond});");
            var thenEl = s.GetProperty("then");
            var elseEl = s.GetProperty("else");
            bool hasThen = !(Kind(thenEl) == "block" && thenEl.GetProperty("items").GetArrayLength() == 0);
            bool hasElse = !(Kind(elseEl) == "block" && elseEl.GetProperty("items").GetArrayLength() == 0);
            if (hasThen)
            {
                sb.AppendLine($"{indent}{lang.If($"Lane::any({tMask})")}");
                EmitRcSimdStatement(sb, thenEl, indent + "    ", tMask, lang, ref tmp);
                sb.AppendLine($"{indent}}}");
            }
            if (hasElse)
            {
                sb.AppendLine($"{indent}{lang.LetConst} {eMask} = Lane::band({activeMask}, Lane::bnot({cond}));");
                sb.AppendLine($"{indent}{lang.If($"Lane::any({eMask})")}");
                EmitRcSimdStatement(sb, elseEl, indent + "    ", eMask, lang, ref tmp);
                sb.AppendLine($"{indent}}}");
            }
            return;
        }
        if (kind == "case")
        {
            int id = tmp++;
            var items = s.GetProperty("items").EnumerateArray().ToArray();
            var allMatches = items.SelectMany(CaseItemMatches).ToArray();
            int cw = Math.Max(ExpressionWidth(s.GetProperty("value")), allMatches.Select(ExpressionWidth).DefaultIfEmpty(1).Max());
            string cwm = lang.MaskHex(cw);
            string ck = CaseKind(s);
            bool csSigned = ExpressionSigned(s.GetProperty("value")) && allMatches.All(ExpressionSigned);
            string sv = $"_sv{id}", rem = $"_rem{id}";
            sb.AppendLine($"{indent}{lang.LetConst} {sv} = {RcSimdExpr(s.GetProperty("value"), lang, cw, csSigned)};");
            sb.AppendLine($"{indent}{lang.LetMut} {rem} = {activeMask};");
            string fn = ck == "casez" ? "casez_eq" : (ck == "casex" ? "casex_eq" : "case_eq");
            foreach (var item in items.Where(i => !IsCaseDefault(i)))
            {
                var ms = CaseItemMatches(item);
                string cond = "";
                foreach (var m in ms)
                {
                    string term = $"{ops}::yes_mask({ops}::{fn}({sv}, {RcSimdExpr(m, lang, cw, csSigned)}, {cwm}))";
                    cond = cond.Length == 0 ? term : $"Lane::bor({cond}, {term})";
                }
                int aid = tmp++;
                string hit = $"_cm{aid}";
                sb.AppendLine($"{indent}{lang.LetConst} {hit} = Lane::band({rem}, {cond});");
                sb.AppendLine($"{indent}{lang.If($"Lane::any({hit})")}");
                EmitRcSimdStatement(sb, item.GetProperty("body"), indent + "    ", hit, lang, ref tmp);
                sb.AppendLine($"{indent}    {rem} = Lane::band({rem}, Lane::bnot({hit}));");
                sb.AppendLine($"{indent}}}");
            }
            var defItem = items.FirstOrDefault(IsCaseDefault);
            if (defItem.ValueKind != JsonValueKind.Undefined)
            {
                sb.AppendLine($"{indent}{lang.If($"Lane::any({rem})")}");
                EmitRcSimdStatement(sb, defItem.GetProperty("body"), indent + "    ", rem, lang, ref tmp);
                sb.AppendLine($"{indent}}}");
            }
            return;
        }
        if (kind == "nba")
        {
            var target = s.GetProperty("target");
            string tk = Kind(target);
            if (tk == "concat")
            {
                int id = tmp++;
                int total = ExpressionWidth(target), remaining = total;
                string rhs = $"_nc{id}";
                string raw = RcSimdExpr(s.GetProperty("value"), lang, total);
                sb.AppendLine($"{indent}{lang.LetConst} {rhs} = {(lang.TwoState ? $"w2s::mask({raw}, {lang.MaskHex(total)})" : $"w4s::resize({raw}, {lang.MaskHex(total)})")};");
                foreach (var leaf in TargetLeaves(target))
                {
                    int w = ExpressionWidth(leaf);
                    remaining -= w;
                    string part = remaining == 0
                        ? (lang.TwoState ? $"w2s::mask({rhs}, {lang.MaskHex(w)})" : $"w4s::resize({rhs}, {lang.MaskHex(w)})")
                        : $"{ops}::sel_part_fast({rhs}, {remaining}, {lang.MaskHex(w)})";
                    EmitRcSimdWordWrite(sb, leaf, part, indent, activeMask, lang, w);
                }
                return;
            }
            if (tk is "ref" or "bitselect" or "partselect" or "indexedselect")
            {
                int tw = ExpressionWidth(target);
                var valEl = s.GetProperty("value");
                int vw = ExpressionWidth(valEl);
                bool exactWidth = vw == tw && !(ExpressionSigned(valEl) && tw > vw);
                string expr = RcSimdExpr(valEl, lang, tw);
                EmitRcSimdWordWrite(sb, target, expr, indent, activeMask, lang, exactWidth ? tw : -1);
                return;
            }
            int mid = MemoryId(Name(target));
            var mem = Memories[mid];
            string idx = RcSimdMemIdx(target, mid, lang);
            string rawVal = RcSimdExpr(s.GetProperty("value"), lang, mem.Width);
            string val = lang.TwoState
                ? (mem.Width >= 64 ? rawVal : $"w2s::mask({rawVal}, {lang.MaskHex(mem.Width)})")
                : (mem.TwoState ? $"w4s::two_state({rawVal}, {lang.MaskHex(mem.Width)})" : $"w4s::resize({rawVal}, {lang.MaskHex(mem.Width)})");
            sb.AppendLine($"{indent}{lang.MemLogPush(mid, mem.Depth, activeMask, idx, val)}");
            return;
        }
        throw new ArgumentException("Unsupported SIMD RTL statement kind: " + kind);
    }

    private string SimdInitValue(RtlSignal sig, SimdLang lang)
    {
        if (lang.TwoState) return "Lane::zero()";
        if (sig.Name == Clock || sig.TwoState) return "W4xN::zero()";
        string m = lang.MaskHex(sig.Width);
        return $"W4xN::splat({m}, {m})";
    }

    // =========================================================================
    // Rust Lockstep SIMD Emitter (#![forbid(unsafe_code)], 4/8 lanes)
    // =========================================================================

    public string EmitRustSimdModel(string top, int lanes, RtlStateMode stateMode = RtlStateMode.FourState)
    {
        ValidateSimdLanes(lanes);
        if (!Identifier(top) || ("V" + top).Contains("__", StringComparison.Ordinal)) throw new ArgumentException("Invalid external model top name.", nameof(top));
        if (!CanUseSimdLanes(stateMode))
            throw new IrValidationException("SIMD --lanes export currently supports non-timed <=64-bit event-driven and combinational designs without runtime loops, forces, SVA, or dynamic containers.");
        bool twoState = stateMode == RtlStateMode.TwoState;
        var lang = new SimdLang(true, lanes, twoState, "self.", "", "u64", "u64::MAX", "let mut", "let");
        var portNames = RustPortNames();
        var procs = CombinationalOnly ? Array.Empty<JsonElement>() : (Kind(Body) == "parallel" ? Body.GetProperty("items").EnumerateArray().ToArray() : [Body]);
        var eventIds = CombinationalOnly ? Array.Empty<int>() : EventSignals.Select(SignalId).ToArray();
        int[] seqIds = CombinationalOnly ? [] : Statements(Body).Where(e => Kind(e) == "nba" && Kind(e.GetProperty("target")) != "index")
            .SelectMany(e => TargetLeaves(e.GetProperty("target"))).Select(t => SignalId(TargetOwner(t)))
            .Distinct().Order().ToArray();
        bool combPureInternal = !CombinationalOnly && SettledSteps.Count > 0 && SettledSteps.All(s => CsExprIsPureInternal(s.GetProperty("value")));
        string wt = lang.WordType;
        string st = twoState ? "u64" : "W4";

        var sb = new StringBuilder(16384);
        sb.AppendLine("#![forbid(unsafe_code)]");
        sb.AppendLine("#![allow(dead_code, unused_variables, unused_mut, non_snake_case, non_camel_case_types, clippy::all)]");
        sb.AppendLine("pub mod simd_runtime;");
        sb.AppendLine("pub use simd_runtime::{LANES, Lane, W4, W4xN, w2s, w4s, SimdMemLog2, SimdMemLog4};");
        sb.AppendLine();
        sb.AppendLine($"pub struct V{top} {{");
        sb.AppendLine("    time: u64,");
        if (combPureInternal) sb.AppendLine("    comb_dirty: bool,");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine($"    s{i}: {wt},");
        foreach (int id in eventIds)
            sb.AppendLine($"    prev{id}: {wt},");
        for (int i = 0; i < Memories.Count; ++i)
        {
            int total = Memories[i].Depth * lanes;
            bool heap = total > 4096;
            string ty = heap ? "Vec<u64>" : $"[u64; {total}]";
            sb.AppendLine($"    m{i}_a: {ty},");
            if (!twoState) sb.AppendLine($"    m{i}_b: {ty},");
        }
        if (Memories.Count > 0)
            sb.AppendLine($"    mem_log: {(twoState ? "SimdMemLog2" : "SimdMemLog4")},");
        sb.AppendLine("}");
        sb.AppendLine();
        sb.AppendLine($"impl Default for V{top} {{ fn default() -> Self {{ Self::new() }} }}");
        sb.AppendLine();
        sb.AppendLine($"impl V{top} {{");
        sb.AppendLine($"    pub const LANES: usize = {lanes};");
        sb.AppendLine();
        sb.AppendLine("    pub fn new() -> Self {");
        sb.AppendLine("        Self {");
        sb.AppendLine("            time: 0,");
        if (combPureInternal) sb.AppendLine("            comb_dirty: true,");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine($"            s{i}: {SimdInitValue(Signals[i], lang)},");
        foreach (int id in eventIds)
        {
            var sig = Signals[id];
            string init = twoState ? "Lane::zero()" : (sig.Name == Clock || sig.TwoState ? "W4xN::zero()" : "W4xN::splat(1u64, 1u64)");
            sb.AppendLine($"            prev{id}: {init},");
        }
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            int total = mem.Depth * lanes;
            bool heap = total > 4096;
            string initV = twoState || mem.TwoState ? "0u64" : lang.MaskHex(mem.Width);
            sb.AppendLine($"            m{i}_a: {(heap ? $"vec![{initV}; {total}]" : $"[{initV}; {total}]")},");
            if (!twoState) sb.AppendLine($"            m{i}_b: {(heap ? $"vec![{initV}; {total}]" : $"[{initV}; {total}]")},");
        }
        if (Memories.Count > 0)
            sb.AppendLine($"            mem_log: {(twoState ? "SimdMemLog2" : "SimdMemLog4")}::new(),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine();
        sb.AppendLine("    #[inline(always)] pub fn time(&self) -> u64 { self.time }");
        sb.AppendLine("    #[inline(always)] pub fn time_inc(&mut self, delta: u64) { self.time = self.time.wrapping_add(delta); }");
        sb.AppendLine("    pub fn final_model(&mut self) {}");
        sb.AppendLine();

        foreach (var sig in Signals.Where(s => s.Direction != "internal"))
        {
            int id = SignalId(sig.Name);
            string pn = portNames[sig.Name];
            string m = lang.MaskHex(sig.Width);
            if (sig.Direction == "input")
            {
                if (twoState)
                {
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}(&mut self, lane: usize, value: u64) {{ self.s{id}.v[lane] = value & {m}; }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_all(&mut self, value: u64) {{ self.s{id} = Lane::splat(value & {m}); }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_vec(&mut self, value: Lane) {{ self.s{id} = w2s::mask(value, {m}); }}");
                }
                else
                {
                    string norm = sig.TwoState ? $"W4::lit((value.a & !value.b) & {m})" : $"W4::new(value.a & {m}, value.b & {m})";
                    string normVec = sig.TwoState ? $"w4s::two_state(value, {m})" : $"w4s::resize(value, {m})";
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}(&mut self, lane: usize, value: W4) {{ let v = {norm}; self.s{id}.a.v[lane] = v.a; self.s{id}.b.v[lane] = v.b; }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_u64(&mut self, lane: usize, value: u64) {{ self.s{id}.a.v[lane] = value & {m}; self.s{id}.b.v[lane] = 0; }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_all(&mut self, value: W4) {{ let v = {norm}; self.s{id} = W4xN::splat(v.a, v.b); }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_all_u64(&mut self, value: u64) {{ self.s{id} = W4xN::lit(value & {m}); }}");
                    sb.AppendLine($"    #[inline(always)] pub fn set_{pn}_vec(&mut self, value: W4xN) {{ self.s{id} = {normVec}; }}");
                }
            }
            if (twoState)
            {
                sb.AppendLine($"    #[inline(always)] pub fn get_{pn}(&self, lane: usize) -> u64 {{ self.s{id}.v[lane] }}");
                sb.AppendLine($"    #[inline(always)] pub fn get_{pn}_vec(&self) -> Lane {{ self.s{id} }}");
                sb.AppendLine($"    #[inline(always)] pub fn diverged_mask_{pn}(&self, golden_lane: usize) -> u32 {{ w2s::diverged_mask(self.s{id}, golden_lane) }}");
            }
            else
            {
                sb.AppendLine($"    #[inline(always)] pub fn get_{pn}(&self, lane: usize) -> W4 {{ W4::new(self.s{id}.a.v[lane], self.s{id}.b.v[lane]) }}");
                sb.AppendLine($"    #[inline(always)] pub fn get_{pn}_u64(&self, lane: usize) -> u64 {{ self.s{id}.a.v[lane] }}");
                sb.AppendLine($"    #[inline(always)] pub fn get_{pn}_vec(&self) -> W4xN {{ self.s{id} }}");
                sb.AppendLine($"    #[inline(always)] pub fn diverged_mask_{pn}(&self, golden_lane: usize) -> u32 {{ w4s::diverged_mask(self.s{id}, golden_lane) }}");
            }
        }
        sb.AppendLine();

        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
            {
                sb.AppendLine($"    #[inline(always)] fn read_mem_{i}(&self, idx: Lane) -> Lane {{");
                sb.AppendLine("        let mut out = [0u64; LANES];");
                sb.AppendLine("        for l in 0..LANES {");
                sb.AppendLine($"            let ix = idx.v[l] as usize;");
                sb.AppendLine($"            out[l] = if ix < {mem.Depth} {{ self.m{i}_a[l * {mem.Depth} + ix] & {m} }} else {{ 0u64 }};");
                sb.AppendLine("        }");
                sb.AppendLine("        Lane { v: out }");
                sb.AppendLine("    }");
            }
            else
            {
                string oob = mem.TwoState ? "0u64" : m;
                sb.AppendLine($"    #[inline(always)] fn read_mem_{i}(&self, idx: W4xN) -> W4xN {{");
                sb.AppendLine("        let mut oa = [0u64; LANES]; let mut ob = [0u64; LANES];");
                sb.AppendLine("        for l in 0..LANES {");
                sb.AppendLine($"            let ix = idx.a.v[l] as usize;");
                sb.AppendLine($"            if idx.b.v[l] == 0 && ix < {mem.Depth} {{");
                sb.AppendLine($"                let pos = l * {mem.Depth} + ix;");
                sb.AppendLine($"                oa[l] = self.m{i}_a[pos] & {m}; ob[l] = self.m{i}_b[pos] & {m};");
                sb.AppendLine($"            }} else {{ oa[l] = {oob}; ob[l] = {oob}; }}");
                sb.AppendLine("        }");
                sb.AppendLine("        W4xN { a: Lane { v: oa }, b: Lane { v: ob } }");
                sb.AppendLine("    }");
            }
        }

        sb.AppendLine($"    pub fn memory_read(&self, mem_id: usize, lane: usize, index: usize) -> {st} {{");
        sb.AppendLine("        match mem_id {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
                sb.AppendLine($"            {i} => if index < {mem.Depth} {{ self.m{i}_a[lane * {mem.Depth} + index] & {m} }} else {{ 0u64 }},");
            else
                sb.AppendLine($"            {i} => if index < {mem.Depth} {{ let p = lane * {mem.Depth} + index; W4::new(self.m{i}_a[p] & {m}, self.m{i}_b[p] & {m}) }} else {{ W4::new({m}, {m}) }},");
        }
        sb.AppendLine($"            _ => {(twoState ? "0u64" : "W4::zero()")},");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine($"    pub fn memory_write(&mut self, mem_id: usize, lane: usize, index: usize, value: {st}) {{");
        sb.AppendLine("        match mem_id {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
                sb.AppendLine($"            {i} => if index < {mem.Depth} {{ self.m{i}_a[lane * {mem.Depth} + index] = value & {m};{(combPureInternal ? " self.comb_dirty = true;" : "")} }},");
            else
            {
                string va = mem.TwoState ? $"(value.a & !value.b) & {m}" : $"value.a & {m}";
                string vb = mem.TwoState ? "0u64" : $"value.b & {m}";
                sb.AppendLine($"            {i} => if index < {mem.Depth} {{ let p = lane * {mem.Depth} + index; self.m{i}_a[p] = {va}; self.m{i}_b[p] = {vb};{(combPureInternal ? " self.comb_dirty = true;" : "")} }},");
            }
        }
        sb.AppendLine("            _ => {}");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine();
        sb.AppendLine($"    pub const SIGNAL_COUNT: usize = {Signals.Count};");
        sb.AppendLine("    const SIGNALS_META: &'static [(&'static str, u32)] = &[" + string.Join(", ", Signals.Select(s => $"({CppStringLiteral(s.SourcePath ?? s.Name)}, {s.Width}u32)")) + "];");
        sb.AppendLine("    #[inline(always)] pub fn signal_count(&self) -> usize { Self::SIGNAL_COUNT }");
        sb.AppendLine("    pub fn signal_name(&self, id: usize) -> Option<&'static str> { Self::SIGNALS_META.get(id).map(|m| m.0) }");
        sb.AppendLine("    pub fn signal_width(&self, id: usize) -> Option<u32> { Self::SIGNALS_META.get(id).map(|m| m.1) }");
        sb.AppendLine("    pub fn signal_by_name(&self, name: &str) -> Option<usize> { Self::SIGNALS_META.iter().position(|m| m.0 == name) }");
        sb.AppendLine("    pub fn get_signal(&self, lane: usize, id: usize) -> Result<u64, &'static str> {");
        sb.AppendLine("        if lane >= LANES { return Err(\"lane out of range\"); }");
        sb.AppendLine("        match id {");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"            {i} => Ok(self.s{i}.v[lane]),"
                : $"            {i} => Ok(self.s{i}.a.v[lane] & !self.s{i}.b.v[lane]),");
        sb.AppendLine("            _ => Err(\"invalid signal id\"),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        string rsCombDirty = combPureInternal ? " self.comb_dirty = true;" : "";
        sb.AppendLine("    pub fn deposit_signal(&mut self, lane: usize, id: usize, value: u64) -> Result<(), &'static str> {");
        sb.AppendLine("        if lane >= LANES { return Err(\"lane out of range\"); }");
        sb.AppendLine("        match id {");
        for (int i = 0; i < Signals.Count; ++i)
        {
            string m = lang.MaskHex(Signals[i].Width);
            if (twoState)
                sb.AppendLine($"            {i} => {{ self.s{i}.v[lane] = value & {m};{rsCombDirty} Ok(()) }}");
            else
                sb.AppendLine($"            {i} => {{ self.s{i}.a.v[lane] = value & {m}; self.s{i}.b.v[lane] = 0u64;{rsCombDirty} Ok(()) }}");
        }
        sb.AppendLine("            _ => Err(\"invalid signal id\"),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    pub fn flip_signal_bit(&mut self, lane: usize, id: usize, bit: u32) -> Result<(), &'static str> {");
        sb.AppendLine("        if lane >= LANES { return Err(\"lane out of range\"); }");
        sb.AppendLine("        let meta = Self::SIGNALS_META.get(id).ok_or(\"invalid signal id\")?;");
        sb.AppendLine("        if bit >= meta.1 { return Err(\"bit index out of range\"); }");
        sb.AppendLine("        let bm = 1u64 << bit;");
        sb.AppendLine("        match id {");
        for (int i = 0; i < Signals.Count; ++i)
        {
            if (twoState)
                sb.AppendLine($"            {i} => {{ self.s{i}.v[lane] ^= bm;{rsCombDirty} Ok(()) }}");
            else
                sb.AppendLine($"            {i} => {{ self.s{i}.a.v[lane] ^= !self.s{i}.b.v[lane] & bm;{rsCombDirty} Ok(()) }}");
        }
        sb.AppendLine("            _ => Err(\"invalid signal id\"),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    pub fn flip_memory_bit(&mut self, lane: usize, mem_id: usize, addr: usize, bit: u32) -> Result<(), &'static str> {");
        sb.AppendLine("        if lane >= LANES { return Err(\"lane out of range\"); }");
        sb.AppendLine("        let bm = 1u64 << bit;");
        sb.AppendLine("        match mem_id {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            if (twoState)
                sb.AppendLine($"            {i} => {{ if addr >= {mem.Depth} {{ return Err(\"memory address out of range\"); }} if bit >= {mem.Width}u32 {{ return Err(\"bit index out of range\"); }} self.m{i}_a[lane * {mem.Depth} + addr] ^= bm;{rsCombDirty} Ok(()) }}");
            else
                sb.AppendLine($"            {i} => {{ if addr >= {mem.Depth} {{ return Err(\"memory address out of range\"); }} if bit >= {mem.Width}u32 {{ return Err(\"bit index out of range\"); }} let p = lane * {mem.Depth} + addr; self.m{i}_a[p] ^= !self.m{i}_b[p] & bm;{rsCombDirty} Ok(()) }}");
        }
        sb.AppendLine("            _ => Err(\"invalid memory id\"),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    pub fn diverged_mask_signal(&self, id: usize, golden_lane: usize) -> Result<u32, &'static str> {");
        sb.AppendLine("        if golden_lane >= LANES { return Err(\"golden lane out of range\"); }");
        sb.AppendLine("        match id {");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"            {i} => Ok(w2s::diverged_mask(self.s{i}, golden_lane)),"
                : $"            {i} => Ok(w4s::diverged_mask(self.s{i}, golden_lane)),");
        sb.AppendLine("            _ => Err(\"invalid signal id\"),");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    pub fn any_state_diverged_mask(&self, golden_lane: usize) -> u32 {");
        sb.AppendLine("        let mut mask = 0u32;");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"        mask |= w2s::diverged_mask(self.s{i}, golden_lane);"
                : $"        mask |= w4s::diverged_mask(self.s{i}, golden_lane);");
        sb.AppendLine("        mask");
        sb.AppendLine("    }");
        sb.AppendLine();

        sb.AppendLine("    #[inline(always)] fn settle(&mut self) {");
        foreach (var step in SettledSteps)
        {
            int id = SignalId(Name(step.GetProperty("target")));
            var rhs = step.GetProperty("value");
            int vw = ExpressionWidth(rhs);
            bool exactWidth = vw == Signals[id].Width && !(ExpressionSigned(rhs) && Signals[id].Width > vw);
            string expr = RcSimdExpr(rhs, lang, Signals[id].Width);
            sb.AppendLine($"        self.s{id} = {RcSimdStore(expr, Signals[id], lang, exactWidth ? Signals[id].Width : -1)};");
        }
        sb.AppendLine("    }");
        sb.AppendLine();

        EmitRcSimdEval(sb, lang, procs, eventIds, seqIds, combPureInternal);
        sb.AppendLine("}");
        return sb.ToString();
    }

    // =========================================================================
    // C++26 std::simd Lockstep SIMD Emitter (4/8 lanes)
    // =========================================================================

    public string EmitCppSimdModelHeader(string top, int lanes, RtlStateMode stateMode = RtlStateMode.FourState)
    {
        ValidateSimdLanes(lanes);
        if (!Identifier(top) || ("V" + top).Contains("__", StringComparison.Ordinal)) throw new ArgumentException("Invalid external model top name.", nameof(top));
        if (!CanUseSimdLanes(stateMode))
            throw new IrValidationException("SIMD --lanes export currently supports non-timed <=64-bit event-driven and combinational designs without runtime loops, forces, SVA, or dynamic containers.");
        bool twoState = stateMode == RtlStateMode.TwoState;
        var lang = new SimdLang(false, lanes, twoState, "", "_", "ULL", "0xffffffffffffffffULL", "auto", "const auto");
        var portNames = ExternalPortNames();
        var procs = CombinationalOnly ? Array.Empty<JsonElement>() : (Kind(Body) == "parallel" ? Body.GetProperty("items").EnumerateArray().ToArray() : [Body]);
        var eventIds = CombinationalOnly ? Array.Empty<int>() : EventSignals.Select(SignalId).ToArray();
        int[] seqIds = CombinationalOnly ? [] : Statements(Body).Where(e => Kind(e) == "nba" && Kind(e.GetProperty("target")) != "index")
            .SelectMany(e => TargetLeaves(e.GetProperty("target"))).Select(t => SignalId(TargetOwner(t)))
            .Distinct().Order().ToArray();
        bool combPureInternal = !CombinationalOnly && SettledSteps.Count > 0 && SettledSteps.All(s => CsExprIsPureInternal(s.GetProperty("value")));
        string wt = lang.WordType;
        string st = twoState ? "uint64_t" : "W4";

        var sb = new StringBuilder(16384);
        sb.AppendLine("#pragma once");
        sb.AppendLine("#include \"simd_runtime.h\"");
        sb.AppendLine("#include <array>");
        sb.AppendLine("#include <cstddef>");
        sb.AppendLine("#include <cstdint>");
        sb.AppendLine("#include <cstring>");
        sb.AppendLine("#include <stdexcept>");
        sb.AppendLine("#include <string_view>");
        sb.AppendLine("#include <vector>");
        sb.AppendLine();
        sb.AppendLine($"class V{top} {{");
        sb.AppendLine("public:");
        sb.AppendLine("    using Lane = velosim_simd::Lane;");
        sb.AppendLine("    using W4 = velosim_simd::W4;");
        sb.AppendLine("    using W4xN = velosim_simd::W4xN;");
        sb.AppendLine($"    static constexpr int kLanes = {lanes};");
        sb.AppendLine("    static constexpr std::string_view kSimdBackend = velosim_simd::kSimdBackend;");
        sb.AppendLine();
        sb.AppendLine($"    V{top}() {{");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine($"        s{i}_ = {SimdInitValue(Signals[i], lang)};");
        foreach (int id in eventIds)
        {
            var sig = Signals[id];
            string init = twoState ? "Lane::zero()" : (sig.Name == Clock || sig.TwoState ? "W4xN::zero()" : "W4xN::splat(1ULL, 1ULL)");
            sb.AppendLine($"        prev{id}_ = {init};");
        }
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            int total = mem.Depth * lanes;
            string initV = twoState || mem.TwoState ? "0ULL" : lang.MaskHex(mem.Width);
            if (total > 4096)
            {
                sb.AppendLine($"        m{i}_a_.assign({total}, {initV});");
                if (!twoState) sb.AppendLine($"        m{i}_b_.assign({total}, {initV});");
            }
            else
            {
                sb.AppendLine($"        m{i}_a_.fill({initV});");
                if (!twoState) sb.AppendLine($"        m{i}_b_.fill({initV});");
            }
        }
        sb.AppendLine("    }");
        sb.AppendLine();
        sb.AppendLine("    inline uint64_t time() const { return time_; }");
        sb.AppendLine("    inline void timeInc(uint64_t delta) { time_ += delta; }");
        sb.AppendLine("    inline void final() {}");
        sb.AppendLine();

        foreach (var sig in Signals.Where(s => s.Direction != "internal"))
        {
            int id = SignalId(sig.Name);
            string pn = portNames[sig.Name];
            string m = lang.MaskHex(sig.Width);
            if (sig.Direction == "input")
            {
                if (twoState)
                {
                    sb.AppendLine($"    inline void set_{pn}(int lane, uint64_t value) {{ s{id}_.set(lane, value & {m}); }}");
                    sb.AppendLine($"    inline void set_{pn}_all(uint64_t value) {{ s{id}_ = Lane::splat(value & {m}); }}");
                    sb.AppendLine($"    inline void set_{pn}_vec(Lane value) {{ s{id}_ = velosim_simd::w2s::mask(value, {m}); }}");
                }
                else
                {
                    string norm = sig.TwoState ? $"W4::lit((value.a & ~value.b) & {m})" : $"W4::from_ab(value.a & {m}, value.b & {m})";
                    string normVec = sig.TwoState ? $"velosim_simd::w4s::two_state(value, {m})" : $"velosim_simd::w4s::resize(value, {m})";
                    sb.AppendLine($"    inline void set_{pn}(int lane, W4 value) {{ W4 v = {norm}; s{id}_.a.set(lane, v.a); s{id}_.b.set(lane, v.b); }}");
                    sb.AppendLine($"    inline void set_{pn}_u64(int lane, uint64_t value) {{ s{id}_.a.set(lane, value & {m}); s{id}_.b.set(lane, 0ULL); }}");
                    sb.AppendLine($"    inline void set_{pn}_all(W4 value) {{ W4 v = {norm}; s{id}_ = W4xN::splat(v.a, v.b); }}");
                    sb.AppendLine($"    inline void set_{pn}_all_u64(uint64_t value) {{ s{id}_ = W4xN::lit(value & {m}); }}");
                    sb.AppendLine($"    inline void set_{pn}_vec(W4xN value) {{ s{id}_ = {normVec}; }}");
                }
            }
            if (twoState)
            {
                sb.AppendLine($"    inline uint64_t get_{pn}(int lane) const {{ return s{id}_.get(lane); }}");
                sb.AppendLine($"    inline Lane get_{pn}_vec() const {{ return s{id}_; }}");
                sb.AppendLine($"    inline uint32_t diverged_mask_{pn}(int golden_lane = 0) const {{ return velosim_simd::w2s::diverged_mask(s{id}_, golden_lane); }}");
            }
            else
            {
                sb.AppendLine($"    inline W4 get_{pn}(int lane) const {{ return W4::from_ab(s{id}_.a.get(lane), s{id}_.b.get(lane)); }}");
                sb.AppendLine($"    inline uint64_t get_{pn}_u64(int lane) const {{ return s{id}_.a.get(lane); }}");
                sb.AppendLine($"    inline W4xN get_{pn}_vec() const {{ return s{id}_; }}");
                sb.AppendLine($"    inline uint32_t diverged_mask_{pn}(int golden_lane = 0) const {{ return velosim_simd::w4s::diverged_mask(s{id}_, golden_lane); }}");
            }
        }
        sb.AppendLine();

        sb.AppendLine($"    {st} memory_read(int mem_id, int lane, size_t index) const {{");
        sb.AppendLine("        switch (mem_id) {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
                sb.AppendLine($"            case {i}: return index < {mem.Depth} ? (m{i}_a_[static_cast<size_t>(lane) * {mem.Depth} + index] & {m}) : 0ULL;");
            else
                sb.AppendLine($"            case {i}: return index < {mem.Depth} ? W4::from_ab(m{i}_a_[static_cast<size_t>(lane) * {mem.Depth} + index] & {m}, m{i}_b_[static_cast<size_t>(lane) * {mem.Depth} + index] & {m}) : W4::from_ab({m}, {m});");
        }
        sb.AppendLine($"            default: return {(twoState ? "0ULL" : "W4::zero()")};");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine($"    void memory_write(int mem_id, int lane, size_t index, {st} value) {{");
        sb.AppendLine("        switch (mem_id) {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
                sb.AppendLine($"            case {i}: if (index < {mem.Depth}) {{ m{i}_a_[static_cast<size_t>(lane) * {mem.Depth} + index] = value & {m};{(combPureInternal ? " comb_dirty_ = true;" : "")} }} break;");
            else
            {
                string va = mem.TwoState ? $"(value.a & ~value.b) & {m}" : $"value.a & {m}";
                string vb = mem.TwoState ? "0ULL" : $"value.b & {m}";
                sb.AppendLine($"            case {i}: if (index < {mem.Depth}) {{ size_t p = static_cast<size_t>(lane) * {mem.Depth} + index; m{i}_a_[p] = {va}; m{i}_b_[p] = {vb};{(combPureInternal ? " comb_dirty_ = true;" : "")} }} break;");
            }
        }
        sb.AppendLine("            default: break;");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine();
        sb.AppendLine($"    static constexpr int signalCount() noexcept {{ return {Signals.Count}; }}");
        sb.AppendLine("    const char* signalName(int id) const {");
        sb.AppendLine("        static constexpr const char* kNames[] = {" + string.Join(", ", Signals.Select(s => CppStringLiteral(s.SourcePath ?? s.Name))) + "};");
        sb.AppendLine($"        if (id < 0 || id >= {Signals.Count}) throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        return kNames[id];");
        sb.AppendLine("    }");
        sb.AppendLine("    int signalWidth(int id) const {");
        sb.AppendLine("        static constexpr int kWidths[] = {" + string.Join(", ", Signals.Select(s => s.Width.ToString())) + "};");
        sb.AppendLine($"        if (id < 0 || id >= {Signals.Count}) throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        return kWidths[id];");
        sb.AppendLine("    }");
        sb.AppendLine("    int signalByName(const char* name) const {");
        sb.AppendLine("        if (!name) return -1;");
        sb.AppendLine($"        for (int i = 0; i < {Signals.Count}; ++i) if (std::strcmp(signalName(i), name) == 0) return i;");
        sb.AppendLine("        return -1;");
        sb.AppendLine("    }");
        sb.AppendLine("    uint64_t getSignal(int lane, int id) const {");
        sb.AppendLine("        if (lane < 0 || lane >= kLanes) throw std::out_of_range(\"lane out of range\");");
        sb.AppendLine("        switch (id) {");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"            case {i}: return s{i}_.get(lane);"
                : $"            case {i}: return s{i}_.a.get(lane) & ~s{i}_.b.get(lane);");
        sb.AppendLine("            default: throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        string cppCombDirty = combPureInternal ? " comb_dirty_ = true;" : "";
        sb.AppendLine("    void depositSignal(int lane, int id, uint64_t value) {");
        sb.AppendLine("        if (lane < 0 || lane >= kLanes) throw std::out_of_range(\"lane out of range\");");
        sb.AppendLine("        switch (id) {");
        for (int i = 0; i < Signals.Count; ++i)
        {
            string m = lang.MaskHex(Signals[i].Width);
            if (twoState)
                sb.AppendLine($"            case {i}: s{i}_.set(lane, value & {m});{cppCombDirty} break;");
            else
                sb.AppendLine($"            case {i}: s{i}_.a.set(lane, value & {m}); s{i}_.b.set(lane, 0ULL);{cppCombDirty} break;");
        }
        sb.AppendLine("            default: throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    void flipSignalBit(int lane, int id, int bit) {");
        sb.AppendLine("        if (lane < 0 || lane >= kLanes) throw std::out_of_range(\"lane out of range\");");
        sb.AppendLine("        int w = signalWidth(id);");
        sb.AppendLine("        if (bit < 0 || bit >= w) throw std::out_of_range(\"bit index out of range\");");
        sb.AppendLine("        uint64_t bm = 1ULL << bit;");
        sb.AppendLine("        switch (id) {");
        for (int i = 0; i < Signals.Count; ++i)
        {
            if (twoState)
                sb.AppendLine($"            case {i}: s{i}_.set(lane, s{i}_.get(lane) ^ bm);{cppCombDirty} break;");
            else
                sb.AppendLine($"            case {i}: s{i}_.a.set(lane, s{i}_.a.get(lane) ^ (~s{i}_.b.get(lane) & bm));{cppCombDirty} break;");
        }
        sb.AppendLine("            default: throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    void flipMemoryBit(int lane, int mem_id, size_t addr, int bit) {");
        sb.AppendLine("        if (lane < 0 || lane >= kLanes) throw std::out_of_range(\"lane out of range\");");
        sb.AppendLine("        uint64_t bm = 1ULL << bit;");
        sb.AppendLine("        switch (mem_id) {");
        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            if (twoState)
                sb.AppendLine($"            case {i}: if (addr >= {mem.Depth}) throw std::out_of_range(\"memory address out of range\"); if (bit < 0 || bit >= {mem.Width}) throw std::out_of_range(\"bit index out of range\"); m{i}_a_[static_cast<size_t>(lane) * {mem.Depth} + addr] ^= bm;{cppCombDirty} break;");
            else
                sb.AppendLine($"            case {i}: {{ if (addr >= {mem.Depth}) throw std::out_of_range(\"memory address out of range\"); if (bit < 0 || bit >= {mem.Width}) throw std::out_of_range(\"bit index out of range\"); size_t p = static_cast<size_t>(lane) * {mem.Depth} + addr; m{i}_a_[p] ^= ~m{i}_b_[p] & bm;{cppCombDirty} break; }}");
        }
        sb.AppendLine("            default: throw std::out_of_range(\"invalid memory id\");");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    uint32_t divergedMaskSignal(int id, int golden_lane = 0) const {");
        sb.AppendLine("        if (golden_lane < 0 || golden_lane >= kLanes) throw std::out_of_range(\"golden lane out of range\");");
        sb.AppendLine("        switch (id) {");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"            case {i}: return velosim_simd::w2s::diverged_mask(s{i}_, golden_lane);"
                : $"            case {i}: return velosim_simd::w4s::diverged_mask(s{i}_, golden_lane);");
        sb.AppendLine("            default: throw std::out_of_range(\"invalid signal id\");");
        sb.AppendLine("        }");
        sb.AppendLine("    }");
        sb.AppendLine("    uint32_t anyStateDivergedMask(int golden_lane = 0) const {");
        sb.AppendLine("        if (golden_lane < 0 || golden_lane >= kLanes) throw std::out_of_range(\"golden lane out of range\");");
        sb.AppendLine("        uint32_t mask = 0U;");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine(twoState
                ? $"        mask |= velosim_simd::w2s::diverged_mask(s{i}_, golden_lane);"
                : $"        mask |= velosim_simd::w4s::diverged_mask(s{i}_, golden_lane);");
        sb.AppendLine("        return mask;");
        sb.AppendLine("    }");
        sb.AppendLine();

        EmitRcSimdEval(sb, lang, procs, eventIds, seqIds, combPureInternal);
        sb.AppendLine();
        sb.AppendLine("private:");
        sb.AppendLine("    inline void settle() {");
        sb.AppendLine("        using namespace velosim_simd;");
        foreach (var step in SettledSteps)
        {
            int id = SignalId(Name(step.GetProperty("target")));
            var rhs = step.GetProperty("value");
            int vw = ExpressionWidth(rhs);
            bool exactWidth = vw == Signals[id].Width && !(ExpressionSigned(rhs) && Signals[id].Width > vw);
            string expr = RcSimdExpr(rhs, lang, Signals[id].Width);
            sb.AppendLine($"        s{id}_ = {RcSimdStore(expr, Signals[id], lang, exactWidth ? Signals[id].Width : -1)};");
        }
        sb.AppendLine("    }");

        for (int i = 0; i < Memories.Count; ++i)
        {
            var mem = Memories[i];
            string m = lang.MaskHex(mem.Width);
            if (twoState)
            {
                sb.AppendLine($"    inline Lane read_mem_{i}(Lane idx) const {{");
                sb.AppendLine("        return Lane::from_gen([&](int l) -> uint64_t {");
                sb.AppendLine($"            size_t ix = static_cast<size_t>(idx.get(l));");
                sb.AppendLine($"            return ix < {mem.Depth} ? (m{i}_a_[static_cast<size_t>(l) * {mem.Depth} + ix] & {m}) : 0ULL;");
                sb.AppendLine("        });");
                sb.AppendLine("    }");
            }
            else
            {
                string oob = mem.TwoState ? "0ULL" : m;
                sb.AppendLine($"    inline W4xN read_mem_{i}(W4xN idx) const {{");
                sb.AppendLine("        alignas(velosim_simd::kAlign) uint64_t oa[kLanes]{}, ob[kLanes]{};");
                sb.AppendLine("        for (int l = 0; l < kLanes; ++l) {");
                sb.AppendLine($"            size_t ix = static_cast<size_t>(idx.a.get(l));");
                sb.AppendLine($"            if (idx.b.get(l) == 0ULL && ix < {mem.Depth}) {{");
                sb.AppendLine($"                size_t p = static_cast<size_t>(l) * {mem.Depth} + ix;");
                sb.AppendLine($"                oa[l] = m{i}_a_[p] & {m}; ob[l] = m{i}_b_[p] & {m};");
                sb.AppendLine($"            }} else {{ oa[l] = {oob}; ob[l] = {oob}; }}");
                sb.AppendLine("        }");
                sb.AppendLine("        return {Lane::load_aligned(oa), Lane::load_aligned(ob)};");
                sb.AppendLine("    }");
            }
        }

        sb.AppendLine("    uint64_t time_ = 0;");
        if (combPureInternal) sb.AppendLine("    bool comb_dirty_ = true;");
        for (int i = 0; i < Signals.Count; ++i)
            sb.AppendLine($"    {wt} s{i}_{{}};");
        foreach (int id in eventIds)
            sb.AppendLine($"    {wt} prev{id}_{{}};");
        for (int i = 0; i < Memories.Count; ++i)
        {
            int total = Memories[i].Depth * lanes;
            string ty = total > 4096 ? "std::vector<uint64_t>" : $"std::array<uint64_t, {total}>";
            sb.AppendLine($"    {ty} m{i}_a_{{}};");
            if (!twoState) sb.AppendLine($"    {ty} m{i}_b_{{}};");
        }
        if (Memories.Count > 0)
            sb.AppendLine($"    velosim_simd::{(twoState ? "SimdMemLog2" : "SimdMemLog4")} mem_log_{{}};");
        sb.AppendLine("};");
        return sb.ToString();
    }

    private void EmitRcSimdEval(StringBuilder sb, SimdLang lang, JsonElement[] procs, int[] eventIds, int[] seqIds, bool combPureInternal)
    {
        string self = lang.SelfPrefix;
        string suf = lang.FieldSuffix;
        string ops = lang.Ops;
        int tmp = 0;

        sb.AppendLine(lang.IsRust ? "    #[inline(always)] pub fn eval(&mut self) {" : "    inline void eval() {");
        if (!lang.IsRust) sb.AppendLine("        using namespace velosim_simd;");
        if (combPureInternal)
            sb.AppendLine($"        {lang.If($"{self}comb_dirty{suf}")} {self}settle(); {self}comb_dirty{suf} = false; }}");
        else
            sb.AppendLine($"        {self}settle();");

        if (CombinationalOnly)
        {
            sb.AppendLine("    }");
            return;
        }

        for (int p = 0; p < procs.Length; ++p)
        {
            string acc = "";
            foreach (var tr in procs[p].GetProperty("events").EnumerateArray())
            {
                int id = SignalId(tr.GetProperty("signal").GetString()!);
                bool pos = tr.GetProperty("edge").GetString() == "posedge";
                string term = $"{ops}::edge({lang.Prev(id)}, {lang.Sig(id)}, {(pos ? "true" : "false")})";
                acc = acc.Length == 0 ? term : $"Lane::bor({acc}, {term})";
            }
            sb.AppendLine($"        {lang.LetConst} _ev{p} = {acc};");
        }
        string anyEv = "_ev0";
        for (int p = 1; p < procs.Length; ++p) anyEv = $"Lane::bor({anyEv}, _ev{p})";

        sb.AppendLine($"        {lang.If($"Lane::any({anyEv})")}");
        foreach (int id in seqIds)
            sb.AppendLine($"            {lang.LetMut} _next{id} = {lang.Sig(id)};");
        if (Memories.Count > 0)
            sb.AppendLine($"            {self}mem_log{suf}.clear();");
        for (int p = 0; p < procs.Length; ++p)
        {
            sb.AppendLine($"            {lang.If($"Lane::any(_ev{p})")}");
            EmitRcSimdStatement(sb, procs[p].GetProperty("body"), "                ", $"_ev{p}", lang, ref tmp);
            sb.AppendLine("            }");
        }
        foreach (int id in seqIds)
            sb.AppendLine($"            {lang.Sig(id)} = _next{id};");
        if (Memories.Count > 0)
        {
            if (lang.IsRust)
            {
                sb.AppendLine("            for i in 0..self.mem_log.len() {");
                sb.AppendLine("                let mid = self.mem_log.mem_at(i); let mk = self.mem_log.mask_at(i); let ix = self.mem_log.idx_at(i); let vl = self.mem_log.val_at(i);");
                sb.AppendLine("                match mid {");
                for (int i = 0; i < Memories.Count; ++i)
                {
                    int d = Memories[i].Depth;
                    if (lang.TwoState)
                        sb.AppendLine($"                    {i} => for l in 0..LANES {{ if mk.v[l] != 0 {{ self.m{i}_a[l * {d} + ix.v[l] as usize] = vl.v[l]; }} }},");
                    else
                        sb.AppendLine($"                    {i} => for l in 0..LANES {{ if mk.v[l] != 0 {{ let p = l * {d} + ix.v[l] as usize; self.m{i}_a[p] = vl.a.v[l]; self.m{i}_b[p] = vl.b.v[l]; }} }},");
                }
                sb.AppendLine("                    _ => {}");
                sb.AppendLine("                }");
                sb.AppendLine("            }");
            }
            else
            {
                sb.AppendLine("            for (size_t i = 0; i < mem_log_.size(); ++i) {");
                sb.AppendLine("                const auto& e = mem_log_.at(i);");
                sb.AppendLine("                switch (e.mem) {");
                for (int i = 0; i < Memories.Count; ++i)
                {
                    int d = Memories[i].Depth;
                    if (lang.TwoState)
                        sb.AppendLine($"                    case {i}: for (int l = 0; l < kLanes; ++l) {{ if (e.mask.get(l)) m{i}_a_[static_cast<size_t>(l) * {d} + static_cast<size_t>(e.idx.get(l))] = e.val.get(l); }} break;");
                    else
                        sb.AppendLine($"                    case {i}: for (int l = 0; l < kLanes; ++l) {{ if (e.mask.get(l)) {{ size_t p = static_cast<size_t>(l) * {d} + static_cast<size_t>(e.idx.get(l)); m{i}_a_[p] = e.val.a.get(l); m{i}_b_[p] = e.val.b.get(l); }} }} break;");
                }
                sb.AppendLine("                    default: break;");
                sb.AppendLine("                }");
                sb.AppendLine("            }");
            }
        }
        sb.AppendLine($"            {self}settle();");
        sb.AppendLine("        }");
        foreach (int id in eventIds)
            sb.AppendLine($"        {lang.Prev(id)} = {lang.Sig(id)};");
        sb.AppendLine("    }");
    }

    // =========================================================================
    // Rust Lockstep SIMD Runtime (src/simd_runtime.rs, #![forbid(unsafe_code)])
    // =========================================================================

    public static string EmitRustSimdRuntime(int lanes)
    {
        ValidateSimdLanes(lanes);
        int align = lanes == 8 ? 64 : 32;
        return $$"""
#![forbid(unsafe_code)]
#![allow(dead_code, clippy::all)]

pub const LANES: usize = {{lanes}};

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct W4 {
    pub a: u64,
    pub b: u64,
}

impl W4 {
    #[inline(always)] pub const fn zero() -> Self { Self { a: 0, b: 0 } }
    #[inline(always)] pub const fn lit(v: u64) -> Self { Self { a: v, b: 0 } }
    #[inline(always)] pub const fn new(a: u64, b: u64) -> Self { Self { a, b } }
    #[inline(always)] pub const fn unknown(m: u64) -> Self { Self { a: m, b: m } }
}

#[repr(align({{align}}))]
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Lane {
    pub v: [u64; LANES],
}

impl Default for Lane {
    #[inline(always)] fn default() -> Self { Self::zero() }
}

impl Lane {
    #[inline(always)] pub const fn zero() -> Self { Self { v: [0u64; LANES] } }
    #[inline(always)] pub const fn all() -> Self { Self { v: [u64::MAX; LANES] } }
    #[inline(always)] pub const fn splat(x: u64) -> Self { Self { v: [x; LANES] } }
    #[inline(always)] pub fn band(a: Self, b: Self) -> Self {
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = a.v[i] & b.v[i]; }
        Self { v: r }
    }
    #[inline(always)] pub fn bor(a: Self, b: Self) -> Self {
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = a.v[i] | b.v[i]; }
        Self { v: r }
    }
    #[inline(always)] pub fn bnot(a: Self) -> Self {
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = !a.v[i]; }
        Self { v: r }
    }
    #[inline(always)] pub fn any(a: Self) -> bool {
        let mut acc = 0u64;
        for i in 0..LANES { acc |= a.v[i]; }
        acc != 0
    }
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct W4xN {
    pub a: Lane,
    pub b: Lane,
}

impl W4xN {
    #[inline(always)] pub const fn zero() -> Self { Self { a: Lane::zero(), b: Lane::zero() } }
    #[inline(always)] pub const fn lit(v: u64) -> Self { Self { a: Lane::splat(v), b: Lane::zero() } }
    #[inline(always)] pub const fn splat(a: u64, b: u64) -> Self { Self { a: Lane::splat(a), b: Lane::splat(b) } }
}

#[inline(always)] fn mask_w(w: i32) -> u64 { if w <= 0 { 0 } else if w >= 64 { u64::MAX } else { (1u64 << w) - 1 } }
#[inline(always)] fn sext_u64(v: u64, w: i32) -> i64 { if w <= 0 { 0 } else if w >= 64 { v as i64 } else { ((v << (64 - w)) as i64) >> (64 - w) } }

pub mod w2s {
    use super::{Lane, LANES, mask_w, sext_u64};

    #[inline(always)] pub fn mask(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = a.v[i] & m; } Lane { v: r } }
    #[inline(always)] pub fn sel(m: Lane, t: Lane, f: Lane) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (t.v[i] & m.v[i]) | (f.v[i] & !m.v[i]); } Lane { v: r } }
    #[inline(always)] pub fn yes_mask(a: Lane) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if a.v[i] != 0 { u64::MAX } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn edge(prev: Lane, cur: Lane, posedge: bool) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let hit = if posedge { (prev.v[i] & 1) == 0 && (cur.v[i] & 1) != 0 } else { (prev.v[i] & 1) != 0 && (cur.v[i] & 1) == 0 };
            r[i] = if hit { u64::MAX } else { 0 };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn diverged_mask(a: Lane, golden: usize) -> u32 {
        let g = a.v[golden];
        let mut m = 0u32;
        for i in 0..LANES { if a.v[i] != g { m |= 1u32 << i; } }
        m
    }
    #[inline(always)] pub fn sresize(a: Lane, from_w: i32, from_m: u64, to_m: u64) -> Lane {
        let mut r = [0u64; LANES];
        let sign = if from_w > 0 && from_w < 64 { 1u64 << (from_w - 1) } else { 0 };
        let fill = to_m & !from_m;
        for i in 0..LANES {
            let v = a.v[i] & from_m;
            r[i] = if sign != 0 && (v & sign) != 0 { (v | fill) & to_m } else { v & to_m };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn bit_not(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (!a.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn neg(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = a.v[i].wrapping_neg() & m; } Lane { v: r } }
    #[inline(always)] pub fn lnot(a: Lane) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if a.v[i] == 0 { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn bit_and(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (a.v[i] & b.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn bit_or(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (a.v[i] | b.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn bit_xor(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (a.v[i] ^ b.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn bit_xnor(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (!(a.v[i] ^ b.v[i])) & m; } Lane { v: r } }
    #[inline(always)] pub fn land(a: Lane, b: Lane) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if a.v[i] != 0 && b.v[i] != 0 { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn lor(a: Lane, b: Lane) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if a.v[i] != 0 || b.v[i] != 0 { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn add(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = a.v[i].wrapping_add(b.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn sub(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = a.v[i].wrapping_sub(b.v[i]) & m; } Lane { v: r } }
    #[inline(always)] pub fn product(a: Lane, b: Lane, m: u64, op: i32) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let x = a.v[i] & m; let y = b.v[i] & m;
            r[i] = match op { 0 => x.wrapping_mul(y) & m, 1 => if y == 0 { 0 } else { (x / y) & m }, _ => if y == 0 { 0 } else { (x % y) & m } };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn sproduct(a: Lane, b: Lane, w: i32, op: i32) -> Lane {
        let m = mask_w(w);
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let x = sext_u64(a.v[i], w); let y = sext_u64(b.v[i], w);
            r[i] = match op { 0 => (x.wrapping_mul(y) as u64) & m, 1 => if y == 0 { 0 } else { (x.wrapping_div(y) as u64) & m }, _ => if y == 0 { 0 } else { (x.wrapping_rem(y) as u64) & m } };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn shl_c(a: Lane, k: i32, m: u64) -> Lane {
        let mut r = [0u64; LANES];
        if k < 64 { for i in 0..LANES { r[i] = (a.v[i] << k) & m; } }
        Lane { v: r }
    }
    #[inline(always)] pub fn shr_c(a: Lane, k: i32, m: u64) -> Lane {
        let mut r = [0u64; LANES];
        if k < 64 { for i in 0..LANES { r[i] = ((a.v[i] & m) >> k) & m; } }
        Lane { v: r }
    }
    #[inline(always)] pub fn shl(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if b.v[i] >= 64 { 0 } else { (a.v[i] << b.v[i]) & m }; } Lane { v: r } }
    #[inline(always)] pub fn shr(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if b.v[i] >= 64 { 0 } else { ((a.v[i] & m) >> b.v[i]) & m }; } Lane { v: r } }
    #[inline(always)] pub fn ashr(a: Lane, b: Lane, w: i32, m: u64) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let s = sext_u64(a.v[i], w);
            let k = if b.v[i] >= 63 { 63 } else { b.v[i] as u32 };
            r[i] = ((s >> k) as u64) & m;
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn eq(a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if (a.v[i] & m) == (b.v[i] & m) { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn case_eq(a: Lane, b: Lane, m: u64) -> Lane { eq(a, b, m) }
    #[inline(always)] pub fn casez_eq(a: Lane, b: Lane, m: u64) -> Lane { eq(a, b, m) }
    #[inline(always)] pub fn casex_eq(a: Lane, b: Lane, m: u64) -> Lane { eq(a, b, m) }
    #[inline(always)] pub fn wild_eq(a: Lane, b: Lane, m: u64) -> Lane { eq(a, b, m) }
    #[inline(always)] pub fn cmp(a: Lane, b: Lane, op: i32) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let hit = match op { 0 => a.v[i] < b.v[i], 1 => a.v[i] <= b.v[i], 2 => a.v[i] > b.v[i], _ => a.v[i] >= b.v[i] };
            r[i] = if hit { 1 } else { 0 };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn scmp(a: Lane, b: Lane, w: i32, op: i32) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let x = sext_u64(a.v[i], w); let y = sext_u64(b.v[i], w);
            let hit = match op { 0 => x < y, 1 => x <= y, 2 => x > y, _ => x >= y };
            r[i] = if hit { 1 } else { 0 };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn cond(c: Lane, a: Lane, b: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (if c.v[i] != 0 { a.v[i] } else { b.v[i] }) & m; } Lane { v: r } }
    #[inline(always)] pub fn concat(a: Lane, b: Lane, bw: i32, bm: u64) -> Lane {
        let mut r = [0u64; LANES];
        if bw >= 64 { for i in 0..LANES { r[i] = b.v[i] & bm; } }
        else { for i in 0..LANES { r[i] = (a.v[i] << bw) | (b.v[i] & bm); } }
        Lane { v: r }
    }
    #[inline(always)] pub fn sel_part_fast(a: Lane, right: i32, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (a.v[i] >> right) & m; } Lane { v: r } }
    #[inline(always)] pub fn sel_part(a: Lane, aw: i32, left: i32, right: i32) -> Lane {
        if right >= aw { return Lane::zero(); }
        let n = left - right + 1;
        let am = mask_w((aw - right).min(n));
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = (a.v[i] >> right) & am; }
        Lane { v: r }
    }
    #[inline(always)] pub fn sel_bit(a: Lane, aw: i32, idx: Lane) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = if idx.v[i] < aw as u64 { (a.v[i] >> idx.v[i]) & 1 } else { 0 }; }
        Lane { v: r }
    }
    #[inline(always)] pub fn sel_idx(a: Lane, aw: i32, b: Lane, width: i32, desc: bool) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let lo = if desc { b.v[i] as i64 - (width - 1) as i64 } else { b.v[i] as i64 };
            let src_lo = lo.max(0);
            let src_hi = (lo + width as i64).min(aw as i64);
            if src_lo < src_hi {
                let count = (src_hi - src_lo) as i32;
                let dst_lo = (src_lo - lo) as u32;
                r[i] = ((a.v[i] >> src_lo as u32) & mask_w(count)) << dst_lo;
            }
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn dep_idx(before: Lane, bw: i32, b: Lane, width: i32, desc: bool, val: Lane) -> Lane {
        let wm = mask_w(width);
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let mut cur = before.v[i];
            let lo = if desc { b.v[i] as i64 - (width - 1) as i64 } else { b.v[i] as i64 };
            let dst_lo = lo.max(0);
            let dst_hi = (lo + width as i64).min(bw as i64);
            if dst_lo < dst_hi {
                let count = (dst_hi - dst_lo) as i32;
                let src_lo = (dst_lo - lo) as u32;
                let d_lo = dst_lo as u32;
                let cm = mask_w(count);
                let dm = cm << d_lo;
                cur = (cur & !dm) | ((((val.v[i] & wm) >> src_lo) & cm) << d_lo);
            }
            r[i] = cur;
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn mem_idx(idx: Lane, lower: i32) -> Lane {
        let lo = lower as u64;
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = if idx.v[i] < lo { u64::MAX } else { idx.v[i] - lo }; }
        Lane { v: r }
    }
    #[inline(always)] pub fn red(a: Lane, m: u64, op: i32) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let v = a.v[i] & m;
            r[i] = match op {
                0 => if v == m { 1 } else { 0 },
                1 => if v == m { 0 } else { 1 },
                2 => if v != 0 { 1 } else { 0 },
                3 => if v != 0 { 0 } else { 1 },
                4 => (v.count_ones() & 1) as u64,
                _ => ((v.count_ones() & 1) ^ 1) as u64,
            };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn countones(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = (a.v[i] & m).count_ones() as u64; } Lane { v: r } }
    #[inline(always)] pub fn onehot(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if (a.v[i] & m).count_ones() == 1 { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn onehot0(a: Lane, m: u64) -> Lane { let mut r = [0u64; LANES]; for i in 0..LANES { r[i] = if (a.v[i] & m).count_ones() <= 1 { 1 } else { 0 }; } Lane { v: r } }
    #[inline(always)] pub fn clog2(a: Lane, m: u64) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES { let x = a.v[i] & m; r[i] = if x <= 1 { 0 } else { (64 - (x - 1).leading_zeros()) as u64 }; }
        Lane { v: r }
    }
}

pub mod w4s {
    use super::{Lane, W4xN, LANES, mask_w, sext_u64, w2s};

    #[inline(always)] pub fn resize(a: W4xN, m: u64) -> W4xN { W4xN { a: w2s::mask(a.a, m), b: w2s::mask(a.b, m) } }
    #[inline(always)] pub fn two_state(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = (a.a.v[i] & !a.b.v[i]) & m; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn sel(m: Lane, t: W4xN, f: W4xN) -> W4xN { W4xN { a: w2s::sel(m, t.a, f.a), b: w2s::sel(m, t.b, f.b) } }
    #[inline(always)] pub fn yes_mask(a: W4xN) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES { r[i] = if (a.a.v[i] & !a.b.v[i]) != 0 { u64::MAX } else { 0 }; }
        Lane { v: r }
    }
    #[inline(always)] pub fn edge(prev: W4xN, cur: W4xN, posedge: bool) -> Lane {
        let mut r = [0u64; LANES];
        for i in 0..LANES {
            let p0 = ((prev.a.v[i] | prev.b.v[i]) & 1) == 0;
            let p1 = ((prev.a.v[i] & !prev.b.v[i]) & 1) != 0;
            let c0 = ((cur.a.v[i] | cur.b.v[i]) & 1) == 0;
            let c1 = ((cur.a.v[i] & !cur.b.v[i]) & 1) != 0;
            let hit = if posedge { (p0 && !c0) || (!p1 && c1) } else { (p1 && !c1) || (!p0 && c0) };
            r[i] = if hit { u64::MAX } else { 0 };
        }
        Lane { v: r }
    }
    #[inline(always)] pub fn diverged_mask(a: W4xN, golden: usize) -> u32 {
        let ga = a.a.v[golden]; let gb = a.b.v[golden];
        let mut m = 0u32;
        for i in 0..LANES { if a.a.v[i] != ga || a.b.v[i] != gb { m |= 1u32 << i; } }
        m
    }
    #[inline(always)] pub fn sresize(a: W4xN, from_w: i32, from_m: u64, to_m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        let sign = if from_w > 0 && from_w < 64 { 1u64 << (from_w - 1) } else { 0 };
        let fill = to_m & !from_m;
        for i in 0..LANES {
            let va = a.a.v[i] & from_m; let vb = a.b.v[i] & from_m;
            ra[i] = if sign != 0 && (va & sign) != 0 { (va | fill) & to_m } else { va & to_m };
            rb[i] = if sign != 0 && (vb & sign) != 0 { (vb | fill) & to_m } else { vb & to_m };
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn bit_not(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES { let u = a.b.v[i] & m; ra[i] = ((!a.a.v[i]) | u) & m; rb[i] = u; }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn neg(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let unk = if (a.b.v[i] & m) != 0 { m } else { 0 };
            ra[i] = (a.a.v[i].wrapping_neg() & m) | unk;
            rb[i] = unk;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn lnot(a: W4xN) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let is1 = ((a.a.v[i] & !a.b.v[i]) != 0) as u64;
            let not1 = is1 ^ 1;
            ra[i] = not1;
            rb[i] = ((a.b.v[i] != 0) as u64) & not1;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn bit_and(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let u = (a.a.v[i] | a.b.v[i]) & (b.a.v[i] | b.b.v[i]) & (a.b.v[i] | b.b.v[i]) & m;
            ra[i] = ((a.a.v[i] & b.a.v[i]) | u) & m;
            rb[i] = u;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn bit_or(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let one = (a.a.v[i] & !a.b.v[i]) | (b.a.v[i] & !b.b.v[i]);
            let ab = a.b.v[i] | b.b.v[i];
            ra[i] = (one | ab) & m;
            rb[i] = (ab & !one) & m;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn bit_xor(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES { let u = (a.b.v[i] | b.b.v[i]) & m; ra[i] = ((a.a.v[i] ^ b.a.v[i]) | u) & m; rb[i] = u; }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn bit_xnor(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES { let u = (a.b.v[i] | b.b.v[i]) & m; ra[i] = ((!(a.a.v[i] ^ b.a.v[i])) | u) & m; rb[i] = u; }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn land(a: W4xN, b: W4xN) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let a1 = ((a.a.v[i] & !a.b.v[i]) != 0) as u64;
            let b1 = ((b.a.v[i] & !b.b.v[i]) != 0) as u64;
            let a0 = ((a.a.v[i] | a.b.v[i]) == 0) as u64;
            let b0 = ((b.a.v[i] | b.b.v[i]) == 0) as u64;
            let is0 = a0 | b0;
            let is1 = a1 & b1;
            ra[i] = is0 ^ 1;
            rb[i] = (is0 | is1) ^ 1;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn lor(a: W4xN, b: W4xN) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let a1 = ((a.a.v[i] & !a.b.v[i]) != 0) as u64;
            let b1 = ((b.a.v[i] & !b.b.v[i]) != 0) as u64;
            let a0 = ((a.a.v[i] | a.b.v[i]) == 0) as u64;
            let b0 = ((b.a.v[i] | b.b.v[i]) == 0) as u64;
            let is1 = a1 | b1;
            let is0 = a0 & b0;
            ra[i] = is0 ^ 1;
            rb[i] = (is0 | is1) ^ 1;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn add(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let unk = if ((a.b.v[i] | b.b.v[i]) & m) != 0 { m } else { 0 };
            ra[i] = (a.a.v[i].wrapping_add(b.a.v[i]) & m) | unk;
            rb[i] = unk;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn sub(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let unk = if ((a.b.v[i] | b.b.v[i]) & m) != 0 { m } else { 0 };
            ra[i] = (a.a.v[i].wrapping_sub(b.a.v[i]) & m) | unk;
            rb[i] = unk;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn product(a: W4xN, b: W4xN, m: u64, op: i32) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        if op == 0 {
            for i in 0..LANES {
                let unk = if ((a.b.v[i] | b.b.v[i]) & m) != 0 { m } else { 0 };
                ra[i] = (a.a.v[i].wrapping_mul(b.a.v[i]) & m) | unk;
                rb[i] = unk;
            }
            return W4xN { a: Lane { v: ra }, b: Lane { v: rb } };
        }
        for i in 0..LANES {
            let x = a.a.v[i] & m; let y = b.a.v[i] & m;
            if ((a.b.v[i] | b.b.v[i]) & m) != 0 || y == 0 { ra[i] = m; rb[i] = m; }
            else { ra[i] = (if op == 1 { x / y } else { x % y }) & m; rb[i] = 0; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn sproduct(a: W4xN, b: W4xN, w: i32, op: i32) -> W4xN {
        let m = mask_w(w);
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        if op == 0 {
            for i in 0..LANES {
                let unk = if ((a.b.v[i] | b.b.v[i]) & m) != 0 { m } else { 0 };
                ra[i] = (a.a.v[i].wrapping_mul(b.a.v[i]) & m) | unk;
                rb[i] = unk;
            }
            return W4xN { a: Lane { v: ra }, b: Lane { v: rb } };
        }
        for i in 0..LANES {
            let x = sext_u64(a.a.v[i], w); let y = sext_u64(b.a.v[i], w);
            if ((a.b.v[i] | b.b.v[i]) & m) != 0 || y == 0 { ra[i] = m; rb[i] = m; }
            else { ra[i] = (if op == 1 { x.wrapping_div(y) } else { x.wrapping_rem(y) } as u64) & m; rb[i] = 0; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn shl_c(a: W4xN, k: i32, m: u64) -> W4xN { W4xN { a: w2s::shl_c(a.a, k, m), b: w2s::shl_c(a.b, k, m) } }
    #[inline(always)] pub fn shr_c(a: W4xN, k: i32, m: u64) -> W4xN { W4xN { a: w2s::shr_c(a.a, k, m), b: w2s::shr_c(a.b, k, m) } }
    #[inline(always)] pub fn shl(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if b.b.v[i] != 0 { ra[i] = m; rb[i] = m; }
            else if b.a.v[i] >= 64 { ra[i] = 0; rb[i] = 0; }
            else { ra[i] = (a.a.v[i] << b.a.v[i]) & m; rb[i] = (a.b.v[i] << b.a.v[i]) & m; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn shr(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if b.b.v[i] != 0 { ra[i] = m; rb[i] = m; }
            else if b.a.v[i] >= 64 { ra[i] = 0; rb[i] = 0; }
            else { ra[i] = ((a.a.v[i] & m) >> b.a.v[i]) & m; rb[i] = ((a.b.v[i] & m) >> b.a.v[i]) & m; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn ashr(a: W4xN, b: W4xN, w: i32, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if b.b.v[i] != 0 { ra[i] = m; rb[i] = m; }
            else {
                let k = if b.a.v[i] >= 63 { 63 } else { b.a.v[i] as u32 };
                ra[i] = ((sext_u64(a.a.v[i], w) >> k) as u64) & m;
                rb[i] = ((sext_u64(a.b.v[i], w) >> k) as u64) & m;
            }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn eq(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let u = (a.b.v[i] | b.b.v[i]) & m;
            let neq = ((((a.a.v[i] ^ b.a.v[i]) & !u) & m) != 0) as u64;
            let eq_or_u = neq ^ 1;
            ra[i] = eq_or_u;
            rb[i] = ((u != 0) as u64) & eq_or_u;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn case_eq(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = if ((a.a.v[i] ^ b.a.v[i]) & m) == 0 && ((a.b.v[i] ^ b.b.v[i]) & m) == 0 { 1 } else { 0 }; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn casez_eq(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES {
            let dc = (((!a.a.v[i]) & a.b.v[i]) | ((!b.a.v[i]) & b.b.v[i])) & m;
            let cm = m & !dc;
            ra[i] = if ((a.a.v[i] ^ b.a.v[i]) & cm) == 0 && ((a.b.v[i] ^ b.b.v[i]) & cm) == 0 { 1 } else { 0 };
        }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn casex_eq(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES {
            let cm = m & !(a.b.v[i] | b.b.v[i]);
            ra[i] = if ((a.a.v[i] ^ b.a.v[i]) & cm) == 0 { 1 } else { 0 };
        }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn wild_eq(a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let care = m & !b.b.v[i];
            let au = a.b.v[i] & care;
            let neq = ((((a.a.v[i] ^ b.a.v[i]) & care) & !au) != 0) as u64;
            let eq_or_u = neq ^ 1;
            ra[i] = eq_or_u;
            rb[i] = ((au != 0) as u64) & eq_or_u;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn cmp(a: W4xN, b: W4xN, op: i32) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let unk = ((a.b.v[i] | b.b.v[i]) != 0) as u64;
            let hit = (match op { 0 => a.a.v[i] < b.a.v[i], 1 => a.a.v[i] <= b.a.v[i], 2 => a.a.v[i] > b.a.v[i], _ => a.a.v[i] >= b.a.v[i] }) as u64;
            ra[i] = hit | unk;
            rb[i] = unk;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn scmp(a: W4xN, b: W4xN, w: i32, op: i32) -> W4xN {
        let m = mask_w(w);
        let flip = if w > 0 { 1u64 << (w - 1) } else { 0 };
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let unk = ((a.b.v[i] | b.b.v[i]) != 0) as u64;
            let x = (a.a.v[i] & m) ^ flip;
            let y = (b.a.v[i] & m) ^ flip;
            let hit = (match op { 0 => x < y, 1 => x <= y, 2 => x > y, _ => x >= y }) as u64;
            ra[i] = hit | unk;
            rb[i] = unk;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn cond(c: W4xN, a: W4xN, b: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let is1 = if (c.a.v[i] & !c.b.v[i]) != 0 { u64::MAX } else { 0 };
            let is0 = if (c.a.v[i] | c.b.v[i]) == 0 { u64::MAX } else { 0 };
            let is_u = !(is1 | is0);
            let aa = a.a.v[i] & m; let ab = a.b.v[i] & m;
            let ba = b.a.v[i] & m; let bb = b.b.v[i] & m;
            let diff = ((aa ^ ba) | (ab ^ bb)) & m;
            ra[i] = (is1 & aa) | (is0 & ba) | (is_u & (aa | diff));
            rb[i] = (is1 & ab) | (is0 & bb) | (is_u & (ab | diff));
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn concat(a: W4xN, b: W4xN, bw: i32, bm: u64) -> W4xN { W4xN { a: w2s::concat(a.a, b.a, bw, bm), b: w2s::concat(a.b, b.b, bw, bm) } }
    #[inline(always)] pub fn sel_part_fast(a: W4xN, right: i32, m: u64) -> W4xN { W4xN { a: w2s::sel_part_fast(a.a, right, m), b: w2s::sel_part_fast(a.b, right, m) } }
    #[inline(always)] pub fn sel_part(a: W4xN, aw: i32, left: i32, right: i32) -> W4xN {
        let n = left - right + 1; let m = mask_w(n);
        if right >= aw { return W4xN::splat(m, m); }
        let am = mask_w((aw - right).min(n)); let oob = m & !am;
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES { ra[i] = ((a.a.v[i] >> right) & am) | oob; rb[i] = ((a.b.v[i] >> right) & am) | oob; }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn sel_bit(a: W4xN, aw: i32, idx: W4xN) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if idx.b.v[i] != 0 || idx.a.v[i] >= aw as u64 { ra[i] = 1; rb[i] = 1; }
            else { ra[i] = (a.a.v[i] >> idx.a.v[i]) & 1; rb[i] = (a.b.v[i] >> idx.a.v[i]) & 1; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn sel_idx(a: W4xN, aw: i32, b: W4xN, width: i32, desc: bool) -> W4xN {
        let wm = mask_w(width);
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if b.b.v[i] != 0 { ra[i] = wm; rb[i] = wm; continue; }
            let lo = if desc { b.a.v[i] as i64 - (width - 1) as i64 } else { b.a.v[i] as i64 };
            let src_lo = lo.max(0); let src_hi = (lo + width as i64).min(aw as i64);
            if src_lo >= src_hi { ra[i] = wm; rb[i] = wm; continue; }
            let count = (src_hi - src_lo) as i32; let dst_lo = (src_lo - lo) as u32; let s_lo = src_lo as u32;
            let cm = mask_w(count); let oob = wm & !(cm << dst_lo);
            ra[i] = (((a.a.v[i] >> s_lo) & cm) << dst_lo) | oob;
            rb[i] = (((a.b.v[i] >> s_lo) & cm) << dst_lo) | oob;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn dep_idx(before: W4xN, bw: i32, b: W4xN, width: i32, desc: bool, val: W4xN) -> W4xN {
        let wm = mask_w(width);
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            ra[i] = before.a.v[i]; rb[i] = before.b.v[i];
            if b.b.v[i] != 0 { continue; }
            let lo = if desc { b.a.v[i] as i64 - (width - 1) as i64 } else { b.a.v[i] as i64 };
            let dst_lo = lo.max(0); let dst_hi = (lo + width as i64).min(bw as i64);
            if dst_lo >= dst_hi { continue; }
            let count = (dst_hi - dst_lo) as i32; let src_lo = (dst_lo - lo) as u32; let d_lo = dst_lo as u32;
            let cm = mask_w(count); let dm = cm << d_lo;
            ra[i] = (ra[i] & !dm) | ((((val.a.v[i] & wm) >> src_lo) & cm) << d_lo);
            rb[i] = (rb[i] & !dm) | ((((val.b.v[i] & wm) >> src_lo) & cm) << d_lo);
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn mem_idx(idx: W4xN, lower: i32) -> W4xN {
        let lo = lower as u64;
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            if idx.b.v[i] != 0 || idx.a.v[i] < lo { ra[i] = 1; rb[i] = 1; } else { ra[i] = idx.a.v[i] - lo; rb[i] = 0; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn red(a: W4xN, m: u64, op: i32) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let u = a.b.v[i] & m; let v = a.a.v[i] & !u & m;
            if op == 0 || op == 1 {
                if (!(v | u) & m) != 0 { ra[i] = if op == 1 { 1 } else { 0 }; rb[i] = 0; }
                else if u != 0 { ra[i] = 1; rb[i] = 1; }
                else { ra[i] = if op == 0 { 1 } else { 0 }; rb[i] = 0; }
            } else if op == 2 || op == 3 {
                if v != 0 { ra[i] = if op == 2 { 1 } else { 0 }; rb[i] = 0; }
                else if u != 0 { ra[i] = 1; rb[i] = 1; }
                else { ra[i] = if op == 3 { 1 } else { 0 }; rb[i] = 0; }
            } else if u != 0 { ra[i] = 1; rb[i] = 1; }
            else { ra[i] = (((v.count_ones() & 1) != 0) ^ (op == 5)) as u64; rb[i] = 0; }
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn countones(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = (a.a.v[i] & !a.b.v[i] & m).count_ones() as u64; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn onehot(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = if (a.a.v[i] & !a.b.v[i] & m).count_ones() == 1 { 1 } else { 0 }; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn onehot0(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = if (a.a.v[i] & !a.b.v[i] & m).count_ones() <= 1 { 1 } else { 0 }; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn isunknown(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES { ra[i] = if (a.b.v[i] & m) != 0 { 1 } else { 0 }; }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn clog2(a: W4xN, m: u64) -> W4xN {
        let mut ra = [0u64; LANES];
        for i in 0..LANES {
            if (a.b.v[i] & m) != 0 { ra[i] = 0; }
            else { let x = a.a.v[i] & m; ra[i] = if x <= 1 { 0 } else { (64 - (x - 1).leading_zeros()) as u64 }; }
        }
        W4xN { a: Lane { v: ra }, b: Lane::zero() }
    }
    #[inline(always)] pub fn resolve_pair(a: W4xN, b: W4xN, nk: i32, m: u64) -> W4xN {
        let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
        for i in 0..LANES {
            let va = a.a.v[i] & !a.b.v[i] & m; let za = !a.a.v[i] & a.b.v[i] & m; let a0 = !a.a.v[i] & !a.b.v[i] & m;
            let vb = b.a.v[i] & !b.b.v[i] & m; let zb = !b.a.v[i] & b.b.v[i] & m; let b0 = !b.a.v[i] & !b.b.v[i] & m;
            let z_out = za & zb;
            let (v_out, o0) = if nk == 1 {
                let o0 = (a0 | b0) & m; ((!o0) & ((va & (vb | zb)) | (za & vb)) & m, o0)
            } else if nk == 2 {
                let v_out = (va | vb) & m; (v_out, (!v_out) & ((a0 & (b0 | zb)) | (za & b0)) & m)
            } else {
                (((va & (vb | zb)) | (za & vb)) & m, ((a0 & (b0 | zb)) | (za & b0)) & m)
            };
            let x_out = !(z_out | v_out | o0) & m;
            ra[i] = (v_out | x_out) & m; rb[i] = (x_out | z_out) & m;
        }
        W4xN { a: Lane { v: ra }, b: Lane { v: rb } }
    }
    #[inline(always)] pub fn resolve_finalize(acc: W4xN, nk: i32, m: u64) -> W4xN {
        if nk == 3 {
            let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
            for i in 0..LANES { ra[i] = acc.a.v[i] & m; rb[i] = (acc.a.v[i] & acc.b.v[i]) & m; }
            return W4xN { a: Lane { v: ra }, b: Lane { v: rb } };
        }
        if nk == 4 {
            let mut ra = [0u64; LANES]; let mut rb = [0u64; LANES];
            for i in 0..LANES { ra[i] = (acc.a.v[i] | acc.b.v[i]) & m; rb[i] = (acc.a.v[i] & acc.b.v[i]) & m; }
            return W4xN { a: Lane { v: ra }, b: Lane { v: rb } };
        }
        acc
    }
}

pub struct SimdMemLog2 { entries: Vec<(usize, Lane, Lane, Lane)> }
impl SimdMemLog2 {
    pub fn new() -> Self { Self { entries: Vec::with_capacity(8) } }
    #[inline(always)] pub fn len(&self) -> usize { self.entries.len() }
    #[inline(always)] pub fn mem_at(&self, i: usize) -> usize { self.entries[i].0 }
    #[inline(always)] pub fn mask_at(&self, i: usize) -> Lane { self.entries[i].1 }
    #[inline(always)] pub fn idx_at(&self, i: usize) -> Lane { self.entries[i].2 }
    #[inline(always)] pub fn val_at(&self, i: usize) -> Lane { self.entries[i].3 }
    #[inline(always)] pub fn push(&mut self, mem_id: usize, depth: usize, active: Lane, idx: Lane, val: Lane) {
        let mut ok = [0u64; LANES];
        let mut any = 0u64;
        for i in 0..LANES {
            if active.v[i] != 0 && (idx.v[i] as usize) < depth { ok[i] = u64::MAX; any = 1; }
        }
        if any != 0 { self.entries.push((mem_id, Lane { v: ok }, idx, val)); }
    }
    #[inline(always)] pub fn clear(&mut self) { self.entries.clear(); }
}

pub struct SimdMemLog4 { entries: Vec<(usize, Lane, Lane, W4xN)> }
impl SimdMemLog4 {
    pub fn new() -> Self { Self { entries: Vec::with_capacity(8) } }
    #[inline(always)] pub fn len(&self) -> usize { self.entries.len() }
    #[inline(always)] pub fn mem_at(&self, i: usize) -> usize { self.entries[i].0 }
    #[inline(always)] pub fn mask_at(&self, i: usize) -> Lane { self.entries[i].1 }
    #[inline(always)] pub fn idx_at(&self, i: usize) -> Lane { self.entries[i].2 }
    #[inline(always)] pub fn val_at(&self, i: usize) -> W4xN { self.entries[i].3 }
    #[inline(always)] pub fn push(&mut self, mem_id: usize, depth: usize, active: Lane, idx: W4xN, val: W4xN) {
        let mut ok = [0u64; LANES];
        let mut any = 0u64;
        for i in 0..LANES {
            if active.v[i] != 0 && idx.b.v[i] == 0 && (idx.a.v[i] as usize) < depth { ok[i] = u64::MAX; any = 1; }
        }
        if any != 0 { self.entries.push((mem_id, Lane { v: ok }, idx.a, val)); }
    }
    #[inline(always)] pub fn clear(&mut self) { self.entries.clear(); }
}
""";
    }

    // =========================================================================
    // C++26 std::simd Lockstep SIMD Runtime (simd_runtime.h)
    // =========================================================================

    public static string EmitCppSimdRuntimeHeader(int lanes)
    {
        ValidateSimdLanes(lanes);
        int align = lanes == 8 ? 64 : 32;
        return $$"""
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>
#include <version>

#if __has_include(<simd>) && defined(__cpp_lib_simd)
#include <simd>
#define VELOSIM_SIMD_USE_STD_SIMD 1
#define VELOSIM_SIMD_USE_EXP_SIMD 0
#elif __has_include(<experimental/simd>)
#include <experimental/simd>
#define VELOSIM_SIMD_USE_STD_SIMD 0
// libc++ ships this header without a usable implementation; only the feature macro says it is complete.
#if defined(__cpp_lib_experimental_parallel_simd)
#define VELOSIM_SIMD_USE_EXP_SIMD 1
#else
#define VELOSIM_SIMD_USE_EXP_SIMD 0
#endif
#else
#define VELOSIM_SIMD_USE_STD_SIMD 0
#define VELOSIM_SIMD_USE_EXP_SIMD 0
#endif

#if __has_include(<inplace_vector>) && defined(__cpp_lib_inplace_vector)
#include <inplace_vector>
#define VELOSIM_SIMD_HAS_INPLACE_VECTOR 1
#else
#define VELOSIM_SIMD_HAS_INPLACE_VECTOR 0
#endif

#if VELOSIM_SIMD_USE_EXP_SIMD
#define VELOSIM_SIMD_CONSTEXPR inline
#else
#define VELOSIM_SIMD_CONSTEXPR inline constexpr
#endif

#if defined(__cpp_lib_unreachable) && __cpp_lib_unreachable >= 202202L
#define VELOSIM_SIMD_UNREACHABLE() ::std::unreachable()
#elif defined(__GNUC__) || defined(__clang__)
#define VELOSIM_SIMD_UNREACHABLE() __builtin_unreachable()
#else
#define VELOSIM_SIMD_UNREACHABLE() ((void)0)
#endif

namespace velosim_simd {

inline constexpr int kLanes = {{lanes}};
inline constexpr size_t kAlign = {{align}};
inline constexpr long kCppStandard = __cplusplus;
#if VELOSIM_SIMD_USE_STD_SIMD
inline constexpr std::string_view kSimdBackend = "std::simd (C++26)";
#elif VELOSIM_SIMD_USE_EXP_SIMD
inline constexpr std::string_view kSimdBackend = "std::experimental::simd";
#else
inline constexpr std::string_view kSimdBackend = "scalar-array";
#endif

struct W4 {
    uint64_t a = 0;
    uint64_t b = 0;
    static constexpr W4 zero() noexcept { return {0ULL, 0ULL}; }
    static constexpr W4 lit(uint64_t v) noexcept { return {v, 0ULL}; }
    static constexpr W4 from_ab(uint64_t a_, uint64_t b_) noexcept { return {a_, b_}; }
    static constexpr W4 unknown(uint64_t m) noexcept { return {m, m}; }
    constexpr bool operator==(const W4& o) const noexcept = default;
};

#if VELOSIM_SIMD_USE_STD_SIMD
using Vec = std::simd::vec<uint64_t, kLanes>;
using Mask = std::simd::mask<uint64_t, kLanes>;
inline constexpr Vec vselect(const Mask& m, const Vec& t, const Vec& f) noexcept { return std::simd::select(m, t, f); }
inline constexpr Vec vmin(const Vec& a, const Vec& b) noexcept { return std::simd::min(a, b); }
inline constexpr bool mask_any(const Mask& m) noexcept { return std::simd::any_of(m); }
inline constexpr uint32_t mask_bits(const Mask& m) noexcept { return static_cast<uint32_t>(m.to_ullong()); }
#elif VELOSIM_SIMD_USE_EXP_SIMD
namespace stdx = std::experimental;
using Vec = stdx::simd<uint64_t, stdx::simd_abi::deduce_t<uint64_t, kLanes>>;
using Mask = typename Vec::mask_type;
inline Vec vselect(const Mask& m, const Vec& t, const Vec& f) noexcept {
    Vec r = f;
    stdx::where(m, r) = t;
    return r;
}
inline Vec vmin(const Vec& a, const Vec& b) noexcept { return stdx::min(a, b); }
inline bool mask_any(const Mask& m) noexcept { return stdx::any_of(m); }
inline uint32_t mask_bits(const Mask& m) noexcept {
    uint32_t bits = 0;
    for (int i = 0; i < kLanes; ++i) if (m[i]) bits |= (1U << i);
    return bits;
}
#endif

struct alignas(kAlign) Lane {
#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
    Vec vec{};
    VELOSIM_SIMD_CONSTEXPR Lane() noexcept : vec(0ULL) {}
    VELOSIM_SIMD_CONSTEXPR explicit Lane(Vec v_) noexcept : vec(v_) {}
    static VELOSIM_SIMD_CONSTEXPR Lane zero() noexcept { return Lane(Vec(0ULL)); }
    static VELOSIM_SIMD_CONSTEXPR Lane all() noexcept { return Lane(Vec(0xffffffffffffffffULL)); }
    static VELOSIM_SIMD_CONSTEXPR Lane splat(uint64_t x) noexcept { return Lane(Vec(x)); }
    template <class Gen>
    static VELOSIM_SIMD_CONSTEXPR Lane from_gen(Gen&& gen) noexcept {
        return Lane(Vec([&](auto idx) -> uint64_t { return gen(static_cast<int>(idx)); }));
    }
    static VELOSIM_SIMD_CONSTEXPR Lane load_aligned(const uint64_t* ptr) noexcept {
#if VELOSIM_SIMD_USE_STD_SIMD
        return Lane(std::simd::unchecked_load<Vec>(ptr, static_cast<std::ptrdiff_t>(kLanes), std::simd::flag_aligned));
#else
        return Lane(Vec(ptr, stdx::vector_aligned));
#endif
    }
    VELOSIM_SIMD_CONSTEXPR void store_aligned(uint64_t* ptr) const noexcept {
#if VELOSIM_SIMD_USE_STD_SIMD
        std::simd::unchecked_store(vec, ptr, static_cast<std::ptrdiff_t>(kLanes), std::simd::flag_aligned);
#else
        vec.copy_to(ptr, stdx::vector_aligned);
#endif
    }
    VELOSIM_SIMD_CONSTEXPR uint64_t get(int i) const noexcept { return vec[i]; }
    VELOSIM_SIMD_CONSTEXPR uint64_t operator[](int i) const noexcept { return vec[i]; }
    VELOSIM_SIMD_CONSTEXPR void set(int i, uint64_t x) noexcept {
#if VELOSIM_SIMD_USE_STD_SIMD
        vec = std::simd::select(std::simd::iota<Vec> == Vec(static_cast<uint64_t>(i)), Vec(x), vec);
#else
        vec[i] = x;
#endif
    }
    static VELOSIM_SIMD_CONSTEXPR Lane band(Lane a, Lane b) noexcept { return Lane(a.vec & b.vec); }
    static VELOSIM_SIMD_CONSTEXPR Lane bor(Lane a, Lane b) noexcept { return Lane(a.vec | b.vec); }
    static VELOSIM_SIMD_CONSTEXPR Lane bnot(Lane a) noexcept { return Lane(~a.vec); }
    static VELOSIM_SIMD_CONSTEXPR bool any(Lane a) noexcept { return mask_any(a.vec != Vec(0ULL)); }
#else
    std::array<uint64_t, kLanes> v{};
    constexpr Lane() noexcept = default;
    static constexpr Lane zero() noexcept { return Lane{}; }
    static constexpr Lane all() noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = 0xffffffffffffffffULL;
        return r;
    }
    static constexpr Lane splat(uint64_t x) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = x;
        return r;
    }
    template <class Gen>
    static constexpr Lane from_gen(Gen&& gen) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = gen(i);
        return r;
    }
    static constexpr Lane load_aligned(const uint64_t* ptr) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = ptr[i];
        return r;
    }
    constexpr void store_aligned(uint64_t* ptr) const noexcept {
        for (int i = 0; i < kLanes; ++i) ptr[i] = v[i];
    }
    constexpr uint64_t get(int i) const noexcept { return v[static_cast<size_t>(i)]; }
    constexpr uint64_t operator[](int i) const noexcept { return v[static_cast<size_t>(i)]; }
    constexpr void set(int i, uint64_t x) noexcept { v[static_cast<size_t>(i)] = x; }
    static constexpr Lane band(Lane a, Lane b) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = a.v[i] & b.v[i];
        return r;
    }
    static constexpr Lane bor(Lane a, Lane b) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = a.v[i] | b.v[i];
        return r;
    }
    static constexpr Lane bnot(Lane a) noexcept {
        Lane r{};
        for (int i = 0; i < kLanes; ++i) r.v[i] = ~a.v[i];
        return r;
    }
    static constexpr bool any(Lane a) noexcept {
        uint64_t acc = 0;
        for (int i = 0; i < kLanes; ++i) acc |= a.v[i];
        return acc != 0;
    }
#endif
};

struct W4xN {
    Lane a{};
    Lane b{};
    static VELOSIM_SIMD_CONSTEXPR W4xN zero() noexcept { return {Lane::zero(), Lane::zero()}; }
    static VELOSIM_SIMD_CONSTEXPR W4xN lit(uint64_t v) noexcept { return {Lane::splat(v), Lane::zero()}; }
    static VELOSIM_SIMD_CONSTEXPR W4xN splat(uint64_t a_, uint64_t b_) noexcept { return {Lane::splat(a_), Lane::splat(b_)}; }
};

inline constexpr uint64_t mask_w(int w) noexcept { return w <= 0 ? 0ULL : (w >= 64 ? 0xffffffffffffffffULL : ((1ULL << w) - 1ULL)); }
inline constexpr int64_t sext_u64(uint64_t v, int w) noexcept {
    if (w <= 0) return 0;
    if (w >= 64) return static_cast<int64_t>(v);
    int sh = 64 - w;
    return static_cast<int64_t>(v << sh) >> sh;
}

#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
VELOSIM_SIMD_CONSTEXPR Vec sext_uvec(const Vec& v, int w) noexcept {
    if (w <= 0) return Vec(0ULL);
    if (w >= 64) return v;
    const Vec u = v & Vec(mask_w(w));
    const Vec sign_bit(1ULL << (w - 1));
    return (u ^ sign_bit) - sign_bit;
}
VELOSIM_SIMD_CONSTEXPR Vec ashr_vec(const Vec& v, const Vec& k, int w) noexcept {
    const Vec s = sext_uvec(v, w);
    const Vec sign_mask = Vec(0ULL) - (s >> 63);
    return ((s ^ sign_mask) >> k) ^ sign_mask;
}
#endif

namespace w2s {
#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
VELOSIM_SIMD_CONSTEXPR Lane mask(Lane a, uint64_t m) noexcept { return Lane(a.vec & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane sel(Lane m, Lane t, Lane f) noexcept { return Lane((t.vec & m.vec) | (f.vec & ~m.vec)); }
VELOSIM_SIMD_CONSTEXPR Lane yes_mask(Lane a) noexcept { return Lane(vselect(a.vec != Vec(0ULL), Vec(~0ULL), Vec(0ULL))); }
VELOSIM_SIMD_CONSTEXPR Lane edge(Lane prev, Lane cur, bool posedge) noexcept {
    const Mask p0 = (prev.vec & Vec(1ULL)) == Vec(0ULL);
    const Mask c0 = (cur.vec & Vec(1ULL)) == Vec(0ULL);
    const Mask hit = posedge ? (p0 && !c0) : (!p0 && c0);
    return Lane(vselect(hit, Vec(~0ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR uint32_t diverged_mask(Lane a, int golden) noexcept {
    return mask_bits(a.vec != Vec(a.get(golden)));
}
VELOSIM_SIMD_CONSTEXPR Lane sresize(Lane a, int from_w, uint64_t from_m, uint64_t to_m) noexcept {
    const Vec v = a.vec & Vec(from_m);
    const uint64_t sign = (from_w > 0 && from_w < 64) ? (1ULL << (from_w - 1)) : 0ULL;
    const uint64_t fill = to_m & ~from_m;
    if (!sign || !fill) return Lane(v & Vec(to_m));
    const Mask neg = (v & Vec(sign)) != Vec(0ULL);
    return Lane(vselect(neg, (v | Vec(fill)) & Vec(to_m), v & Vec(to_m)));
}
VELOSIM_SIMD_CONSTEXPR Lane bit_not(Lane a, uint64_t m) noexcept { return Lane((~a.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane neg(Lane a, uint64_t m) noexcept { return Lane((Vec(0ULL) - a.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane lnot(Lane a) noexcept { return Lane(vselect(a.vec == Vec(0ULL), Vec(1ULL), Vec(0ULL))); }
VELOSIM_SIMD_CONSTEXPR Lane bit_and(Lane a, Lane b, uint64_t m) noexcept { return Lane((a.vec & b.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane bit_or(Lane a, Lane b, uint64_t m) noexcept { return Lane((a.vec | b.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane bit_xor(Lane a, Lane b, uint64_t m) noexcept { return Lane((a.vec ^ b.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane bit_xnor(Lane a, Lane b, uint64_t m) noexcept { return Lane((~(a.vec ^ b.vec)) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane land(Lane a, Lane b) noexcept { return Lane(vselect((a.vec != Vec(0ULL)) && (b.vec != Vec(0ULL)), Vec(1ULL), Vec(0ULL))); }
VELOSIM_SIMD_CONSTEXPR Lane lor(Lane a, Lane b) noexcept { return Lane(vselect((a.vec != Vec(0ULL)) || (b.vec != Vec(0ULL)), Vec(1ULL), Vec(0ULL))); }
VELOSIM_SIMD_CONSTEXPR Lane add(Lane a, Lane b, uint64_t m) noexcept { return Lane((a.vec + b.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane sub(Lane a, Lane b, uint64_t m) noexcept { return Lane((a.vec - b.vec) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane product(Lane a, Lane b, uint64_t m, int op) noexcept {
    if (op == 0) return Lane(((a.vec & Vec(m)) * (b.vec & Vec(m))) & Vec(m));
    return Lane::from_gen([&](int i) -> uint64_t {
        uint64_t x = a.get(i) & m, y = b.get(i) & m;
        return y ? ((op == 1 ? (x / y) : (x % y)) & m) : 0ULL;
    });
}
VELOSIM_SIMD_CONSTEXPR Lane sproduct(Lane a, Lane b, int w, int op) noexcept {
    uint64_t m = mask_w(w);
    if (op == 0) return Lane((a.vec * b.vec) & Vec(m));
    return Lane::from_gen([&](int i) -> uint64_t {
        int64_t x = sext_u64(a.get(i), w), y = sext_u64(b.get(i), w);
        if (y == 0) return 0ULL;
        if (x == INT64_MIN && y == -1) return op == 1 ? (static_cast<uint64_t>(x) & m) : 0ULL;
        return static_cast<uint64_t>(op == 1 ? (x / y) : (x % y)) & m;
    });
}
VELOSIM_SIMD_CONSTEXPR Lane shl_c(Lane a, int k, uint64_t m) noexcept {
    if (k >= 64) return Lane::zero();
    return Lane((a.vec << k) & Vec(m));
}
VELOSIM_SIMD_CONSTEXPR Lane shr_c(Lane a, int k, uint64_t m) noexcept {
    if (k >= 64) return Lane::zero();
    return Lane(((a.vec & Vec(m)) >> k) & Vec(m));
}
VELOSIM_SIMD_CONSTEXPR Lane shl(Lane a, Lane b, uint64_t m) noexcept {
    const Mask ok = b.vec < Vec(64ULL);
    const Vec safe_b = vselect(ok, b.vec, Vec(0ULL));
    return Lane(vselect(ok, (a.vec << safe_b) & Vec(m), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane shr(Lane a, Lane b, uint64_t m) noexcept {
    const Mask ok = b.vec < Vec(64ULL);
    const Vec safe_b = vselect(ok, b.vec, Vec(0ULL));
    return Lane(vselect(ok, ((a.vec & Vec(m)) >> safe_b) & Vec(m), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane ashr(Lane a, Lane b, int w, uint64_t m) noexcept {
    const Vec k = vmin(b.vec, Vec(63ULL));
    return Lane(ashr_vec(a.vec, k, w) & Vec(m));
}
VELOSIM_SIMD_CONSTEXPR Lane eq(Lane a, Lane b, uint64_t m) noexcept {
    return Lane(vselect((a.vec & Vec(m)) == (b.vec & Vec(m)), Vec(1ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane case_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
VELOSIM_SIMD_CONSTEXPR Lane casez_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
VELOSIM_SIMD_CONSTEXPR Lane casex_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
VELOSIM_SIMD_CONSTEXPR Lane wild_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
VELOSIM_SIMD_CONSTEXPR Lane cmp(Lane a, Lane b, int op) noexcept {
    const Mask hit = op == 0 ? (a.vec < b.vec) : op == 1 ? (a.vec <= b.vec) : op == 2 ? (a.vec > b.vec) : (a.vec >= b.vec);
    return Lane(vselect(hit, Vec(1ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane scmp(Lane a, Lane b, int w, int op) noexcept {
    const Vec vm(mask_w(w)), flip(w > 0 ? (1ULL << (w - 1)) : 0ULL);
    const Vec x = (a.vec & vm) ^ flip, y = (b.vec & vm) ^ flip;
    const Mask hit = op == 0 ? (x < y) : op == 1 ? (x <= y) : op == 2 ? (x > y) : (x >= y);
    return Lane(vselect(hit, Vec(1ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane cond(Lane c, Lane a, Lane b, uint64_t m) noexcept {
    return Lane(vselect(c.vec != Vec(0ULL), a.vec, b.vec) & Vec(m));
}
VELOSIM_SIMD_CONSTEXPR Lane concat(Lane a, Lane b, int bw, uint64_t bm) noexcept {
    if (bw >= 64) return Lane(b.vec & Vec(bm));
    return Lane((a.vec << bw) | (b.vec & Vec(bm)));
}
VELOSIM_SIMD_CONSTEXPR Lane sel_part_fast(Lane a, int right, uint64_t m) noexcept { return Lane((a.vec >> right) & Vec(m)); }
VELOSIM_SIMD_CONSTEXPR Lane sel_part(Lane a, int aw, int left, int right) noexcept {
    if (right >= aw) return Lane::zero();
    int n = left - right + 1;
    uint64_t am = mask_w(std::min(aw - right, n));
    return Lane((a.vec >> right) & Vec(am));
}
VELOSIM_SIMD_CONSTEXPR Lane sel_bit(Lane a, int aw, Lane idx) noexcept {
    const Mask ok = idx.vec < Vec(static_cast<uint64_t>(aw));
    const Vec safe_i = vselect(ok, idx.vec, Vec(0ULL));
    return Lane(vselect(ok, (a.vec >> safe_i) & Vec(1ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane sel_idx(Lane a, int aw, Lane b, int width, bool desc) noexcept {
    return Lane::from_gen([&](int i) -> uint64_t {
        int64_t lo = desc ? (static_cast<int64_t>(b.get(i)) - (width - 1)) : static_cast<int64_t>(b.get(i));
        int64_t src_lo = std::max<int64_t>(0, lo), src_hi = std::min<int64_t>(aw, lo + width);
        if (src_lo >= src_hi) return 0ULL;
        int count = static_cast<int>(src_hi - src_lo), dst_lo = static_cast<int>(src_lo - lo);
        return ((a.get(i) >> src_lo) & mask_w(count)) << dst_lo;
    });
}
VELOSIM_SIMD_CONSTEXPR Lane dep_idx(Lane before, int bw, Lane b, int width, bool desc, Lane val) noexcept {
    uint64_t wm = mask_w(width);
    return Lane::from_gen([&](int i) -> uint64_t {
        uint64_t cur = before.get(i);
        int64_t lo = desc ? (static_cast<int64_t>(b.get(i)) - (width - 1)) : static_cast<int64_t>(b.get(i));
        int64_t dst_lo = std::max<int64_t>(0, lo), dst_hi = std::min<int64_t>(bw, lo + width);
        if (dst_lo < dst_hi) {
            int count = static_cast<int>(dst_hi - dst_lo), src_lo = static_cast<int>(dst_lo - lo), d_lo = static_cast<int>(dst_lo);
            uint64_t cm = mask_w(count), dm = cm << d_lo;
            cur = (cur & ~dm) | ((((val.get(i) & wm) >> src_lo) & cm) << d_lo);
        }
        return cur;
    });
}
VELOSIM_SIMD_CONSTEXPR Lane mem_idx(Lane idx, int lower) noexcept {
    const Vec lo(static_cast<uint64_t>(lower));
    return Lane(vselect(idx.vec < lo, Vec(0xffffffffffffffffULL), idx.vec - lo));
}
VELOSIM_SIMD_CONSTEXPR Lane red(Lane a, uint64_t m, int op) noexcept {
    const Vec v = a.vec & Vec(m);
    if (op == 0) return Lane(vselect(v == Vec(m), Vec(1ULL), Vec(0ULL)));
    if (op == 1) return Lane(vselect(v == Vec(m), Vec(0ULL), Vec(1ULL)));
    if (op == 2) return Lane(vselect(v != Vec(0ULL), Vec(1ULL), Vec(0ULL)));
    if (op == 3) return Lane(vselect(v != Vec(0ULL), Vec(0ULL), Vec(1ULL)));
#if VELOSIM_SIMD_USE_STD_SIMD
    const Vec pc = static_cast<Vec>(std::simd::popcount(v)) & Vec(1ULL);
    return Lane(op == 4 ? pc : (pc ^ Vec(1ULL)));
#else
    return Lane::from_gen([&](int i) -> uint64_t {
        uint64_t p = static_cast<uint64_t>(std::popcount(v[i]) & 1);
        return op == 4 ? p : (p ^ 1ULL);
    });
#endif
}
VELOSIM_SIMD_CONSTEXPR Lane countones(Lane a, uint64_t m) noexcept {
    const Vec v = a.vec & Vec(m);
#if VELOSIM_SIMD_USE_STD_SIMD
    return Lane(static_cast<Vec>(std::simd::popcount(v)));
#else
    return Lane::from_gen([&](int i) -> uint64_t { return static_cast<uint64_t>(std::popcount(v[i])); });
#endif
}
VELOSIM_SIMD_CONSTEXPR Lane onehot(Lane a, uint64_t m) noexcept {
    const Vec v = a.vec & Vec(m);
#if VELOSIM_SIMD_USE_STD_SIMD
    return Lane(vselect(std::simd::has_single_bit(v), Vec(1ULL), Vec(0ULL)));
#else
    return Lane(vselect((v != Vec(0ULL)) && ((v & (v - Vec(1ULL))) == Vec(0ULL)), Vec(1ULL), Vec(0ULL)));
#endif
}
VELOSIM_SIMD_CONSTEXPR Lane onehot0(Lane a, uint64_t m) noexcept {
    const Vec v = a.vec & Vec(m);
    return Lane(vselect((v & (v - Vec(1ULL))) == Vec(0ULL), Vec(1ULL), Vec(0ULL)));
}
VELOSIM_SIMD_CONSTEXPR Lane clog2(Lane a, uint64_t m) noexcept {
    const Vec x = a.vec & Vec(m);
#if VELOSIM_SIMD_USE_STD_SIMD
    const Mask gt1 = x > Vec(1ULL);
    const Vec xm1 = vselect(gt1, x - Vec(1ULL), Vec(1ULL));
    return Lane(vselect(gt1, static_cast<Vec>(std::simd::bit_width(xm1)), Vec(0ULL)));
#else
    return Lane::from_gen([&](int i) -> uint64_t {
        uint64_t xi = x[i];
        return xi <= 1ULL ? 0ULL : static_cast<uint64_t>(std::bit_width(xi - 1ULL));
    });
#endif
}
#else
inline constexpr Lane mask(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = a.v[i] & m; return r; }
inline constexpr Lane sel(Lane m, Lane t, Lane f) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (t.v[i] & m.v[i]) | (f.v[i] & ~m.v[i]); return r; }
inline constexpr Lane yes_mask(Lane a) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = a.v[i] != 0ULL ? 0xffffffffffffffffULL : 0ULL; return r; }
inline constexpr Lane edge(Lane prev, Lane cur, bool posedge) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        bool hit = posedge ? ((prev.v[i] & 1ULL) == 0ULL && (cur.v[i] & 1ULL) != 0ULL)
                           : ((prev.v[i] & 1ULL) != 0ULL && (cur.v[i] & 1ULL) == 0ULL);
        r.v[i] = hit ? 0xffffffffffffffffULL : 0ULL;
    }
    return r;
}
inline constexpr uint32_t diverged_mask(Lane a, int golden) noexcept {
    uint64_t g = a.v[golden]; uint32_t m = 0;
    for (int i = 0; i < kLanes; ++i) if (a.v[i] != g) m |= (1U << i);
    return m;
}
inline constexpr Lane sresize(Lane a, int from_w, uint64_t from_m, uint64_t to_m) noexcept {
    Lane r{};
    uint64_t sign = (from_w > 0 && from_w < 64) ? (1ULL << (from_w - 1)) : 0ULL;
    uint64_t fill = to_m & ~from_m;
    for (int i = 0; i < kLanes; ++i) { uint64_t v = a.v[i] & from_m; r.v[i] = (sign && (v & sign)) ? ((v | fill) & to_m) : (v & to_m); }
    return r;
}
inline constexpr Lane bit_not(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (~a.v[i]) & m; return r; }
inline constexpr Lane neg(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (0ULL - a.v[i]) & m; return r; }
inline constexpr Lane lnot(Lane a) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = a.v[i] == 0ULL ? 1ULL : 0ULL; return r; }
inline constexpr Lane bit_and(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] & b.v[i]) & m; return r; }
inline constexpr Lane bit_or(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] | b.v[i]) & m; return r; }
inline constexpr Lane bit_xor(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] ^ b.v[i]) & m; return r; }
inline constexpr Lane bit_xnor(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (~(a.v[i] ^ b.v[i])) & m; return r; }
inline constexpr Lane land(Lane a, Lane b) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] && b.v[i]) ? 1ULL : 0ULL; return r; }
inline constexpr Lane lor(Lane a, Lane b) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] || b.v[i]) ? 1ULL : 0ULL; return r; }
inline constexpr Lane add(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] + b.v[i]) & m; return r; }
inline constexpr Lane sub(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] - b.v[i]) & m; return r; }
inline constexpr Lane product(Lane a, Lane b, uint64_t m, int op) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t x = a.v[i] & m, y = b.v[i] & m;
        r.v[i] = op == 0 ? ((x * y) & m) : (op == 1 ? (y ? ((x / y) & m) : 0ULL) : (y ? ((x % y) & m) : 0ULL));
    }
    return r;
}
inline constexpr Lane sproduct(Lane a, Lane b, int w, int op) noexcept {
    uint64_t m = mask_w(w); Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        int64_t x = sext_u64(a.v[i], w), y = sext_u64(b.v[i], w);
        if (op == 0) r.v[i] = static_cast<uint64_t>(x * y) & m;
        else if (y == 0) r.v[i] = 0ULL;
        else if (x == INT64_MIN && y == -1) r.v[i] = op == 1 ? (static_cast<uint64_t>(x) & m) : 0ULL;
        else r.v[i] = static_cast<uint64_t>(op == 1 ? (x / y) : (x % y)) & m;
    }
    return r;
}
inline constexpr Lane shl_c(Lane a, int k, uint64_t m) noexcept { Lane r{}; if (k < 64) for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] << k) & m; return r; }
inline constexpr Lane shr_c(Lane a, int k, uint64_t m) noexcept { Lane r{}; if (k < 64) for (int i = 0; i < kLanes; ++i) r.v[i] = ((a.v[i] & m) >> k) & m; return r; }
inline constexpr Lane shl(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = b.v[i] >= 64 ? 0ULL : ((a.v[i] << b.v[i]) & m); return r; }
inline constexpr Lane shr(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = b.v[i] >= 64 ? 0ULL : (((a.v[i] & m) >> b.v[i]) & m); return r; }
inline constexpr Lane ashr(Lane a, Lane b, int w, uint64_t m) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        int64_t s = sext_u64(a.v[i], w);
        int k = b.v[i] >= 63 ? 63 : static_cast<int>(b.v[i]);
        r.v[i] = static_cast<uint64_t>(s >> k) & m;
    }
    return r;
}
inline constexpr Lane eq(Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = ((a.v[i] & m) == (b.v[i] & m)) ? 1ULL : 0ULL; return r; }
inline constexpr Lane case_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
inline constexpr Lane casez_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
inline constexpr Lane casex_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
inline constexpr Lane wild_eq(Lane a, Lane b, uint64_t m) noexcept { return eq(a, b, m); }
inline constexpr Lane cmp(Lane a, Lane b, int op) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        bool hit = op == 0 ? (a.v[i] < b.v[i]) : op == 1 ? (a.v[i] <= b.v[i]) : op == 2 ? (a.v[i] > b.v[i]) : (a.v[i] >= b.v[i]);
        r.v[i] = hit ? 1ULL : 0ULL;
    }
    return r;
}
inline constexpr Lane scmp(Lane a, Lane b, int w, int op) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        int64_t x = sext_u64(a.v[i], w), y = sext_u64(b.v[i], w);
        bool hit = op == 0 ? (x < y) : op == 1 ? (x <= y) : op == 2 ? (x > y) : (x >= y);
        r.v[i] = hit ? 1ULL : 0ULL;
    }
    return r;
}
inline constexpr Lane cond(Lane c, Lane a, Lane b, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (c.v[i] ? a.v[i] : b.v[i]) & m; return r; }
inline constexpr Lane concat(Lane a, Lane b, int bw, uint64_t bm) noexcept {
    Lane r{};
    if (bw >= 64) { for (int i = 0; i < kLanes; ++i) r.v[i] = b.v[i] & bm; }
    else { for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] << bw) | (b.v[i] & bm); }
    return r;
}
inline constexpr Lane sel_part_fast(Lane a, int right, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] >> right) & m; return r; }
inline constexpr Lane sel_part(Lane a, int aw, int left, int right) noexcept {
    if (right >= aw) return Lane::zero();
    int n = left - right + 1;
    uint64_t am = mask_w(std::min(aw - right, n));
    Lane r{};
    for (int i = 0; i < kLanes; ++i) r.v[i] = (a.v[i] >> right) & am;
    return r;
}
inline constexpr Lane sel_bit(Lane a, int aw, Lane idx) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) r.v[i] = idx.v[i] < static_cast<uint64_t>(aw) ? ((a.v[i] >> idx.v[i]) & 1ULL) : 0ULL;
    return r;
}
inline constexpr Lane sel_idx(Lane a, int aw, Lane b, int width, bool desc) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        int64_t lo = desc ? (static_cast<int64_t>(b.v[i]) - (width - 1)) : static_cast<int64_t>(b.v[i]);
        int64_t src_lo = std::max<int64_t>(0, lo), src_hi = std::min<int64_t>(aw, lo + width);
        if (src_lo < src_hi) {
            int count = static_cast<int>(src_hi - src_lo), dst_lo = static_cast<int>(src_lo - lo);
            r.v[i] = ((a.v[i] >> src_lo) & mask_w(count)) << dst_lo;
        }
    }
    return r;
}
inline constexpr Lane dep_idx(Lane before, int bw, Lane b, int width, bool desc, Lane val) noexcept {
    uint64_t wm = mask_w(width); Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t cur = before.v[i];
        int64_t lo = desc ? (static_cast<int64_t>(b.v[i]) - (width - 1)) : static_cast<int64_t>(b.v[i]);
        int64_t dst_lo = std::max<int64_t>(0, lo), dst_hi = std::min<int64_t>(bw, lo + width);
        if (dst_lo < dst_hi) {
            int count = static_cast<int>(dst_hi - dst_lo), src_lo = static_cast<int>(dst_lo - lo), d_lo = static_cast<int>(dst_lo);
            uint64_t cm = mask_w(count), dm = cm << d_lo;
            cur = (cur & ~dm) | ((((val.v[i] & wm) >> src_lo) & cm) << d_lo);
        }
        r.v[i] = cur;
    }
    return r;
}
inline constexpr Lane mem_idx(Lane idx, int lower) noexcept {
    uint64_t lo = static_cast<uint64_t>(lower); Lane r{};
    for (int i = 0; i < kLanes; ++i) r.v[i] = idx.v[i] < lo ? 0xffffffffffffffffULL : (idx.v[i] - lo);
    return r;
}
inline constexpr Lane red(Lane a, uint64_t m, int op) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t v = a.v[i] & m;
        if (op == 0) r.v[i] = v == m ? 1ULL : 0ULL;
        else if (op == 1) r.v[i] = v == m ? 0ULL : 1ULL;
        else if (op == 2) r.v[i] = v != 0ULL ? 1ULL : 0ULL;
        else if (op == 3) r.v[i] = v != 0ULL ? 0ULL : 1ULL;
        else if (op == 4) r.v[i] = static_cast<uint64_t>(std::popcount(v) & 1);
        else r.v[i] = static_cast<uint64_t>((std::popcount(v) & 1) ^ 1);
    }
    return r;
}
inline constexpr Lane countones(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = static_cast<uint64_t>(std::popcount(a.v[i] & m)); return r; }
inline constexpr Lane onehot(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = std::has_single_bit(a.v[i] & m) ? 1ULL : 0ULL; return r; }
inline constexpr Lane onehot0(Lane a, uint64_t m) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) { uint64_t x = a.v[i] & m; r.v[i] = (x & (x - 1ULL)) == 0ULL ? 1ULL : 0ULL; } return r; }
inline constexpr Lane clog2(Lane a, uint64_t m) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) { uint64_t x = a.v[i] & m; r.v[i] = x <= 1ULL ? 0ULL : static_cast<uint64_t>(std::bit_width(x - 1ULL)); }
    return r;
}
#endif
} // namespace w2s

namespace w4s {
#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
VELOSIM_SIMD_CONSTEXPR W4xN resize(W4xN a, uint64_t m) noexcept { return {w2s::mask(a.a, m), w2s::mask(a.b, m)}; }
VELOSIM_SIMD_CONSTEXPR W4xN two_state(W4xN a, uint64_t m) noexcept { return {Lane((a.a.vec & ~a.b.vec) & Vec(m)), Lane::zero()}; }
VELOSIM_SIMD_CONSTEXPR W4xN sel(Lane m, W4xN t, W4xN f) noexcept { return {w2s::sel(m, t.a, f.a), w2s::sel(m, t.b, f.b)}; }
VELOSIM_SIMD_CONSTEXPR Lane yes_mask(W4xN a) noexcept { return Lane(vselect((a.a.vec & ~a.b.vec) != Vec(0ULL), Vec(~0ULL), Vec(0ULL))); }
VELOSIM_SIMD_CONSTEXPR Lane edge(W4xN prev, W4xN cur, bool posedge) noexcept {
    const Vec one(1ULL), zero(0ULL);
    const Mask p0 = ((prev.a.vec | prev.b.vec) & one) == zero;
    const Mask p1 = ((prev.a.vec & ~prev.b.vec) & one) != zero;
    const Mask c0 = ((cur.a.vec | cur.b.vec) & one) == zero;
    const Mask c1 = ((cur.a.vec & ~cur.b.vec) & one) != zero;
    const Mask hit = posedge ? ((p0 && !c0) || (!p1 && c1)) : ((p1 && !c1) || (!p0 && c0));
    return Lane(vselect(hit, Vec(~0ULL), zero));
}
VELOSIM_SIMD_CONSTEXPR uint32_t diverged_mask(W4xN a, int golden) noexcept {
    return mask_bits((a.a.vec != Vec(a.a.get(golden))) || (a.b.vec != Vec(a.b.get(golden))));
}
VELOSIM_SIMD_CONSTEXPR W4xN sresize(W4xN a, int from_w, uint64_t from_m, uint64_t to_m) noexcept {
    return {w2s::sresize(a.a, from_w, from_m, to_m), w2s::sresize(a.b, from_w, from_m, to_m)};
}
VELOSIM_SIMD_CONSTEXPR W4xN bit_not(W4xN a, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec u = a.b.vec & vm;
    return {Lane(((~a.a.vec) | u) & vm), Lane(u)};
}
VELOSIM_SIMD_CONSTEXPR W4xN neg(W4xN a, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Mask is_unk = (a.b.vec & vm) != zero;
    const Vec unk = vselect(is_unk, vm, zero);
    return {Lane(((zero - a.a.vec) & vm) | unk), Lane(unk)};
}
VELOSIM_SIMD_CONSTEXPR W4xN lnot(W4xN a) noexcept {
    const Vec zero(0ULL), one(1ULL);
    const Vec is1 = vselect((a.a.vec & ~a.b.vec) != zero, one, zero);
    const Vec not1 = is1 ^ one;
    const Vec has_b = vselect(a.b.vec != zero, one, zero);
    return {Lane(not1), Lane(has_b & not1)};
}
VELOSIM_SIMD_CONSTEXPR W4xN bit_and(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec u = (a.a.vec | a.b.vec) & (b.a.vec | b.b.vec) & (a.b.vec | b.b.vec) & vm;
    return {Lane(((a.a.vec & b.a.vec) | u) & vm), Lane(u)};
}
VELOSIM_SIMD_CONSTEXPR W4xN bit_or(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec one = (a.a.vec & ~a.b.vec) | (b.a.vec & ~b.b.vec);
    const Vec ab = a.b.vec | b.b.vec;
    return {Lane((one | ab) & vm), Lane((ab & ~one) & vm)};
}
VELOSIM_SIMD_CONSTEXPR W4xN bit_xor(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec u = (a.b.vec | b.b.vec) & vm;
    return {Lane(((a.a.vec ^ b.a.vec) | u) & vm), Lane(u)};
}
VELOSIM_SIMD_CONSTEXPR W4xN bit_xnor(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec u = (a.b.vec | b.b.vec) & vm;
    return {Lane(((~(a.a.vec ^ b.a.vec)) | u) & vm), Lane(u)};
}
VELOSIM_SIMD_CONSTEXPR W4xN land(W4xN a, W4xN b) noexcept {
    const Vec zero(0ULL), one(1ULL);
    const Mask a1 = (a.a.vec & ~a.b.vec) != zero;
    const Mask b1 = (b.a.vec & ~b.b.vec) != zero;
    const Mask a0 = (a.a.vec | a.b.vec) == zero;
    const Mask b0 = (b.a.vec | b.b.vec) == zero;
    const Mask is0 = a0 || b0;
    const Mask is1 = a1 && b1;
    return {Lane(vselect(is0, zero, one)), Lane(vselect(is0 || is1, zero, one))};
}
VELOSIM_SIMD_CONSTEXPR W4xN lor(W4xN a, W4xN b) noexcept {
    const Vec zero(0ULL), one(1ULL);
    const Mask a1 = (a.a.vec & ~a.b.vec) != zero;
    const Mask b1 = (b.a.vec & ~b.b.vec) != zero;
    const Mask a0 = (a.a.vec | a.b.vec) == zero;
    const Mask b0 = (b.a.vec | b.b.vec) == zero;
    const Mask is1 = a1 || b1;
    const Mask is0 = a0 && b0;
    return {Lane(vselect(is0, zero, one)), Lane(vselect(is0 || is1, zero, one))};
}
VELOSIM_SIMD_CONSTEXPR W4xN add(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Vec unk = vselect(((a.b.vec | b.b.vec) & vm) != zero, vm, zero);
    return {Lane(((a.a.vec + b.a.vec) & vm) | unk), Lane(unk)};
}
VELOSIM_SIMD_CONSTEXPR W4xN sub(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Vec unk = vselect(((a.b.vec | b.b.vec) & vm) != zero, vm, zero);
    return {Lane(((a.a.vec - b.a.vec) & vm) | unk), Lane(unk)};
}
VELOSIM_SIMD_CONSTEXPR W4xN product(W4xN a, W4xN b, uint64_t m, int op) noexcept {
    const Vec vm(m), zero(0ULL);
    if (op == 0) {
        const Vec unk = vselect(((a.b.vec | b.b.vec) & vm) != zero, vm, zero);
        return {Lane(((a.a.vec * b.a.vec) & vm) | unk), Lane(unk)};
    }
    alignas(kAlign) uint64_t oa[kLanes]{}, ob[kLanes]{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t x = a.a.get(i) & m, y = b.a.get(i) & m;
        if (((a.b.get(i) | b.b.get(i)) & m) || y == 0ULL) { oa[i] = m; ob[i] = m; }
        else { oa[i] = (op == 1 ? (x / y) : (x % y)) & m; ob[i] = 0ULL; }
    }
    return {Lane::load_aligned(oa), Lane::load_aligned(ob)};
}
VELOSIM_SIMD_CONSTEXPR W4xN sproduct(W4xN a, W4xN b, int w, int op) noexcept {
    uint64_t m = mask_w(w);
    const Vec vm(m), zero(0ULL);
    if (op == 0) {
        const Vec unk = vselect(((a.b.vec | b.b.vec) & vm) != zero, vm, zero);
        return {Lane(((a.a.vec * b.a.vec) & vm) | unk), Lane(unk)};
    }
    alignas(kAlign) uint64_t oa[kLanes]{}, ob[kLanes]{};
    for (int i = 0; i < kLanes; ++i) {
        int64_t x = sext_u64(a.a.get(i), w), y = sext_u64(b.a.get(i), w);
        if (((a.b.get(i) | b.b.get(i)) & m) || y == 0) { oa[i] = m; ob[i] = m; }
        else if (x == INT64_MIN && y == -1) { oa[i] = op == 1 ? (static_cast<uint64_t>(x) & m) : 0ULL; ob[i] = 0ULL; }
        else { oa[i] = static_cast<uint64_t>(op == 1 ? (x / y) : (x % y)) & m; ob[i] = 0ULL; }
    }
    return {Lane::load_aligned(oa), Lane::load_aligned(ob)};
}
VELOSIM_SIMD_CONSTEXPR W4xN shl_c(W4xN a, int k, uint64_t m) noexcept { return {w2s::shl_c(a.a, k, m), w2s::shl_c(a.b, k, m)}; }
VELOSIM_SIMD_CONSTEXPR W4xN shr_c(W4xN a, int k, uint64_t m) noexcept { return {w2s::shr_c(a.a, k, m), w2s::shr_c(a.b, k, m)}; }
VELOSIM_SIMD_CONSTEXPR W4xN shl(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Mask b_unk = b.b.vec != zero;
    const Mask ok = (!b_unk) && (b.a.vec < Vec(64ULL));
    const Vec safe_b = vselect(ok, b.a.vec, zero);
    return {
        Lane(vselect(b_unk, vm, vselect(ok, (a.a.vec << safe_b) & vm, zero))),
        Lane(vselect(b_unk, vm, vselect(ok, (a.b.vec << safe_b) & vm, zero)))
    };
}
VELOSIM_SIMD_CONSTEXPR W4xN shr(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Mask b_unk = b.b.vec != zero;
    const Mask ok = (!b_unk) && (b.a.vec < Vec(64ULL));
    const Vec safe_b = vselect(ok, b.a.vec, zero);
    return {
        Lane(vselect(b_unk, vm, vselect(ok, ((a.a.vec & vm) >> safe_b) & vm, zero))),
        Lane(vselect(b_unk, vm, vselect(ok, ((a.b.vec & vm) >> safe_b) & vm, zero)))
    };
}
VELOSIM_SIMD_CONSTEXPR W4xN ashr(W4xN a, W4xN b, int w, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Mask b_unk = b.b.vec != zero;
    const Vec k = vmin(b.a.vec, Vec(63ULL));
    const Vec ra = ashr_vec(a.a.vec, k, w) & vm;
    const Vec rb = ashr_vec(a.b.vec, k, w) & vm;
    return {Lane(vselect(b_unk, vm, ra)), Lane(vselect(b_unk, vm, rb))};
}
VELOSIM_SIMD_CONSTEXPR W4xN eq(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Vec u = (a.b.vec | b.b.vec) & vm;
    const Mask neq = (((a.a.vec ^ b.a.vec) & ~u) & vm) != zero;
    const Mask has_u = u != zero;
    return {Lane(vselect(neq, zero, one)), Lane(vselect((!neq) && has_u, one, zero))};
}
VELOSIM_SIMD_CONSTEXPR W4xN case_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Mask eqm = (((a.a.vec ^ b.a.vec) & vm) == zero) && (((a.b.vec ^ b.b.vec) & vm) == zero);
    return {Lane(vselect(eqm, one, zero)), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN casez_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Vec dc = (((~a.a.vec) & a.b.vec) | ((~b.a.vec) & b.b.vec)) & vm;
    const Vec cm = vm & ~dc;
    const Mask eqm = (((a.a.vec ^ b.a.vec) & cm) == zero) && (((a.b.vec ^ b.b.vec) & cm) == zero);
    return {Lane(vselect(eqm, one, zero)), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN casex_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Vec cm = vm & ~(a.b.vec | b.b.vec);
    return {Lane(vselect(((a.a.vec ^ b.a.vec) & cm) == zero, one, zero)), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN wild_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Vec care = vm & ~b.b.vec;
    const Vec au = a.b.vec & care;
    const Mask neq = (((a.a.vec ^ b.a.vec) & care) & ~au) != zero;
    const Mask has_au = au != zero;
    return {Lane(vselect(neq, zero, one)), Lane(vselect((!neq) && has_au, one, zero))};
}
VELOSIM_SIMD_CONSTEXPR W4xN cmp(W4xN a, W4xN b, int op) noexcept {
    const Vec zero(0ULL), one(1ULL);
    const Mask unk = (a.b.vec | b.b.vec) != zero;
    const Mask hit = op == 0 ? (a.a.vec < b.a.vec) : op == 1 ? (a.a.vec <= b.a.vec) : op == 2 ? (a.a.vec > b.a.vec) : (a.a.vec >= b.a.vec);
    return {Lane(vselect(hit || unk, one, zero)), Lane(vselect(unk, one, zero))};
}
VELOSIM_SIMD_CONSTEXPR W4xN scmp(W4xN a, W4xN b, int w, int op) noexcept {
    const Vec vm(mask_w(w)), flip(w > 0 ? (1ULL << (w - 1)) : 0ULL), zero(0ULL), one(1ULL);
    const Mask unk = (a.b.vec | b.b.vec) != zero;
    const Vec x = (a.a.vec & vm) ^ flip, y = (b.a.vec & vm) ^ flip;
    const Mask hit = op == 0 ? (x < y) : op == 1 ? (x <= y) : op == 2 ? (x > y) : (x >= y);
    return {Lane(vselect(hit || unk, one, zero)), Lane(vselect(unk, one, zero))};
}
VELOSIM_SIMD_CONSTEXPR W4xN cond(W4xN c, W4xN a, W4xN b, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL), all(~0ULL);
    const Vec is1 = vselect((c.a.vec & ~c.b.vec) != zero, all, zero);
    const Vec is0 = vselect((c.a.vec | c.b.vec) == zero, all, zero);
    const Vec is_u = ~(is1 | is0);
    const Vec aa = a.a.vec & vm, ab = a.b.vec & vm;
    const Vec ba = b.a.vec & vm, bb = b.b.vec & vm;
    const Vec diff = ((aa ^ ba) | (ab ^ bb)) & vm;
    return {
        Lane((is1 & aa) | (is0 & ba) | (is_u & (aa | diff))),
        Lane((is1 & ab) | (is0 & bb) | (is_u & (ab | diff)))
    };
}
VELOSIM_SIMD_CONSTEXPR W4xN concat(W4xN a, W4xN b, int bw, uint64_t bm) noexcept { return {w2s::concat(a.a, b.a, bw, bm), w2s::concat(a.b, b.b, bw, bm)}; }
VELOSIM_SIMD_CONSTEXPR W4xN sel_part_fast(W4xN a, int right, uint64_t m) noexcept { return {w2s::sel_part_fast(a.a, right, m), w2s::sel_part_fast(a.b, right, m)}; }
VELOSIM_SIMD_CONSTEXPR W4xN sel_part(W4xN a, int aw, int left, int right) noexcept {
    int n = left - right + 1; uint64_t m = mask_w(n);
    if (right >= aw) return W4xN::splat(m, m);
    uint64_t am = mask_w(std::min(aw - right, n)), oob = m & ~am;
    return {Lane(((a.a.vec >> right) & Vec(am)) | Vec(oob)), Lane(((a.b.vec >> right) & Vec(am)) | Vec(oob))};
}
VELOSIM_SIMD_CONSTEXPR W4xN sel_bit(W4xN a, int aw, W4xN idx) noexcept {
    const Vec zero(0ULL), one(1ULL);
    const Mask oob = (idx.b.vec != zero) || (idx.a.vec >= Vec(static_cast<uint64_t>(aw)));
    const Vec safe_i = vselect(oob, zero, idx.a.vec);
    return {
        Lane(vselect(oob, one, (a.a.vec >> safe_i) & one)),
        Lane(vselect(oob, one, (a.b.vec >> safe_i) & one))
    };
}
VELOSIM_SIMD_CONSTEXPR W4xN sel_idx(W4xN a, int aw, W4xN b, int width, bool desc) noexcept {
    uint64_t wm = mask_w(width);
    alignas(kAlign) uint64_t oa[kLanes]{}, ob[kLanes]{};
    for (int i = 0; i < kLanes; ++i) {
        if (b.b.get(i)) { oa[i] = wm; ob[i] = wm; continue; }
        int64_t lo = desc ? (static_cast<int64_t>(b.a.get(i)) - (width - 1)) : static_cast<int64_t>(b.a.get(i));
        int64_t src_lo = std::max<int64_t>(0, lo), src_hi = std::min<int64_t>(aw, lo + width);
        if (src_lo >= src_hi) { oa[i] = wm; ob[i] = wm; continue; }
        int count = static_cast<int>(src_hi - src_lo), dst_lo = static_cast<int>(src_lo - lo), s_lo = static_cast<int>(src_lo);
        uint64_t cm = mask_w(count), oob = wm & ~(cm << dst_lo);
        oa[i] = (((a.a.get(i) >> s_lo) & cm) << dst_lo) | oob;
        ob[i] = (((a.b.get(i) >> s_lo) & cm) << dst_lo) | oob;
    }
    return {Lane::load_aligned(oa), Lane::load_aligned(ob)};
}
VELOSIM_SIMD_CONSTEXPR W4xN dep_idx(W4xN before, int bw, W4xN b, int width, bool desc, W4xN val) noexcept {
    uint64_t wm = mask_w(width);
    alignas(kAlign) uint64_t oa[kLanes]{}, ob[kLanes]{};
    for (int i = 0; i < kLanes; ++i) {
        oa[i] = before.a.get(i); ob[i] = before.b.get(i);
        if (b.b.get(i)) continue;
        int64_t lo = desc ? (static_cast<int64_t>(b.a.get(i)) - (width - 1)) : static_cast<int64_t>(b.a.get(i));
        int64_t dst_lo = std::max<int64_t>(0, lo), dst_hi = std::min<int64_t>(bw, lo + width);
        if (dst_lo >= dst_hi) continue;
        int count = static_cast<int>(dst_hi - dst_lo), src_lo = static_cast<int>(dst_lo - lo), d_lo = static_cast<int>(dst_lo);
        uint64_t cm = mask_w(count), dm = cm << d_lo;
        oa[i] = (oa[i] & ~dm) | ((((val.a.get(i) & wm) >> src_lo) & cm) << d_lo);
        ob[i] = (ob[i] & ~dm) | ((((val.b.get(i) & wm) >> src_lo) & cm) << d_lo);
    }
    return {Lane::load_aligned(oa), Lane::load_aligned(ob)};
}
VELOSIM_SIMD_CONSTEXPR W4xN mem_idx(W4xN idx, int lower) noexcept {
    const Vec lo(static_cast<uint64_t>(lower)), zero(0ULL), one(1ULL);
    const Mask bad = (idx.b.vec != zero) || (idx.a.vec < lo);
    return {Lane(vselect(bad, one, idx.a.vec - lo)), Lane(vselect(bad, one, zero))};
}
VELOSIM_SIMD_CONSTEXPR W4xN red(W4xN a, uint64_t m, int op) noexcept {
    const Vec vm(m), zero(0ULL), one(1ULL);
    const Vec u = a.b.vec & vm;
    const Vec v = a.a.vec & ~u & vm;
    const Mask has_u = u != zero;
    if (op == 0 || op == 1) {
        const Mask has_0 = (~(v | u) & vm) != zero;
        const Vec z_res = Vec(op == 1 ? 1ULL : 0ULL);
        const Vec o_res = Vec(op == 0 ? 1ULL : 0ULL);
        return {
            Lane(vselect(has_0, z_res, vselect(has_u, one, o_res))),
            Lane(vselect((!has_0) && has_u, one, zero))
        };
    }
    if (op == 2 || op == 3) {
        const Mask has_1 = v != zero;
        const Vec o_res = Vec(op == 2 ? 1ULL : 0ULL);
        const Vec z_res = Vec(op == 3 ? 1ULL : 0ULL);
        return {
            Lane(vselect(has_1, o_res, vselect(has_u, one, z_res))),
            Lane(vselect((!has_1) && has_u, one, zero))
        };
    }
#if VELOSIM_SIMD_USE_STD_SIMD
    const Vec pc = (static_cast<Vec>(std::simd::popcount(v)) & one) ^ Vec(op == 5 ? 1ULL : 0ULL);
    return {Lane(vselect(has_u, one, pc)), Lane(vselect(has_u, one, zero))};
#else
    const Vec pc = Lane::from_gen([&](int i) -> uint64_t {
        return static_cast<uint64_t>(((std::popcount(v[i]) & 1) != 0) ^ (op == 5) ? 1ULL : 0ULL);
    }).vec;
    return {Lane(vselect(has_u, one, pc)), Lane(vselect(has_u, one, zero))};
#endif
}
VELOSIM_SIMD_CONSTEXPR W4xN countones(W4xN a, uint64_t m) noexcept {
    return {w2s::countones(Lane(a.a.vec & ~a.b.vec), m), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN onehot(W4xN a, uint64_t m) noexcept {
    return {w2s::onehot(Lane(a.a.vec & ~a.b.vec), m), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN onehot0(W4xN a, uint64_t m) noexcept {
    return {w2s::onehot0(Lane(a.a.vec & ~a.b.vec), m), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN isunknown(W4xN a, uint64_t m) noexcept {
    return {Lane(vselect((a.b.vec & Vec(m)) != Vec(0ULL), Vec(1ULL), Vec(0ULL))), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN clog2(W4xN a, uint64_t m) noexcept {
    const Vec vm(m), zero(0ULL);
    const Mask unk = (a.b.vec & vm) != zero;
    const Vec res = w2s::clog2(a.a, m).vec;
    return {Lane(vselect(unk, zero, res)), Lane::zero()};
}
VELOSIM_SIMD_CONSTEXPR W4xN resolve_pair(W4xN a, W4xN b, int nk, uint64_t m) noexcept {
    const Vec vm(m);
    const Vec va = a.a.vec & ~a.b.vec & vm, za = ~a.a.vec & a.b.vec & vm, a0 = ~a.a.vec & ~a.b.vec & vm;
    const Vec vb = b.a.vec & ~b.b.vec & vm, zb = ~b.a.vec & b.b.vec & vm, b0 = ~b.a.vec & ~b.b.vec & vm;
    const Vec z_out = za & zb;
    Vec v_out(0ULL), o0(0ULL);
    if (nk == 1) { o0 = (a0 | b0) & vm; v_out = (~o0) & ((va & (vb | zb)) | (za & vb)) & vm; }
    else if (nk == 2) { v_out = (va | vb) & vm; o0 = (~v_out) & ((a0 & (b0 | zb)) | (za & b0)) & vm; }
    else { v_out = ((va & (vb | zb)) | (za & vb)) & vm; o0 = ((a0 & (b0 | zb)) | (za & b0)) & vm; }
    const Vec x_out = ~(z_out | v_out | o0) & vm;
    return {Lane((v_out | x_out) & vm), Lane((x_out | z_out) & vm)};
}
VELOSIM_SIMD_CONSTEXPR W4xN resolve_finalize(W4xN acc, int nk, uint64_t m) noexcept {
    const Vec vm(m);
    if (nk == 3) return {Lane(acc.a.vec & vm), Lane((acc.a.vec & acc.b.vec) & vm)};
    if (nk == 4) return {Lane((acc.a.vec | acc.b.vec) & vm), Lane((acc.a.vec & acc.b.vec) & vm)};
    return acc;
}
#else
inline constexpr W4xN resize(W4xN a, uint64_t m) noexcept { return {w2s::mask(a.a, m), w2s::mask(a.b, m)}; }
inline constexpr W4xN two_state(W4xN a, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) r.a.v[i] = (a.a.v[i] & ~a.b.v[i]) & m;
    return r;
}
inline constexpr W4xN sel(Lane m, W4xN t, W4xN f) noexcept { return {w2s::sel(m, t.a, f.a), w2s::sel(m, t.b, f.b)}; }
inline constexpr Lane yes_mask(W4xN a) noexcept { Lane r{}; for (int i = 0; i < kLanes; ++i) r.v[i] = (a.a.v[i] & ~a.b.v[i]) ? 0xffffffffffffffffULL : 0ULL; return r; }
inline constexpr Lane edge(W4xN prev, W4xN cur, bool posedge) noexcept {
    Lane r{};
    for (int i = 0; i < kLanes; ++i) {
        bool p0 = ((prev.a.v[i] | prev.b.v[i]) & 1ULL) == 0ULL;
        bool p1 = ((prev.a.v[i] & ~prev.b.v[i]) & 1ULL) != 0ULL;
        bool c0 = ((cur.a.v[i] | cur.b.v[i]) & 1ULL) == 0ULL;
        bool c1 = ((cur.a.v[i] & ~cur.b.v[i]) & 1ULL) != 0ULL;
        bool hit = posedge ? ((p0 && !c0) || (!p1 && c1)) : ((p1 && !c1) || (!p0 && c0));
        r.v[i] = hit ? 0xffffffffffffffffULL : 0ULL;
    }
    return r;
}
inline constexpr uint32_t diverged_mask(W4xN a, int golden) noexcept {
    uint64_t ga = a.a.v[golden], gb = a.b.v[golden]; uint32_t m = 0;
    for (int i = 0; i < kLanes; ++i) if (a.a.v[i] != ga || a.b.v[i] != gb) m |= (1U << i);
    return m;
}
inline constexpr W4xN sresize(W4xN a, int from_w, uint64_t from_m, uint64_t to_m) noexcept {
    W4xN r{};
    uint64_t sign = (from_w > 0 && from_w < 64) ? (1ULL << (from_w - 1)) : 0ULL;
    uint64_t fill = to_m & ~from_m;
    for (int i = 0; i < kLanes; ++i) {
        uint64_t va = a.a.v[i] & from_m, vb = a.b.v[i] & from_m;
        r.a.v[i] = (sign && (va & sign)) ? ((va | fill) & to_m) : (va & to_m);
        r.b.v[i] = (sign && (vb & sign)) ? ((vb | fill) & to_m) : (vb & to_m);
    }
    return r;
}
inline constexpr W4xN bit_not(W4xN a, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) { uint64_t u = a.b.v[i] & m; r.a.v[i] = ((~a.a.v[i]) | u) & m; r.b.v[i] = u; } return r; }
inline constexpr W4xN neg(W4xN a, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t unk = (a.b.v[i] & m) ? m : 0ULL;
        r.a.v[i] = ((0ULL - a.a.v[i]) & m) | unk;
        r.b.v[i] = unk;
    }
    return r;
}
inline constexpr W4xN lnot(W4xN a) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t is1 = (a.a.v[i] & ~a.b.v[i]) ? 1ULL : 0ULL;
        uint64_t not1 = is1 ^ 1ULL;
        r.a.v[i] = not1;
        r.b.v[i] = (a.b.v[i] ? 1ULL : 0ULL) & not1;
    }
    return r;
}
inline constexpr W4xN bit_and(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t u = (a.a.v[i] | a.b.v[i]) & (b.a.v[i] | b.b.v[i]) & (a.b.v[i] | b.b.v[i]) & m;
        r.a.v[i] = ((a.a.v[i] & b.a.v[i]) | u) & m;
        r.b.v[i] = u;
    }
    return r;
}
inline constexpr W4xN bit_or(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t one = (a.a.v[i] & ~a.b.v[i]) | (b.a.v[i] & ~b.b.v[i]);
        uint64_t ab = a.b.v[i] | b.b.v[i];
        r.a.v[i] = (one | ab) & m;
        r.b.v[i] = (ab & ~one) & m;
    }
    return r;
}
inline constexpr W4xN bit_xor(W4xN a, W4xN b, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) { uint64_t u = (a.b.v[i] | b.b.v[i]) & m; r.a.v[i] = ((a.a.v[i] ^ b.a.v[i]) | u) & m; r.b.v[i] = u; } return r; }
inline constexpr W4xN bit_xnor(W4xN a, W4xN b, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) { uint64_t u = (a.b.v[i] | b.b.v[i]) & m; r.a.v[i] = ((~(a.a.v[i] ^ b.a.v[i])) | u) & m; r.b.v[i] = u; } return r; }
inline constexpr W4xN land(W4xN a, W4xN b) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t a1 = (a.a.v[i] & ~a.b.v[i]) ? 1ULL : 0ULL;
        uint64_t b1 = (b.a.v[i] & ~b.b.v[i]) ? 1ULL : 0ULL;
        uint64_t a0 = ((a.a.v[i] | a.b.v[i]) == 0ULL) ? 1ULL : 0ULL;
        uint64_t b0 = ((b.a.v[i] | b.b.v[i]) == 0ULL) ? 1ULL : 0ULL;
        uint64_t is0 = a0 | b0;
        uint64_t is1 = a1 & b1;
        r.a.v[i] = is0 ^ 1ULL;
        r.b.v[i] = (is0 | is1) ^ 1ULL;
    }
    return r;
}
inline constexpr W4xN lor(W4xN a, W4xN b) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t a1 = (a.a.v[i] & ~a.b.v[i]) ? 1ULL : 0ULL;
        uint64_t b1 = (b.a.v[i] & ~b.b.v[i]) ? 1ULL : 0ULL;
        uint64_t a0 = ((a.a.v[i] | a.b.v[i]) == 0ULL) ? 1ULL : 0ULL;
        uint64_t b0 = ((b.a.v[i] | b.b.v[i]) == 0ULL) ? 1ULL : 0ULL;
        uint64_t is1 = a1 | b1;
        uint64_t is0 = a0 & b0;
        r.a.v[i] = is0 ^ 1ULL;
        r.b.v[i] = (is0 | is1) ^ 1ULL;
    }
    return r;
}
inline constexpr W4xN add(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t unk = ((a.b.v[i] | b.b.v[i]) & m) ? m : 0ULL;
        r.a.v[i] = ((a.a.v[i] + b.a.v[i]) & m) | unk;
        r.b.v[i] = unk;
    }
    return r;
}
inline constexpr W4xN sub(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t unk = ((a.b.v[i] | b.b.v[i]) & m) ? m : 0ULL;
        r.a.v[i] = ((a.a.v[i] - b.a.v[i]) & m) | unk;
        r.b.v[i] = unk;
    }
    return r;
}
inline constexpr W4xN product(W4xN a, W4xN b, uint64_t m, int op) noexcept {
    W4xN r{};
    if (op == 0) {
        for (int i = 0; i < kLanes; ++i) {
            uint64_t unk = ((a.b.v[i] | b.b.v[i]) & m) ? m : 0ULL;
            r.a.v[i] = ((a.a.v[i] * b.a.v[i]) & m) | unk;
            r.b.v[i] = unk;
        }
        return r;
    }
    for (int i = 0; i < kLanes; ++i) {
        uint64_t x = a.a.v[i] & m, y = b.a.v[i] & m;
        if (((a.b.v[i] | b.b.v[i]) & m) || y == 0ULL) { r.a.v[i] = m; r.b.v[i] = m; }
        else { r.a.v[i] = (op == 1 ? (x / y) : (x % y)) & m; r.b.v[i] = 0ULL; }
    }
    return r;
}
inline constexpr W4xN sproduct(W4xN a, W4xN b, int w, int op) noexcept {
    uint64_t m = mask_w(w); W4xN r{};
    if (op == 0) {
        for (int i = 0; i < kLanes; ++i) {
            uint64_t unk = ((a.b.v[i] | b.b.v[i]) & m) ? m : 0ULL;
            r.a.v[i] = ((a.a.v[i] * b.a.v[i]) & m) | unk;
            r.b.v[i] = unk;
        }
        return r;
    }
    for (int i = 0; i < kLanes; ++i) {
        int64_t x = sext_u64(a.a.v[i], w), y = sext_u64(b.a.v[i], w);
        if (((a.b.v[i] | b.b.v[i]) & m) || y == 0) { r.a.v[i] = m; r.b.v[i] = m; }
        else if (x == INT64_MIN && y == -1) { r.a.v[i] = op == 1 ? (static_cast<uint64_t>(x) & m) : 0ULL; r.b.v[i] = 0ULL; }
        else { r.a.v[i] = static_cast<uint64_t>(op == 1 ? (x / y) : (x % y)) & m; r.b.v[i] = 0ULL; }
    }
    return r;
}
inline constexpr W4xN shl_c(W4xN a, int k, uint64_t m) noexcept { return {w2s::shl_c(a.a, k, m), w2s::shl_c(a.b, k, m)}; }
inline constexpr W4xN shr_c(W4xN a, int k, uint64_t m) noexcept { return {w2s::shr_c(a.a, k, m), w2s::shr_c(a.b, k, m)}; }
inline constexpr W4xN shl(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (b.b.v[i]) { r.a.v[i] = m; r.b.v[i] = m; }
        else if (b.a.v[i] >= 64) { r.a.v[i] = 0; r.b.v[i] = 0; }
        else { r.a.v[i] = (a.a.v[i] << b.a.v[i]) & m; r.b.v[i] = (a.b.v[i] << b.a.v[i]) & m; }
    }
    return r;
}
inline constexpr W4xN shr(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (b.b.v[i]) { r.a.v[i] = m; r.b.v[i] = m; }
        else if (b.a.v[i] >= 64) { r.a.v[i] = 0; r.b.v[i] = 0; }
        else { r.a.v[i] = ((a.a.v[i] & m) >> b.a.v[i]) & m; r.b.v[i] = ((a.b.v[i] & m) >> b.a.v[i]) & m; }
    }
    return r;
}
inline constexpr W4xN ashr(W4xN a, W4xN b, int w, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (b.b.v[i]) { r.a.v[i] = m; r.b.v[i] = m; }
        else {
            int k = b.a.v[i] >= 63 ? 63 : static_cast<int>(b.a.v[i]);
            r.a.v[i] = static_cast<uint64_t>(sext_u64(a.a.v[i], w) >> k) & m;
            r.b.v[i] = static_cast<uint64_t>(sext_u64(a.b.v[i], w) >> k) & m;
        }
    }
    return r;
}
inline constexpr W4xN eq(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t u = (a.b.v[i] | b.b.v[i]) & m;
        uint64_t neq = (((a.a.v[i] ^ b.a.v[i]) & ~u) & m) ? 1ULL : 0ULL;
        uint64_t eq_or_u = neq ^ 1ULL;
        r.a.v[i] = eq_or_u;
        r.b.v[i] = (u ? 1ULL : 0ULL) & eq_or_u;
    }
    return r;
}
inline constexpr W4xN case_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) r.a.v[i] = (((a.a.v[i] ^ b.a.v[i]) & m) == 0 && ((a.b.v[i] ^ b.b.v[i]) & m) == 0) ? 1ULL : 0ULL;
    return r;
}
inline constexpr W4xN casez_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t dc = (((~a.a.v[i]) & a.b.v[i]) | ((~b.a.v[i]) & b.b.v[i])) & m, cm = m & ~dc;
        r.a.v[i] = (((a.a.v[i] ^ b.a.v[i]) & cm) == 0 && ((a.b.v[i] ^ b.b.v[i]) & cm) == 0) ? 1ULL : 0ULL;
    }
    return r;
}
inline constexpr W4xN casex_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) { uint64_t cm = m & ~(a.b.v[i] | b.b.v[i]); r.a.v[i] = (((a.a.v[i] ^ b.a.v[i]) & cm) == 0) ? 1ULL : 0ULL; }
    return r;
}
inline constexpr W4xN wild_eq(W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t care = m & ~b.b.v[i], au = a.b.v[i] & care;
        uint64_t neq = (((a.a.v[i] ^ b.a.v[i]) & care) & ~au) ? 1ULL : 0ULL;
        uint64_t eq_or_u = neq ^ 1ULL;
        r.a.v[i] = eq_or_u;
        r.b.v[i] = (au ? 1ULL : 0ULL) & eq_or_u;
    }
    return r;
}
inline constexpr W4xN cmp(W4xN a, W4xN b, int op) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t unk = (a.b.v[i] | b.b.v[i]) ? 1ULL : 0ULL;
        bool hit = op == 0 ? (a.a.v[i] < b.a.v[i]) : op == 1 ? (a.a.v[i] <= b.a.v[i]) : op == 2 ? (a.a.v[i] > b.a.v[i]) : (a.a.v[i] >= b.a.v[i]);
        r.a.v[i] = (hit ? 1ULL : 0ULL) | unk;
        r.b.v[i] = unk;
    }
    return r;
}
inline constexpr W4xN scmp(W4xN a, W4xN b, int w, int op) noexcept {
    uint64_t m = mask_w(w);
    uint64_t flip = w > 0 ? (1ULL << (w - 1)) : 0ULL;
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t unk = (a.b.v[i] | b.b.v[i]) ? 1ULL : 0ULL;
        uint64_t x = (a.a.v[i] & m) ^ flip, y = (b.a.v[i] & m) ^ flip;
        bool hit = op == 0 ? (x < y) : op == 1 ? (x <= y) : op == 2 ? (x > y) : (x >= y);
        r.a.v[i] = (hit ? 1ULL : 0ULL) | unk;
        r.b.v[i] = unk;
    }
    return r;
}
inline constexpr W4xN cond(W4xN c, W4xN a, W4xN b, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t is1 = (c.a.v[i] & ~c.b.v[i]) ? ~0ULL : 0ULL;
        uint64_t is0 = ((c.a.v[i] | c.b.v[i]) == 0ULL) ? ~0ULL : 0ULL;
        uint64_t is_u = ~(is1 | is0);
        uint64_t aa = a.a.v[i] & m, ab = a.b.v[i] & m;
        uint64_t ba = b.a.v[i] & m, bb = b.b.v[i] & m;
        uint64_t diff = ((aa ^ ba) | (ab ^ bb)) & m;
        r.a.v[i] = (is1 & aa) | (is0 & ba) | (is_u & (aa | diff));
        r.b.v[i] = (is1 & ab) | (is0 & bb) | (is_u & (ab | diff));
    }
    return r;
}
inline constexpr W4xN concat(W4xN a, W4xN b, int bw, uint64_t bm) noexcept { return {w2s::concat(a.a, b.a, bw, bm), w2s::concat(a.b, b.b, bw, bm)}; }
inline constexpr W4xN sel_part_fast(W4xN a, int right, uint64_t m) noexcept { return {w2s::sel_part_fast(a.a, right, m), w2s::sel_part_fast(a.b, right, m)}; }
inline constexpr W4xN sel_part(W4xN a, int aw, int left, int right) noexcept {
    int n = left - right + 1; uint64_t m = mask_w(n);
    if (right >= aw) return W4xN::splat(m, m);
    uint64_t am = mask_w(std::min(aw - right, n)), oob = m & ~am;
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) { r.a.v[i] = ((a.a.v[i] >> right) & am) | oob; r.b.v[i] = ((a.b.v[i] >> right) & am) | oob; }
    return r;
}
inline constexpr W4xN sel_bit(W4xN a, int aw, W4xN idx) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (idx.b.v[i] || idx.a.v[i] >= static_cast<uint64_t>(aw)) { r.a.v[i] = 1; r.b.v[i] = 1; }
        else { r.a.v[i] = (a.a.v[i] >> idx.a.v[i]) & 1ULL; r.b.v[i] = (a.b.v[i] >> idx.a.v[i]) & 1ULL; }
    }
    return r;
}
inline constexpr W4xN sel_idx(W4xN a, int aw, W4xN b, int width, bool desc) noexcept {
    uint64_t wm = mask_w(width); W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (b.b.v[i]) { r.a.v[i] = wm; r.b.v[i] = wm; continue; }
        int64_t lo = desc ? (static_cast<int64_t>(b.a.v[i]) - (width - 1)) : static_cast<int64_t>(b.a.v[i]);
        int64_t src_lo = std::max<int64_t>(0, lo), src_hi = std::min<int64_t>(aw, lo + width);
        if (src_lo >= src_hi) { r.a.v[i] = wm; r.b.v[i] = wm; continue; }
        int count = static_cast<int>(src_hi - src_lo), dst_lo = static_cast<int>(src_lo - lo), s_lo = static_cast<int>(src_lo);
        uint64_t cm = mask_w(count), oob = wm & ~(cm << dst_lo);
        r.a.v[i] = (((a.a.v[i] >> s_lo) & cm) << dst_lo) | oob;
        r.b.v[i] = (((a.b.v[i] >> s_lo) & cm) << dst_lo) | oob;
    }
    return r;
}
inline constexpr W4xN dep_idx(W4xN before, int bw, W4xN b, int width, bool desc, W4xN val) noexcept {
    uint64_t wm = mask_w(width); W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        r.a.v[i] = before.a.v[i]; r.b.v[i] = before.b.v[i];
        if (b.b.v[i]) continue;
        int64_t lo = desc ? (static_cast<int64_t>(b.a.v[i]) - (width - 1)) : static_cast<int64_t>(b.a.v[i]);
        int64_t dst_lo = std::max<int64_t>(0, lo), dst_hi = std::min<int64_t>(bw, lo + width);
        if (dst_lo >= dst_hi) continue;
        int count = static_cast<int>(dst_hi - dst_lo), src_lo = static_cast<int>(dst_lo - lo), d_lo = static_cast<int>(dst_lo);
        uint64_t cm = mask_w(count), dm = cm << d_lo;
        r.a.v[i] = (r.a.v[i] & ~dm) | ((((val.a.v[i] & wm) >> src_lo) & cm) << d_lo);
        r.b.v[i] = (r.b.v[i] & ~dm) | ((((val.b.v[i] & wm) >> src_lo) & cm) << d_lo);
    }
    return r;
}
inline constexpr W4xN mem_idx(W4xN idx, int lower) noexcept {
    uint64_t lo = static_cast<uint64_t>(lower); W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (idx.b.v[i] || idx.a.v[i] < lo) { r.a.v[i] = 1; r.b.v[i] = 1; } else { r.a.v[i] = idx.a.v[i] - lo; r.b.v[i] = 0; }
    }
    return r;
}
inline constexpr W4xN red(W4xN a, uint64_t m, int op) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t u = a.b.v[i] & m, v = a.a.v[i] & ~u & m;
        if (op == 0 || op == 1) {
            if ((~(v | u) & m) != 0ULL) { r.a.v[i] = op == 1 ? 1ULL : 0ULL; r.b.v[i] = 0ULL; }
            else if (u) { r.a.v[i] = 1ULL; r.b.v[i] = 1ULL; }
            else { r.a.v[i] = op == 0 ? 1ULL : 0ULL; r.b.v[i] = 0ULL; }
        } else if (op == 2 || op == 3) {
            if (v) { r.a.v[i] = op == 2 ? 1ULL : 0ULL; r.b.v[i] = 0ULL; }
            else if (u) { r.a.v[i] = 1ULL; r.b.v[i] = 1ULL; }
            else { r.a.v[i] = op == 3 ? 1ULL : 0ULL; r.b.v[i] = 0ULL; }
        } else if (u) { r.a.v[i] = 1ULL; r.b.v[i] = 1ULL; }
        else { r.a.v[i] = (((std::popcount(v) & 1) != 0) ^ (op == 5)) ? 1ULL : 0ULL; r.b.v[i] = 0ULL; }
    }
    return r;
}
inline constexpr W4xN countones(W4xN a, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) r.a.v[i] = static_cast<uint64_t>(std::popcount(a.a.v[i] & ~a.b.v[i] & m)); return r; }
inline constexpr W4xN onehot(W4xN a, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) r.a.v[i] = std::has_single_bit(a.a.v[i] & ~a.b.v[i] & m) ? 1ULL : 0ULL; return r; }
inline constexpr W4xN onehot0(W4xN a, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) { uint64_t x = a.a.v[i] & ~a.b.v[i] & m; r.a.v[i] = (x & (x - 1ULL)) == 0ULL ? 1ULL : 0ULL; } return r; }
inline constexpr W4xN isunknown(W4xN a, uint64_t m) noexcept { W4xN r{}; for (int i = 0; i < kLanes; ++i) r.a.v[i] = (a.b.v[i] & m) ? 1ULL : 0ULL; return r; }
inline constexpr W4xN clog2(W4xN a, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        if (a.b.v[i] & m) r.a.v[i] = 0ULL;
        else { uint64_t x = a.a.v[i] & m; r.a.v[i] = x <= 1ULL ? 0ULL : static_cast<uint64_t>(std::bit_width(x - 1ULL)); }
    }
    return r;
}
inline constexpr W4xN resolve_pair(W4xN a, W4xN b, int nk, uint64_t m) noexcept {
    W4xN r{};
    for (int i = 0; i < kLanes; ++i) {
        uint64_t va = a.a.v[i] & ~a.b.v[i] & m, za = ~a.a.v[i] & a.b.v[i] & m, a0 = ~a.a.v[i] & ~a.b.v[i] & m;
        uint64_t vb = b.a.v[i] & ~b.b.v[i] & m, zb = ~b.a.v[i] & b.b.v[i] & m, b0 = ~b.a.v[i] & ~b.b.v[i] & m;
        uint64_t z_out = za & zb, v_out = 0, o0 = 0;
        if (nk == 1) { o0 = (a0 | b0) & m; v_out = (~o0) & ((va & (vb | zb)) | (za & vb)) & m; }
        else if (nk == 2) { v_out = (va | vb) & m; o0 = (~v_out) & ((a0 & (b0 | zb)) | (za & b0)) & m; }
        else { v_out = ((va & (vb | zb)) | (za & vb)) & m; o0 = ((a0 & (b0 | zb)) | (za & b0)) & m; }
        uint64_t x_out = ~(z_out | v_out | o0) & m;
        r.a.v[i] = (v_out | x_out) & m; r.b.v[i] = (x_out | z_out) & m;
    }
    return r;
}
inline constexpr W4xN resolve_finalize(W4xN acc, int nk, uint64_t m) noexcept {
    if (nk == 3) { W4xN r{}; for (int i = 0; i < kLanes; ++i) { r.a.v[i] = acc.a.v[i] & m; r.b.v[i] = (acc.a.v[i] & acc.b.v[i]) & m; } return r; }
    if (nk == 4) { W4xN r{}; for (int i = 0; i < kLanes; ++i) { r.a.v[i] = (acc.a.v[i] | acc.b.v[i]) & m; r.b.v[i] = (acc.a.v[i] & acc.b.v[i]) & m; } return r; }
    return acc;
}
#endif
} // namespace w4s

template <class Entry, size_t InlineCap = 16>
struct SimdMemLogStorage {
#if VELOSIM_SIMD_HAS_INPLACE_VECTOR
    std::inplace_vector<Entry, InlineCap> inline_entries;
#else
    Entry inline_entries[InlineCap]{};
    size_t inline_count = 0;
#endif
    std::vector<Entry> overflow;
    inline size_t size() const noexcept {
#if VELOSIM_SIMD_HAS_INPLACE_VECTOR
        return inline_entries.size() + overflow.size();
#else
        return inline_count + overflow.size();
#endif
    }
    inline const Entry& at(size_t i) const noexcept {
#if VELOSIM_SIMD_HAS_INPLACE_VECTOR
        return i < inline_entries.size() ? inline_entries[i] : overflow[i - inline_entries.size()];
#else
        return i < inline_count ? inline_entries[i] : overflow[i - inline_count];
#endif
    }
    inline void push_entry(const Entry& e) {
#if VELOSIM_SIMD_HAS_INPLACE_VECTOR
        if (inline_entries.try_push_back(e) == nullptr) [[unlikely]] overflow.push_back(e);
#else
        if (inline_count < InlineCap) [[likely]] inline_entries[inline_count++] = e;
        else overflow.push_back(e);
#endif
    }
    inline void clear() noexcept {
#if VELOSIM_SIMD_HAS_INPLACE_VECTOR
        inline_entries.clear();
#else
        inline_count = 0;
#endif
        if (!overflow.empty()) [[unlikely]] overflow.clear();
    }
};

struct SimdMemLog2 {
    struct Entry { int mem; Lane mask; Lane idx; Lane val; };
    SimdMemLogStorage<Entry> storage;
    inline size_t size() const noexcept { return storage.size(); }
    inline const Entry& at(size_t i) const noexcept { return storage.at(i); }
    inline void push(int mem_id, size_t depth, Lane active, Lane idx, Lane val) {
#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
        const Mask ok_m = (active.vec != Vec(0ULL)) && (idx.vec < Vec(static_cast<uint64_t>(depth)));
        if (mask_any(ok_m)) storage.push_entry({mem_id, Lane(vselect(ok_m, Vec(~0ULL), Vec(0ULL))), idx, val});
#else
        Lane ok{}; uint64_t any = 0;
        for (int i = 0; i < kLanes; ++i) {
            if (active.get(i) && static_cast<size_t>(idx.get(i)) < depth) { ok.set(i, 0xffffffffffffffffULL); any = 1; }
        }
        if (any) storage.push_entry({mem_id, ok, idx, val});
#endif
    }
    inline void clear() noexcept { storage.clear(); }
};

struct SimdMemLog4 {
    struct Entry { int mem; Lane mask; Lane idx; W4xN val; };
    SimdMemLogStorage<Entry> storage;
    inline size_t size() const noexcept { return storage.size(); }
    inline const Entry& at(size_t i) const noexcept { return storage.at(i); }
    inline void push(int mem_id, size_t depth, Lane active, W4xN idx, W4xN val) {
#if VELOSIM_SIMD_USE_STD_SIMD || VELOSIM_SIMD_USE_EXP_SIMD
        const Vec zero(0ULL);
        const Mask ok_m = (active.vec != zero) && (idx.b.vec == zero) && (idx.a.vec < Vec(static_cast<uint64_t>(depth)));
        if (mask_any(ok_m)) storage.push_entry({mem_id, Lane(vselect(ok_m, Vec(~0ULL), zero)), idx.a, val});
#else
        Lane ok{}; uint64_t any = 0;
        for (int i = 0; i < kLanes; ++i) {
            if (active.get(i) && idx.b.get(i) == 0ULL && static_cast<size_t>(idx.a.get(i)) < depth) { ok.set(i, 0xffffffffffffffffULL); any = 1; }
        }
        if (any) storage.push_entry({mem_id, ok, idx.a, val});
#endif
    }
    inline void clear() noexcept { storage.clear(); }
};

} // namespace velosim_simd
""";
    }
}
