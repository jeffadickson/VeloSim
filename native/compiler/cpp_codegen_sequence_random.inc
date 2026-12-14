    // The size domain can be shared with a scalar and other sequences.
    // Index -1 denotes the last element. All other keys are zero based.
    struct SequenceDomain {
        RandDomain length{0, 2147483647, false, {}, {}};
        RandDomain each;
        std::map<int64_t, RandDomain> indexed;
        Sig* length_field = nullptr;
        bool resize = false;
        bool distinct_ends = false;
        int64_t dst = -1, src = -1, offset = 0;
    };
    struct Domains {
        Node* invocation = nullptr; // Report unsupported shapes at the requesting call.
        std::unordered_map<Sig*, RandDomain> scalars;
        std::map<Arr*, SequenceDomain> arrays;
    };

    static RandDomain integral_domain(uint32_t width, bool sign) {
        const int64_t limit = int64_t{1} << (width - (sign ? 1 : 0));
        return {sign ? -limit : 0, limit - 1, sign, {}, {}};
    }

    static void intersect_domain(RandDomain& dst, const RandDomain& src) {
        dst.lo = std::max(dst.lo, src.lo);
        dst.hi = std::min(dst.hi, src.hi);
        dst.comparisons.insert(dst.comparisons.end(), src.comparisons.begin(), src.comparisons.end());
        dst.memberships.insert(dst.memberships.end(), src.memberships.begin(), src.memberships.end());
    }

    static bool integral_leaf(Node* v) {
        const auto t = v->object_type();
        return t == OT::ByteVar || t == OT::ShortIntVar || t == OT::IntVar ||
               t == OT::IntegerVar || t == OT::BitVar || t == OT::LogicVar;
    }

    static bool random_sequence(Node* v, Arr* a) {
        if (!a || a->static_prop || (a->akind != 1 && a->akind != 2) || !a->axes.empty() ||
            a->ew == 0 || a->ew > 32 || !v->get_field_bool("VpiIsRandomized")) return false;
        auto leaves = lst(v, "Variables");
        if (leaves.size()!=1 || !integral_leaf(leaves.front())) return false;
        for (auto* attr : lst(v, "Attributes"))
            if (attr->name() == "vfe.unbounded_sequence.1") return true;
        return false;
    }

    // Reject unknown or shadowed targets, including a base constraint
    // referring to a field hidden by a derived class.
    static Sig* scalar_target(Cls* scope, Cls* dynamic, const std::string& name) {
        auto* field = scope->find_field(name);
        if (!field || field->node->get_field_int("VpiRandType") != 2 ||
            field->w == 0 || field->w > 32 || field != dynamic->find_field(name)) return nullptr;
        return field;
    }

    static bool array_term(Node* op, Cls* scope, Cls* dynamic, Domains& domains,
                           RandDomain*& domain, int& hex_width) {
        auto args = lst(op, "Operands");
        auto* selector = args.front();
        auto parts = lst(selector, "Tf_call_args");
        if (parts.empty() || parts[0]->object_type()!=OT::RefObj) return false;
        auto* a = scope->find_arr_field(parts[0]->name());
        if (!a || dynamic->find_arr_field(parts[0]->name()) != a || !domains.arrays.contains(a)) return false;
        auto& seq = domains.arrays.at(a);
        const auto kind = selector->name();
        auto code = op->get_field_int("VpiOpType");
        if (kind == "vfe.array.each") {
            if (parts.size()==2) {
                auto width = interval_bound(parts[1]);
                if (!width || *width != a->ew || code != V::VpiInsideOp) return false;
                hex_width = static_cast<int>(*width);
            } else if (parts.size()!=1) return false;
            domain = &seq.each;
            return true;
        }
        if (kind == "vfe.array.size" && parts.size()==1) {
            seq.resize = true;
            if (args[1]->object_type()!=OT::RefObj) {
                domain = &seq.length;
                return true;
            }
            auto* f = scalar_target(scope, dynamic, args[1]->name());
            if (args.size()!=2 || code!=V::VpiEqOp || !f || (seq.length_field && seq.length_field!=f)) return false;
            seq.length_field = f;
            return true;
        }
        int64_t index = -1;
        if (kind == "vfe.array.at" && parts.size()==2) {
            auto sub = interval_bound(parts[1]);
            if (!sub) return false;
            index = *sub;
        } else if (kind != "vfe.array.last" || parts.size()!=1) return false;
        Node* other = args[1];
        if (other->object_type()==OT::Range || other->object_type()==OT::Constant) {
            domain = &seq.indexed.try_emplace(index, integral_domain(a->ew, a->esgn)).first->second;
            return true;
        }
        if (args.size()!=2) return false;
        int64_t offset = 0;
        if (other->object_type()==OT::Operation && other->get_field_int("VpiOpType")==V::VpiAddOp) {
            auto sum = lst(other, "Operands");
            if (sum.size()!=2) return false;
            auto value = interval_bound(sum[1]);
            if (!value) return false;
            offset = *value;
            other = sum[0];
        }
        if (other->object_type()!=OT::SysFuncCall) return false;
        auto ref = lst(other, "Tf_call_args");
        if (ref.empty() || ref[0]->object_type()!=OT::RefObj || ref[0]->name()!=parts[0]->name()) return false;
        if (code==V::VpiNeqOp && !offset && index==0 && ref.size()==1 && other->name()=="vfe.array.last") {
            seq.distinct_ends = true;
            return true;
        }
        // The modulo-2^32 offset is bijective, so an unrestricted
        // destination introduces no bias into the source distribution.
        if (index<0 || code!=V::VpiEqOp || a->ew!=32 || seq.dst>=0 ||
            other->name()!="vfe.array.at" || ref.size()!=2) return false;
        auto src = interval_bound(ref[1]);
        if (!src || *src==index) return false;
        seq.dst=index;
        seq.src=*src;
        seq.offset=offset;
        return true;
    }

    // Generate a uniform rank over disjoint intervals, optionally skipping
    // one legal value. This avoids a retry loop even for a two-value set.
    static std::string sequence_draw(const RandSet& set, const std::string& skip = {}) {
        if (set.empty()) return "0LL"; // only emitted in a zero-trip loop
        int64_t count = 0;
        for (auto [lo, hi] : set) count += hi - lo + 1;
        std::string code = "[&]() -> int64_t { auto _rank = std::uniform_int_distribution<int64_t>(0, " +
            std::to_string(count - (skip.empty() ? 1 : 2)) + "LL)(_rng); ";
        int64_t start = 0;
        if (!skip.empty()) {
            for (auto [lo, hi] : set) {
                code += "if (" + skip + " >= " + std::to_string(lo) + "LL && " + skip + " <= " +
                        std::to_string(hi) + "LL && _rank >= " + skip + " - " + std::to_string(lo-start) +
                        "LL) ++_rank; ";
                start += hi-lo+1;
            }
        }
        start = 0;
        for (auto [lo, hi] : set) {
            start += hi-lo+1;
            if (start<count) code += "if (_rank < " + std::to_string(start) + "LL) ";
            code += "return _rank + " + std::to_string(hi-start+1) + "LL; ";
        }
        return code + "}()";
    }

    static std::string predicates(const RandDomain& d, const std::string& value) {
        std::string result;
        for (const auto& set : d.memberships)
            result += "        if (!" + contains_value(set, value) + ") return false;\n";
        for (const auto& cmp : d.comparisons)
            result += "        if (!(" + value + " " + cmp + ")) return false;\n";
        return result;
    }

    // Normalize a copy for each call. A failed inline solve may not change
    // the class domain. Merge all size aliases before drawing any length.
    static bool shape_domains(Domains& d) {
        for (auto& [a, s] : d.arrays) {
            const auto all = allowed_intervals(s.each);
            if (all.empty()) s.length.hi = 0;
            for (auto& [idx, domain] : s.indexed) {
                intersect_domain(domain, s.each);
                s.length.lo = std::max<int64_t>(s.length.lo, idx<0 ? 1 : idx+1);
                if (allowed_intervals(domain).empty()) s.length.hi = -1;
            }
            if (s.distinct_ends) {
                if (s.indexed.contains(-1) || s.dst>=0) return false;
                s.length.lo = std::max<int64_t>(s.length.lo, 2);
                if (all.size()==1 && all[0].first==all[0].second) s.length.hi = -1;
            }
            if (s.dst>=0) {
                if (s.indexed.contains(s.dst) || s.indexed.contains(-1) ||
                    !s.each.memberships.empty() || !s.each.comparisons.empty()) return false;
                s.length.lo = std::max(s.length.lo, std::max(s.src,s.dst)+1);
            }
            if (auto* field = s.length_field) {
                auto& length = d.scalars.try_emplace(field,
                    integral_domain(field->w, field->node->get_field_bool("VpiSigned"))).first->second;
                intersect_domain(length, s.length);
            }
        }
        for (auto& [a, s] : d.arrays) {
            if (s.length_field) s.length = d.scalars.at(s.length_field);
            auto sizes = allowed_intervals(s.length);
            if (sizes.empty()) continue;
            // Do not manufacture an arbitrary bound on open-ended resizing.
            if (s.resize && sizes.back().second >= 2147483647) return false;
            if ((s.distinct_ends || s.indexed.contains(-1)) && !s.indexed.empty() &&
                s.indexed.rbegin()->first>=0 && sizes.front().first<=s.indexed.rbegin()->first+1) return false;
        }
        return true;
    }

    static void sequence_code(Arr* a, const SequenceDomain& s, std::string& check,
                              std::string& sample, std::string& verify, std::string& commit) {
        const auto enabled = "_rand_enabled_" + a->cpp, temp = "_next_" + a->cpp;
        const auto sizes = allowed_intervals(s.length), values = allowed_intervals(s.each);
        const auto size = "static_cast<int64_t>(" + a->cpp + ".size())";
        const auto length = "_len_" + a->cpp;
        const auto number = [](int64_t n) { return std::to_string(n) + "LL"; };
        const auto read = [&](const std::string& item) {
            return a->esgn ? "vsim_sext(" + item + ", " + std::to_string(a->ew) + ")" :
                             "static_cast<int64_t>(" + item + ")";
        };
        auto candidate = s.length_field ? "_next_" + s.length_field->cpp :
                         s.resize ? sequence_draw(sizes) : size;
        const auto fixed = s.resize ? "!" + enabled : std::string("true");
        check += "      if (" + fixed + " && !" + contains_value(sizes, size) + ") return false;\n";
        sample += "      const int64_t " + length + " = " + enabled + " ? " + candidate + " : " + size + ";\n"
                  "      decltype(" + a->cpp + ") " + temp + ";\n"
                  "      if (" + enabled + ") {\n"
                  "        " + temp + ".resize(static_cast<size_t>(" + length + "));\n";
        if (!values.empty()) {
            sample += "        for (int64_t _i=0; _i<" + length + "; ++_i) {\n";
            std::string draw = sequence_draw(values);
            for (const auto& [i, domain] : s.indexed)
                draw = "_i==" + (i<0 ? length+"-1" : number(i)) + " ? " +
                       sequence_draw(allowed_intervals(domain)) + " : " + draw;
            if (s.distinct_ends)
                draw = "_i==" + length + "-1 ? " + sequence_draw(values, read(temp+"[0]")) + " : " + draw;
            sample += "          " + temp + "[_i] = static_cast<uint64_t>(" + draw + ") & " +
                      lit(maskv(a->ew)) + ";\n        }\n";
            if (s.dst>=0)
                sample += "        " + temp + "[" + number(s.dst) + "] = static_cast<uint32_t>(" +
                          temp + "[" + number(s.src) + "] + " + number(s.offset) + ");\n";
        }
        sample += "      }\n";
        // Re-read the actual truncated candidate (or frozen storage), not
        // the rank or the pre-conversion intermediate used to generate it.
        verify += "      { const auto& _arr = " + enabled + " ? " + temp + " : " + a->cpp + ";\n"
                  "        const auto _size = static_cast<int64_t>(_arr.size());\n"
                  "        if (_size != " + length + ") return false;\n" + predicates(s.length, "_size");
        if (s.length_field)
            verify += "        if (_size != _next_" + s.length_field->cpp + ") return false;\n";
        const auto each = predicates(s.each, read("_item"));
        if (!each.empty()) verify += "        for (const auto& _item : _arr) {\n" + each + "        }\n";
        for (const auto& [i, domain] : s.indexed)
            verify += predicates(domain, read(i<0 ? "_arr.back()" : "_arr[" + number(i) + "]"));
        if (s.distinct_ends) verify += "        if (_arr.front() == _arr.back()) return false;\n";
        if (s.dst>=0)
            verify += "        if (_arr[" + number(s.dst) + "] != static_cast<uint32_t>(_arr[" +
                      number(s.src) + "] + " + number(s.offset) + ")) return false;\n";
        verify += "      }\n";
        commit += "      if (" + enabled + ") " + a->cpp + " = std::move(" + temp + ");\n";
    }
