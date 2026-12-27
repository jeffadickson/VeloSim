    // The size domain can be shared with a scalar and other sequences.
    // Index -1 denotes the last element. All other keys are zero based.
    struct Projection {
        std::string reduction, projection;
    };
    struct FoldPredicate {
        Projection left, right;
        int64_t limit = 0;
        std::string comparison;
    };
    struct SequenceDomain {
        RandDomain length{0, 2147483647, false, {}, {}};
        RandDomain each{};
        std::map<int64_t, RandDomain> indexed;
        // Inner lengths have their own domains, independent of element data.
        std::map<int64_t, RandDomain> row_lengths;
        // Keep conflicting equalities until verification, including aliases
        // produced by conversion to the declared key type.
        std::vector<std::pair<std::string,uint64_t>> map_pins;
        std::map<std::string,RandDomain> keyed;
        std::optional<std::array<uint32_t,3>> affine; // row, column, constant
        std::map<std::pair<uint32_t,uint32_t>,RandDomain> cells;
        bool grid=false;
        std::map<size_t,int64_t> gaps; // axis number -> positive predecessor spacing
        Sig* length_field = nullptr;
        Sig* floor_field = nullptr; // size >= field + strict, solved jointly
        bool strict = false;
        Sig* dividend = nullptr;
        int64_t divisor = 0, index_product = -1;
        std::set<int64_t> conditional_zero;
        Sig* subscript = nullptr;
        RandSet indices;
        RandSet enum_indices; // Only enabled index draws require a declared label.
        int64_t index_offset = 0;
        std::string reduction, location;
        std::vector<FoldPredicate> predicates;
        int64_t index_scale = -1, occurrences = -1;
        bool unique_others = false, masked = false, mask_and = false;
        uint64_t mask_bits = 0, mask_goal = 0;
        bool reads_value = false;
        Sig* result = nullptr;
        uint64_t constant = 0;
        bool nonzero = false;
        bool resize = false;
        bool distinct_ends = false;
        std::vector<int64_t> distinct; // Physical offsets for one explicit unique group.
        bool whole_unique=false, enum_elements=false; // Sample legal enum ranks, never raw encodings.
        int64_t dst = -1, src = -1, offset = 0;
    };
    // Wide elements have no int64 interval representation. Keep equality
    // obligations in source order, including conflicting duplicates.
    using WidePins = std::vector<std::pair<int64_t, int64_t>>;
    static void wide_sequence_code(Arr* a, const WidePins& pins, std::string& check,
                                   std::string& sample, std::string& verify, std::string& commit) {
        const auto enabled = "_rand_enabled_" + a->cpp;
        const auto tmp = "_next_" + a->cpp;
        const auto type = stype(a->ew);
        std::map<int64_t, int64_t> assigned;
        for (const auto& [index, value] : pins) {
            auto [it, inserted] = assigned.emplace(index, value);
            if (!inserted && it->second != value) check += "      return false;\n";
            const auto sub = std::to_string(index);
            const auto required = type + "::from_u64(" + std::to_string(value) + "ULL)";
            check += "      if (" + a->cpp + ".size() <= " + sub + " || (!" + enabled +
                     " && !(" + a->cpp + "[" + sub + "] == " + required + "))) return false;\n";
            verify += "      if (!(" + tmp + "[" + sub + "] == " + required + ")) return false;\n";
        }
        // Retain the current sequence size. Draw each free bit from the
        // object's replayable engine, then mask unused bits in the high limb.
        sample += "      auto " + tmp + " = " + a->cpp + ";\n"
                  "      if (" + enabled + ") for (size_t _i=0; _i<" + tmp + ".size(); ++_i) {\n"
                  "        auto& _v = " + tmp + "[_i];\n";
        for (const auto& [index, value] : assigned)
            sample += "        if (_i==" + std::to_string(index) + ") { _v = " + type +
                      "::from_u64(" + std::to_string(value) + "ULL); continue; }\n";
        sample += "        for (unsigned _j=0; _j<" + type + "::Words; ++_j) _v.w[_j] = _rng();\n"
                  "        _v.norm();\n      }\n";
        commit += "      if (" + enabled + ") " + a->cpp + " = std::move(" + tmp + ");\n";
    }
    struct Weight {
        std::optional<int64_t> lo, hi; // static bounds enable early rejection
        std::optional<int64_t> literal_mass; // needed before clipping static support
        std::string low, high, weight;
        Sig* dependency = nullptr; // Positive scalar drawn once for the entire array.
        std::string alternate_mass; // Else arm of a common-support scalar dist.
        bool shared = false;
    };
    struct IntervalOrigin {
        Node* block;
        int64_t lo, hi;
    };
    // A pair of independent 32-bit entries with a modular sum or difference.
    struct MapEquation {
        Arr *lhs, *rhs;
        std::string left, right;
        uint32_t result;
        bool subtract;
    };
    struct Domains {
        // Shared equality operand followed by the two alternatives.
        std::array<Sig*,3> choice{};
        std::set<Sig*> wide_nonzero; // independently sampled unsigned packed fields
        // Calls retain the declaration and all argument dependencies.
        struct FunctionBound { int64_t op; Fn* method; std::vector<Sig*> args; };
        std::map<Sig*,std::vector<FunctionBound>> function_bounds;
        // A live lower bound changes the set of legal cyclic candidates.
        std::map<Sig*,Sig*> cycle_floor;
        std::vector<MapEquation> map_equations;
        // Unsigned state constraints retained until the call supplies its values.
        std::map<Sig*,std::vector<std::pair<int,std::string>>> unsigned_terms;
        bool ordered=false; // Distribution and solve-before factors are solved together.
        // Self-determined shift and optional enum implication for power-of-two alignments.
        Sig *address=nullptr,*amount=nullptr,*selector=nullptr;
        unsigned shift_literal=0;
        RandSet guard_labels;
        // Strict edges are normalized to (smaller, larger) at binding.
        std::vector<std::pair<Sig*,Sig*>> order;
        // A filtered inline block may compare a field to a signed caller
        // input or constant. Keep both the bound and strict direction.
        struct Bound { Sig* field; bool lower; std::string endpoint; };
        std::vector<Bound> order_bounds;
        // Retain the declared bound behind each diagnostic witness.
        std::unordered_map<Sig*,std::vector<IntervalOrigin>> origins;
        // Each equality pins a field to a caller value for this invocation.
        std::unordered_map<Sig*,std::vector<std::string>> captures;
        // Independent soft restrictions remain ordered until the hard
        // intersection (including inline literals) is complete.
        struct Preference { RandDomain domain; std::string checks; };
        std::map<Sig*,std::vector<Preference>> preferences;
        std::map<Sig*,RandSet> enum_values; // Shared by scalar and sequence-owned draws.
        std::string literal_checks; // Postconditions for width-aware scalar relations.
        Sig* distributed = nullptr;
        Sig* dist_guard = nullptr;
        std::vector<Sig*> foreach_gates; // Stable one-bit fields, all required.
        Arr* dist_array = nullptr;
        bool array_terms = false; // Separate element constraints require joint solving.
        std::vector<Weight> weights;
        std::map<Arr*, WidePins> wide;
        using Element=std::tuple<Node*,int64_t,Node*>;
        std::map<Element,std::set<Element>> precedence;
        Sig* ordered_field=nullptr;
        Arr* ordered_array=nullptr;
        int64_t match=0;
        RandDomain on_match{},otherwise{};
        std::vector<Node*> guards; // Branch predicates awaiting inline restrictions.
        std::map<Sig*,uint32_t> cleared;
        Node* invocation = nullptr; // Report unsupported shapes at the requesting call.
        std::unordered_map<Sig*, RandDomain> scalars;
        std::map<Arr*, SequenceDomain> arrays;
        std::optional<int64_t> slot; // A selected handle rather than all elements.
        Sig* increasing = nullptr; // Full strict order on one fixed sequence of handles.
        Arr* handles = nullptr; // Retain identities, append nulls when resized.
        std::vector<Arr*> peer_handles; // Same child type and one transaction across aliased sources.
        bool independent_wide=false; // Unrestricted unsigned bit vectors still need the limb sampler.
        std::optional<int64_t> handle_count;
        std::unordered_map<Sig*, RandDomain> projections; // Uniform foreach restrictions on scalar members.
        std::vector<std::pair<Sig*, Sig*>> solve_order;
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
        if (!a || a->static_prop || (a->akind < 0 || a->akind > 3) || a->bounded_queue ||
            a->ew == 0 || (a->ew>32 && a->ew<=64 && a->akind==3) ||
            (a->ew>64 && (a->akind==3 || (!a->akind && a->lo!=0))) ||
            !v->get_field_bool("VpiIsRandomized")) return false;
        auto leaves = lst(v, "Variables");
        auto record_leaf=[&](Node* leaf) {
            if (leaf->object_type()!=OT::StructVar || a->ew>64) return false;
            auto* type=unwrap_ts(ref1(leaf,"Typespec"));
            if (!type || type->object_type()!=OT::StructTypespec || lst(type,"Members").empty()) return false;
            for (auto* member:lst(type,"Members")) {
                auto* part=unwrap_ts(ref1(member,"Typespec"));
                if (!part || (part->object_type()!=OT::BitTypespec && part->object_type()!=OT::IntTypespec) ||
                    (!type->get_field_bool("VpiPacked") && !member->get_field_bool("VpiRandType"))) return false;
            }
            for (auto* tag:lst(v,"Attributes"))
                if (tag->name()=="vfe.record_sequence.1") return true;
            return false;
        };
        if (!a->axes.empty()) {
            // Nested storage is established by registration. Require the same
            // rank and a scalar leaf before accepting an outer length domain.
            const bool fixed_rows=!a->akind && a->lo==0 && a->left==0 && a->axes.size()==2 &&
                                  (a->axes[1].kind==V::VpiQueueArray || a->axes[1].kind==V::VpiDynamicArray);
            const bool mapped=a->akind==3 && !a->record_owner.empty() && a->axes.size()==2 &&
                              a->axes[1].kind==V::VpiStaticArray;
            if (a->axes.size()!=2 || a->ew>64 || (!fixed_rows && !mapped && a->akind!=1 && a->akind!=2) ||
                leaves.size()!=1 || leaves.front()->object_type()!=OT::ArrayVar) return false;
            auto inner = lst(leaves.front(),"Variables");
            return inner.size()==1 && (integral_leaf(inner.front()) || record_leaf(inner.front()));
        }
        if (!a->akind && leaves.size()==1 && record_leaf(leaves.front())) return true;
        const bool fixed_enum=!a->akind && a->ew<=32 && !a->esgn && leaves.size()==1 &&
            leaves.front()->object_type()==OT::EnumVar;
        if (leaves.size()!=1 || (!fixed_enum && !integral_leaf(leaves.front()))) return false;
        // Associative draws preserve every existing key. Do not treat a
        // map as a resizable, zero-based sequence.
        if (a->akind == 3)
            return !a->key_cls && !a->wildcard_key && !a->elem_cls && !a->elem_is_str &&
                   v->get_field_int("VpiArrayType") == V::VpiAssocArray;
        for (auto* attr : lst(v, "Attributes")) {
            if (a->akind && attr->name() == "vfe.unbounded_sequence.1") return true;
            if (!a->akind && attr->name()=="vfe.fixed_sequence.1" && a->depth>0) return true;
        }
        return false;
    }

    // Reject unknown or shadowed targets, including a base constraint
    // referring to a field hidden by a derived class.
    static Sig* scalar_target(Cls* scope, Cls* dynamic, const std::string& name, bool allow_cycle=false) {
        auto* field = scope->find_field(name);
        // A rand class handle selects a child draw, never a numeric domain.
        if (!field || field->vkind==3 || (field->node->get_field_int("VpiRandType") != 2 &&
            !(allow_cycle && field->node->get_field_int("VpiRandType")==3)) ||
            field->w == 0 || field->w > 32 || field != dynamic->find_field(name)) return nullptr;
        return field;
    }

    // Projected folds currently admit signed int expressions only. Carry
    // their bits as uint32_t so C++ overflow never changes SV arithmetic.
    static std::string iterator_word(Node* n, Arr* a, bool& reads_value, unsigned depth = 0) {
        if (!n || depth>48) return {};
        if (n->object_type()==OT::Constant) {
            auto v = interval_bound(n);
            return v ? std::to_string(*v)+"U" : "";
        }
        if (n->object_type()==OT::RefObj) {
            if (n->name()=="item.index") return "_index";
            if (n->name()!="item" || a->ew!=32 || !a->esgn) return {};
            reads_value = true;
            return "_word";
        }
        if (n->object_type()!=OT::Operation) return {};
        auto args = lst(n, "Operands");
        auto code = n->get_field_int("VpiOpType");
        if (code==V::VpiCastOp) {
            if (args.size()!=1 || args.front()->object_type()!=OT::RefObj || args.front()->name()!="item") return {};
            reads_value = true;
            // Storage holds the truncated pattern, while int' extends a
            // narrow signed operand from its original sign bit.
            if (a->esgn && a->ew<32)
                return "static_cast<uint32_t>(vsim_sext(_word,"+std::to_string(a->ew)+"))";
            return "_word";
        }
        if (code==V::VpiConditionOp) {
            if (args.size()!=3 || args[0]->object_type()!=OT::Operation) return {};
            auto condition = iterator_condition(args[0], a, reads_value, depth+1);
            auto yes = iterator_word(args[1], a, reads_value, depth+1);
            auto no = iterator_word(args[2], a, reads_value, depth+1);
            if (condition.empty() || yes.empty() || no.empty()) return {};
            return "("+condition+" ? "+yes+" : "+no+")";
        }
        if (args.size()!=2) return {};
        auto left = iterator_word(args[0], a, reads_value, depth+1);
        auto right = iterator_word(args[1], a, reads_value, depth+1);
        if (left.empty() || right.empty()) return {};
        std::string op;
        switch (code) {
            case V::VpiAddOp: op="+"; break;
            case V::VpiSubOp: op="-"; break;
            case V::VpiMultOp: op="*"; break;
            case V::VpiBitXorOp: op="^"; break;
            case V::VpiBitAndOp: op="&"; break;
            case V::VpiBitOrOp: op="|"; break;
            case V::VpiModOp:
                if (left!="_index" || !interval_bound(args[1]).value_or(0)) return {};
                op="%"; break;
            default: return {};
        }
        return "("+left+" "+op+" "+right+")";
    }

    static std::string comparison_symbol(int64_t code) {
        switch (code) {
            case V::VpiEqOp: return "==";
            case V::VpiNeqOp: return "!=";
            case V::VpiLtOp: return "<";
            case V::VpiGtOp: return ">";
            case V::VpiLeOp: return "<=";
            case V::VpiGeOp: return ">=";
            default: return {};
        }
    }

    // Logical expressions here are strictly predicate-valued. Do not
    // coerce their unsigned one-bit result into a signed arithmetic term.
    static std::string iterator_condition(Node* n, Arr* a, bool& reads, unsigned depth) {
        if (!n || depth>48 || n->object_type()!=OT::Operation) return {};
        auto args = lst(n, "Operands");
        if (args.size()!=2) return {};
        const auto op = n->get_field_int("VpiOpType");
        if (op==V::VpiLogAndOp || op==V::VpiLogOrOp) {
            auto left = iterator_condition(args[0], a, reads, depth+1);
            auto right = iterator_condition(args[1], a, reads, depth+1);
            if (left.empty() || right.empty()) return {};
            return "("+left+(op==V::VpiLogAndOp ? " && " : " || ")+right+")";
        }
        auto cmp = comparison_symbol(op);
        auto left = iterator_word(args[0], a, reads, depth+1);
        auto right = iterator_word(args[1], a, reads, depth+1);
        if (cmp.empty() || left.empty() || right.empty()) return {};
        return "(vsim_sext("+left+",32) "+cmp+" vsim_sext("+right+",32))";
    }

    // Sample from the existing element domains and test the entire fold.
    // Exhaustion of a bounded search cannot establish unsatisfiability.
    static std::string projected_value(const Projection& s, const std::string& data, bool reverse) {
        const auto& op = s.reduction;
        const std::string identity = op=="product" ? "1U" : op=="and" ? "~0U" : "0U";
        const std::string symbol = op=="sum" ? "+" : op=="product" ? "*" :
                                   op=="xor" ? "^" : op=="and" ? "&" : "|";
        return "[&]() { const auto& _data = "+data+"; uint32_t _fold = "+identity+";\n"
               "          for (size_t _j=0; _j<_data.size(); ++_j) {\n"
               "            const auto _index = static_cast<uint32_t>(" +
               std::string(reverse ? "_data.size()-1-_j" : "_j") + ");\n"
               "            const auto _word = static_cast<uint32_t>(_data[_index]);\n"
               "            _fold "+symbol+"= "+s.projection+";\n"
               "          }\n          return vsim_sext(_fold,32); }()";
    }

    // Each comparison is a predicate on the same candidate. Never
    // publish a draw satisfying just the last clause of a conjunction.
    static std::string projected_check(const SequenceDomain& s, const std::string& data, bool reverse) {
        std::string result;
        for (const auto& p : s.predicates) {
            if (!result.empty()) result += " && ";
            const auto rhs = p.right.reduction.empty() ? std::to_string(p.limit)+"LL" :
                             projected_value(p.right, data, reverse);
            result += "("+projected_value(p.left, data, reverse)+" "+p.comparison+" "+rhs+")";
        }
        return "("+result+")";
    }

    bool array_term(Node* op, Cls* scope, Cls* dynamic, Domains& domains,
                           RandDomain*& domain, int& hex_width) {
        auto args = lst(op, "Operands");
        auto* selector = args.front();
        auto parts = lst(selector, "Tf_call_args");
        if (parts.empty() || parts[0]->object_type()!=OT::RefObj) return false;
        if (selector->name()=="vfe.array.before") {
            if (parts.size()!=1 || args.size()!=2 || args[1]->object_type()!=OT::RefObj) return false;
            auto* first = scalar_target(scope,dynamic,parts[0]->name());
            auto* last = scalar_target(scope,dynamic,args[1]->name());
            if (!first || !last || first==last) return false;
            domains.solve_order.emplace_back(first,last);
            return true;
        }
        auto* a = scope->find_arr_field(parts[0]->name());
        if (!a || dynamic->find_arr_field(parts[0]->name()) != a) return false;
        if (auto it = domains.wide.find(a); it != domains.wide.end()) {
            if (selector->name() != "vfe.array.at" || parts.size() != 2 || args.size() != 2 ||
                op->get_field_int("VpiOpType") != V::VpiEqOp) return false;
            const auto index = interval_bound(parts[1]);
            const auto value = interval_bound(args[1]);
            if (!index || !value) return false;
            it->second.emplace_back(*index, *value);
            return true;
        }
        if (args.size()<2 || !args[1]) return false;
        if (a==domains.handles && selector->name()=="vfe.array.size" && parts.size()==1 &&
            args.size()==2 && op->get_field_int("VpiOpType")==V::VpiEqOp && !domains.handle_count &&
            (a->akind==1 || a->akind==2)) {
            auto count=interval_bound(args[1]);
            if (!count || *count<0 || *count>=2147483647LL) return false;
            domains.handle_count=*count;
            return true;
        }
        if (!domains.arrays.contains(a)) return false;
        auto& seq = domains.arrays.at(a);
        const auto kind = selector->name();
        auto code = op->get_field_int("VpiOpType");
        if (kind=="vfe.array.row_size") {
            if (a->axes.size()!=2 || a->axes[0].kind!=V::VpiDynamicArray ||
                a->axes[1].kind!=V::VpiDynamicArray || parts.size()!=2 || args.size()!=2 ||
                !interval_bound(args[1])) return false;
            auto index=interval_bound(parts[1]);
            if (!index || *index<0 || *index>=2147483647LL) return false;
            domain=&seq.row_lengths.try_emplace(*index,RandDomain{0,2147483647,false,{},{}}).first->second;
            return true;
        }
        if (!a->axes.empty() && kind!="vfe.array.size" &&
            !(kind=="vfe.array.each" && code==V::VpiInsideOp && parts.size()==1 && a->ew<=32)) return false;
        // An unguarded equality a[i]==a[i-k] (k>0) partitions a fixed
        // range into chains. Each chain starts outside the range. For
        // bit/int this read has the type's zero default, so induction
        // fixes every member. Retain other bounds and frozen checks.
        if (kind=="vfe.array.each" && code==V::VpiEqOp && parts.size()==1 && args.size()==2 &&
            args[1]->object_type()==OT::SysFuncCall && args[1]->name()=="vfe.array.previous") {
            auto prev=lst(args[1],"Tf_call_args");
            if (prev.size()!=2 || prev[0]->object_type()!=OT::RefObj || prev[0]->name()!=parts[0]->name() ||
                ref1(prev[0],"Actual_group") || ref1(parts[0],"Actual_group") ||
                a->akind || a->ew>32 || a->depth<=0 || a->fixed_axes.size()>1) return false;
            auto stride=interval_bound(prev[1]);
            if (!stride || *stride<=0 || a->lo<(-2147483648LL+*stride) || a->lo+a->depth-1>2147483647LL)
                return false;
            for (auto* v:lst(scope->node,"Variables")) if (v->name()==parts[0]->name()) {
                auto leaf=lst(v,"Variables");
                if (v->object_type()!=OT::ArrayVar || leaf.size()!=1 ||
                    (leaf.front()->object_type()!=OT::IntVar && leaf.front()->object_type()!=OT::BitVar))
                    return false;
                return restrict_interval(seq.each,op,0);
            }
            return false;
        }
        // Preserve the division and the conditional iterator. A guarded
        // subscript never imposes a minimum length on an empty sequence.
        if (kind=="vfe.array.size_div") {
            if ((a->akind!=1 && a->akind!=2) || parts.size()!=2 || code!=V::VpiEqOp ||
                args.size()!=2 || args[1]->object_type()!=OT::RefObj || seq.dividend) return false;
            auto divisor=interval_bound(parts[1]);
            auto* f=scalar_target(scope,dynamic,args[1]->name());
            if (!divisor || *divisor<1 || !f || f->node->object_type()!=OT::IntVar || !f->sgn) return false;
            seq.dividend=f;
            seq.divisor=*divisor;
            seq.resize=true;
            return true;
        }
        if (kind=="vfe.array.when_index" || kind=="vfe.array.index_product") {
            if (code!=V::VpiEqOp || args.size()!=2 || (!a->akind && a->lo!=0)) return false;
            auto value=interval_bound(args[1]);
            if (!value || *value<0) return false;
            if (kind=="vfe.array.index_product") {
                if (parts.size()!=1 || seq.index_product>=0 || a->ew!=32) return false;
                seq.index_product=*value;
            } else {
                if (parts.size()!=2 || *value) return false;
                auto pos=interval_bound(parts[1]);
                if (!pos || *pos<0) return false;
                seq.conditional_zero.insert(*pos);
            }
            return true;
        }
        // Full-width raw draws have no signed int64 interval domain.
        if (a->ew>32 && kind!="vfe.array.size") return false;
        if (kind=="vfe.array.key" || kind=="vfe.array.key_sum" || kind=="vfe.array.key_diff") {
            auto valid=[&](Arr* arr,Node* key) {
                return arr && arr->akind==3 && arr->esgn && arr->ew==32 && key &&
                    key->object_type()==OT::Constant &&
                    (arr->assoc_str_key ? key->get_field_string("VpiValue").starts_with("STRING:") :
                     arr->key_width && key->get_field_int("VpiSize")==arr->key_width && parse_const(key).ok);
            };
            if (parts.size()<2 || !valid(a,parts[1])) return false;
            auto left=array_key(a,parts[1]);
            if (kind=="vfe.array.key") {
                if (parts.size()!=2) return false;
                domain=&seq.keyed.try_emplace(left,integral_domain(32,true)).first->second;
                return true;
            }
            if (code!=V::VpiEqOp || args.size()!=2 || parts.size()!=4 ||
                !parts[2] || parts[2]->object_type()!=OT::RefObj) return false;
            auto* b=scope->find_arr_field(parts[2]->name());
            auto target=interval_bound(args[1]);
            if (!target || !valid(b,parts[3]) || !domains.arrays.contains(b) ||
                dynamic->find_arr_field(parts[2]->name())!=b) return false;
            auto right=array_key(b,parts[3]);
            if (a==b && left==right) return false;
            for (const auto& prev:domains.map_equations)
                if (prev.lhs==a || prev.rhs==a || prev.lhs==b || prev.rhs==b) return false;
            domains.map_equations.push_back({a,b,left,right,static_cast<uint32_t>(*target),kind=="vfe.array.key_diff"});
            return true;
        }
        if (kind=="vfe.array.map_pin") {
            if (a->akind!=3 || parts.size()!=2 || args.size()!=2 || code!=V::VpiEqOp ||
                !parts[1] || parts[1]->object_type()!=OT::Constant ||
                !args[1] || args[1]->object_type()!=OT::Constant ||
                args[1]->get_field_int("VpiSize")!=a->ew ||
                (parts[1]->get_field_string("VpiValue").starts_with("STRING:"))!=a->assoc_str_key ||
                (!a->assoc_str_key && (!a->key_width || parts[1]->get_field_int("VpiSize")!=a->key_width)))
                return false;
            const auto value=parse_const(args[1]);
            if (!value.ok || value.words.empty() || a->ew>32) return false;
            seq.map_pins.emplace_back(array_key(a,parts[1]),value.v() & maskv(a->ew));
            return true;
        }
        if (a->akind == 3 && kind != "vfe.array.size" && kind != "vfe.array.each") return false;
        if (seq.subscript && kind!="vfe.array.each") return false;
        if (kind=="vfe.array.select") {
            if (parts.size()!=2 || parts[1]->object_type()!=OT::RefObj || args.size()!=2 ||
                code!=V::VpiEqOp || seq.result || !seq.reduction.empty()) return false;
            auto* idx = scalar_target(scope,dynamic,parts[1]->name());
            if (!idx) return false;
            seq.subscript = idx;
            seq.location = cstr(op->file)+":"+std::to_string(op->line_no);
            if (args[1]->object_type()==OT::RefObj) {
                auto* out = scalar_target(scope,dynamic,args[1]->name());
                if (!out || out==idx || out->w!=a->ew) return false;
                seq.result = out;
                return true;
            }
            if (args[1]->object_type()!=OT::Operation || args[1]->get_field_int("VpiOpType")!=V::VpiAddOp ||
                idx->w!=32 || !idx->node->get_field_bool("VpiSigned") || a->ew!=32 || !a->esgn) return false;
            auto add = lst(args[1],"Operands");
            if (add.size()!=2 || add[0]->object_type()!=OT::RefObj || add[0]->name()!=parts[1]->name()) return false;
            auto step = interval_bound(add[1]);
            if (!step || *step<=0 || *step>2147483647) return false;
            seq.index_offset = *step;
            return true;
        }
        if (kind=="vfe.array.count" || kind=="vfe.array.unique_except") {
            if (parts.size()!=2 || parts[1]->object_type()!=OT::RefObj || args.size()!=2 ||
                a->akind || code!=V::VpiEqOp || !seq.reduction.empty()) return false;
            auto* field = scalar_target(scope,dynamic,parts[1]->name());
            auto count = interval_bound(args[1]);
            if (!field || field->w!=a->ew || (seq.result && seq.result!=field) || !count) return false;
            if (kind=="vfe.array.count") {
                if (seq.occurrences>=0 || !*count) return false;
                seq.occurrences = *count;
            } else {
                if (*count!=1 || seq.unique_others) return false;
                seq.unique_others = true;
            }
            seq.result = field;
            return true;
        }
        if (kind=="vfe.array.nonzero" || kind=="vfe.array.nonzero_product" ||
            kind=="vfe.array.mask.and" || kind=="vfe.array.mask.or") {
            if (args.size()!=2 || !seq.reduction.empty() || a->esgn || a->ew>31) return false;
            auto limit = interval_bound(args[1]);
            auto cmp = comparison_symbol(code);
            if (!limit || cmp.empty()) return false;
            uint64_t bits = maskv(a->ew);
            if (parts.size()==3) {
                auto width = interval_bound(parts[1]), mask = interval_bound(parts[2]);
                if (width!=a->ew || !mask || static_cast<uint64_t>(*mask)>bits) return false;
                bits = *mask;
            } else if (parts.size()!=1 || kind.starts_with("vfe.array.mask.")) return false;
            FoldPredicate p;
            p.limit = *limit;
            p.comparison = cmp;
            auto masked = "(_word & "+std::to_string(bits)+"U)";
            if (kind=="vfe.array.nonzero") p.left = {"sum","("+masked+" != 0U ? 1U : 0U)"};
            else if (kind=="vfe.array.nonzero_product") {
                if (parts.size()!=1) return false;
                p.left = {"product","(_word ? _word : 1U)"};
            } else {
                if (code!=V::VpiEqOp || seq.masked || static_cast<uint64_t>(*limit)>maskv(a->ew)) return false;
                seq.masked = true;
                seq.mask_bits = bits;
                seq.mask_goal = *limit;
                seq.mask_and = kind=="vfe.array.mask.and";
                p.left = {seq.mask_and ? "and" : "or", masked};
            }
            if (seq.predicates.empty()) seq.location = cstr(op->file)+":"+std::to_string(op->line_no);
            seq.reads_value = true;
            seq.predicates.push_back(std::move(p));
            return true;
        }
        if (kind=="vfe.array.each_scaled") {
            if (parts.size()!=1 || args.size()!=2 || code!=V::VpiInsideOp ||
                args[1]->object_type()!=OT::Range || seq.index_scale>=0) return false;
            auto scale = interval_bound(ref1(args[1],"Right_expr"));
            if (!scale || interval_bound(ref1(args[1],"Left_expr"))!=0) return false;
            seq.index_scale = *scale;
            return true;
        }
        if (kind.starts_with("vfe.array.index.")) {
            if (args.size()!=2 || !seq.reduction.empty()) return false;
            auto projection = [&](Node* node, Projection& out) {
                if (node->object_type()!=OT::SysFuncCall || !node->name().starts_with("vfe.array.index.")) return false;
                auto operands = lst(node, "Tf_call_args");
                if (operands.size()!=2 || operands[0]->object_type()!=OT::RefObj ||
                    operands[0]->name()!=parts[0]->name()) return false;
                out.reduction = node->name().substr(16);
                const auto& name = out.reduction;
                if (name!="sum" && name!="product" && name!="and" && name!="or" && name!="xor") return false;
                // For narrow unsigned XOR, the zero-extended fold is
                // identical to the original width and remains nonnegative.
                if (name=="xor" && a->ew<32 && !a->esgn && operands[1]->object_type()==OT::RefObj &&
                    operands[1]->name()=="item") {
                    out.projection = "_word";
                    seq.reads_value = true;
                } else out.projection = iterator_word(operands[1], a, seq.reads_value);
                return !out.projection.empty();
            };
            FoldPredicate p;
            p.comparison = comparison_symbol(code);
            if (p.comparison.empty() || !projection(selector,p.left)) return false;
            if (auto limit = interval_bound(args[1])) p.limit = *limit;
            else if (args[1]->object_type()==OT::Operation && args[1]->get_field_int("VpiOpType")==V::VpiSubOp) {
                auto sub = lst(args[1],"Operands");
                if (sub.size()!=2 || interval_bound(sub[0])!=0) return false;
                auto magnitude = interval_bound(sub[1]);
                if (!magnitude) return false;
                p.limit = -*magnitude;
            } else if (!projection(args[1],p.right)) return false;
            if (seq.predicates.empty()) seq.location = cstr(op->file)+":"+std::to_string(op->line_no);
            seq.predicates.push_back(std::move(p));
            return true;
        }
        if (kind=="vfe.array.sum" || kind=="vfe.array.xor" || kind=="vfe.array.and" ||
            kind=="vfe.array.or" || kind=="vfe.array.product") {
            if (parts.size()!=1 || args.size()!=2 || !seq.reduction.empty()) return false;
            seq.reduction = kind.substr(10);
            if (args[1]->object_type()==OT::RefObj) {
                auto* f = scalar_target(scope, dynamic, args[1]->name());
                if (!f || f->w!=a->ew || code!=V::VpiEqOp) return false;
                seq.result = f;
            } else {
                auto value = interval_bound(args[1]);
                if (!value || static_cast<uint64_t>(*value)>maskv(a->ew)) return false;
                seq.constant = *value;
                seq.nonzero = code==V::VpiNeqOp && !*value && seq.reduction=="or";
                if (!seq.nonzero && code!=V::VpiEqOp) return false;
                if (a->esgn && *value >= (int64_t{1} << (a->ew-1))) return false;
            }
            return true;
        }
        if (kind == "vfe.array.each") {
            if (parts.size()==2) {
                auto width = interval_bound(parts[1]);
                if (!width || *width != a->ew || code != V::VpiInsideOp) return false;
                hex_width = static_cast<int>(*width);
            } else if (parts.size()!=1) return false;
            domain = &seq.each;
            return true;
        }
        if (!a->akind) return false; // Fixed axes support only index-independent predicates.
        if (kind == "vfe.array.size" && parts.size()==1) {
            seq.resize = a->akind != 3;
            if (args[1]->object_type()!=OT::RefObj) {
                domain = &seq.length;
                return true;
            }
            auto* f = scalar_target(scope, dynamic, args[1]->name());
            if (args.size()==2 && (code==V::VpiGeOp || code==V::VpiGtOp) &&
                f && !seq.floor_field && f->node->object_type()==OT::IntVar && f->sgn && f->w==32 &&
                !f->static_prop && (a->akind==1 || a->akind==2)) {
                seq.floor_field=f;
                seq.strict=code==V::VpiGtOp;
                domains.scalars.try_emplace(f,integral_domain(32,true));
                return true;
            }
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
            // An empty value set can still satisfy foreach over nonempty
            // outer arrays if every retained row has zero elements.
            if (all.empty() && a->axes.empty()) s.length.hi = 0;
            for (auto& [key, domain] : s.keyed)
                intersect_domain(domain,s.each);
            for (const auto& eq:d.map_equations) {
                if (a!=eq.lhs && a!=eq.rhs) continue;
                // The inverse below assumes an unconstrained full-width
                // operand. Do not claim that it solves coupled restrictions.
                if (!s.keyed.empty() || !s.map_pins.empty() ||
                    !s.each.memberships.empty() || !s.each.comparisons.empty()) return false;
            }
            for (const auto& [idx, domain]:s.row_lengths) {
                if (s.affine || !s.cells.empty() || all.empty()) return false;
                const auto rows=allowed_intervals(domain);
                if (rows.empty()) s.length.hi=-1;
                else {
                    // Reading a missing dynamic row yields an empty array.
                    // Only a predicate excluding zero requires that row.
                    if (rows.front().first>0) s.length.lo=std::max(s.length.lo,idx+1);
                    if (rows.back().second>=2147483647) return false;
                }
            }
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
        // The only modeled solve order is a free index before its readback.
        for (auto [first,last] : d.solve_order)
            if (std::none_of(d.arrays.begin(),d.arrays.end(),[&](const auto& pair) {
                return pair.second.subscript==first && pair.second.result==last;
            })) return false;
        std::unordered_set<Sig*> outputs;
        for (auto& [a, s] : d.arrays) {
            if (!a->akind) {
                // A contradictory foreach domain permits only an empty
                // array. Intersect with the fixed depth, never overwrite it.
                s.length.lo = std::max<int64_t>(s.length.lo, a->depth);
                s.length.hi = std::min<int64_t>(s.length.hi, a->depth);
            }
            if (auto* floor=s.floor_field) {
                if (s.length_field || s.dividend || s.result || s.subscript || !s.reduction.empty() ||
                    !d.order.empty() || !d.order_bounds.empty() || !outputs.insert(floor).second ||
                    !d.solve_order.empty() || !d.unsigned_terms.empty() || d.ordered ||
                    !d.preferences.empty() || !d.function_bounds.empty() || !d.captures.empty() ||
                    allowed_intervals(d.scalars.at(floor)).size()>1 || allowed_intervals(s.length).size()>1)
                    return false;
                for (const auto& [other,domain]:d.arrays)
                    if (domain.length_field==floor || domain.dividend==floor || domain.result==floor ||
                        domain.subscript==floor) return false;
            }
            if ((s.affine || !s.cells.empty()) &&
                (s.grid || s.resize || s.length_field || s.floor_field || s.dividend || s.result || s.subscript ||
                 !s.length.comparisons.empty() || !s.length.memberships.empty() || s.whole_unique ||
                 !s.each.memberships.empty() || !s.each.comparisons.empty() || !s.indexed.empty() ||
                 !s.reduction.empty() || !s.predicates.empty() || s.index_product>=0 || s.index_scale>=0 ||
                 !s.conditional_zero.empty() || s.dst>=0 || !s.distinct.empty() || s.distinct_ends ||
                 s.occurrences>=0 || s.masked || a==d.dist_array)) return false;
            if (s.grid) {
                if (a->akind || a->depth<1 || s.whole_unique || !s.each.memberships.empty() ||
                    !s.indexed.empty() || s.result || s.subscript || !s.reduction.empty() ||
                    s.index_product>=0 || !s.conditional_zero.empty() || s.dst>=0 ||
                    !s.distinct.empty() || s.distinct_ends || s.occurrences>=0 || s.masked) return false;
                int64_t span=0;
                size_t volume=1;
                for (auto [axis,gap]:s.gaps) {
                    const auto count=a->fixed_axes[axis].second;
                    // A wrapping packed addition is not a monotone edge.
                    if (count>4/volume || s.each.hi+gap-1>static_cast<int64_t>(maskv(a->ew))) return false;
                    volume*=count;
                    span+=gap*static_cast<int64_t>(count-1);
                }
                if (s.each.hi-s.each.lo<span) s.length.hi=-1;
            }
            if (s.dividend) {
                // Draw a bounded nonnegative int first. Only contiguous
                // domains have the inverse used for frozen arrays below.
                auto it=d.scalars.find(s.dividend);
                if (d.preferences.contains(s.dividend) || d.enum_values.contains(s.dividend) ||
                    it==d.scalars.end() || s.length_field || s.length.lo!=0 || s.length.hi!=2147483647 ||
                    !s.length.memberships.empty() || !s.length.comparisons.empty() ||
                    !outputs.insert(s.dividend).second || !d.order.empty()) return false;
                auto spans=allowed_intervals(it->second);
                if (spans.empty()) s.length.hi=-1;
                else {
                    if (spans.size()!=1 || spans[0].first<0 || spans[0].second==2147483647) return false;
                    s.length.lo=spans[0].first/s.divisor;
                    s.length.hi=spans[0].second/s.divisor;
                }
                for (auto& entry:d.arrays) if (entry.second.length_field==s.dividend) return false;
            }
            if (s.index_product>=0 || !s.conditional_zero.empty()) {
                if ((s.index_product>=0 && !s.conditional_zero.empty()) ||
                    s.subscript || s.occurrences>=0 || s.unique_others || s.masked || s.index_scale>=0 ||
                    !s.distinct.empty() || !s.indexed.empty() || s.distinct_ends || s.dst>=0 || !s.predicates.empty() ||
                    !s.reduction.empty() || !s.each.memberships.empty() || !s.each.comparisons.empty()) return false;
            }
            if (s.length_field) s.length = d.scalars.at(s.length_field);
            auto sizes = allowed_intervals(s.length);
            if (auto* idx = s.subscript) {
                if ((!a->akind && a->lo!=0) || s.resize || s.distinct_ends || s.dst>=0 ||
                    !s.indexed.empty() || !s.predicates.empty() || s.index_scale>=0 ||
                    !outputs.insert(idx).second || (s.result && (d.scalars.contains(s.result) ||
                    !outputs.insert(s.result).second))) return false;
                for (const auto& entry : d.arrays)
                    if (entry.second.length_field==idx) return false;
                auto bounds = d.scalars.try_emplace(idx,
                    integral_domain(idx->w,idx->node->get_field_bool("VpiSigned"))).first;
                s.indices = allowed_intervals(bounds->second);
                if (auto it=d.enum_values.find(idx); it!=d.enum_values.end())
                    s.enum_indices=it->second;
                if (s.indices.empty() || allowed_intervals(s.each).empty()) s.length.hi=-1;
                else if (s.indices.front().first<0 || s.indices.back().second>2147483647-s.index_offset ||
                         (!a->akind && s.indices.back().second>=a->depth)) return false;
            }
            if (s.enum_elements && !s.whole_unique) return false;
            if (!s.distinct.empty()) {
                // With whole-array uniqueness all elements share the same
                // bounds. Selected sparse groups still need unrestricted bits.
                // Do not overwrite an independently constrained selection.
                if (s.subscript || s.occurrences>=0 || s.unique_others || s.masked || s.index_scale>=0 ||
                    !s.indexed.empty() || s.distinct_ends || s.dst>=0 || !s.predicates.empty() ||
                    !s.reduction.empty() || (!s.whole_unique &&
                    (!s.each.memberships.empty() || !s.each.comparisons.empty()))) return false;
                uint64_t choices=0;
                for (auto [lo,hi]:allowed_intervals(s.each)) choices+=hi-lo+1;
                if (s.distinct.size()>choices ||
                    std::set<int64_t>(s.distinct.begin(),s.distinct.end()).size()!=s.distinct.size()) s.length.hi=-1;
            }
            if (s.occurrences>=0 || s.unique_others) {
                if (s.occurrences<=0 || !s.result || a->akind || !s.predicates.empty() ||
                    s.index_scale>=0 || !s.reduction.empty() || !s.each.comparisons.empty() ||
                    !s.each.memberships.empty() || d.scalars.contains(s.result) ||
                    !outputs.insert(s.result).second) return false;
                if (s.occurrences>a->depth || (s.unique_others &&
                    static_cast<uint64_t>(a->depth-s.occurrences)>maskv(a->ew))) s.length.hi=-1;
            }
            if (s.masked) {
                if (!s.each.memberships.empty() || !s.each.comparisons.empty()) return false;
                if (s.mask_goal & ~s.mask_bits) s.length.hi=-1;
            }
            if (s.index_scale>=0) {
                // Generate directly from each [0:i*k] range. Exclude
                // overflowing bounds and intersections not yet modeled.
                if (a->akind || a->lo!=0 || a->ew!=32 || !a->esgn ||
                    !s.each.memberships.empty() || !s.each.comparisons.empty() ||
                    (s.index_scale && a->depth-1>2147483647/s.index_scale)) return false;
            }
            if (!s.predicates.empty() || s.index_scale>=0) {
                if (!s.reduction.empty()) return false;
                // A variable length would couple feasibility to another draw.
                // Only zero-based fixed axes or a single known length qualify.
                if (!s.indexed.empty() || s.distinct_ends || s.dst>=0 ||
                    (!a->akind && a->lo!=0) || (a->akind && !s.resize) ||
                    (!sizes.empty() && (sizes.size()!=1 || sizes.front().first<1 ||
                      sizes.front().first!=sizes.front().second))) return false;
            } else if (!s.reduction.empty()) {
                // A constrained result or a second writer would require
                // solving a coupled system rather than a single fold.
                if (s.result && (d.scalars.contains(s.result) || !outputs.insert(s.result).second)) return false;
                if (!s.indexed.empty() || s.distinct_ends || s.dst>=0 ||
                    !s.each.memberships.empty() || !s.each.comparisons.empty() ||
                    (a->akind && !s.resize) || (!sizes.empty() && sizes.front().first<1)) return false;
            }
            if (sizes.empty()) continue;
            // Do not manufacture an arbitrary bound on open-ended resizing.
            if (s.resize && sizes.back().second >= 2147483647) {
                // A shared map cardinality supplies a concrete runtime bound.
                if (!s.length_field || std::none_of(d.arrays.begin(), d.arrays.end(), [&](const auto& pair) {
                    return pair.first->akind == 3 && pair.second.length_field == s.length_field;
                })) return false;
            }
            if ((s.distinct_ends || s.indexed.contains(-1)) && !s.indexed.empty() &&
                s.indexed.rbegin()->first>=0 && sizes.front().first<=s.indexed.rbegin()->first+1) return false;
        }
        return true;
    }

    // Satisfy one unfiltered reduction on a positive-length array.
    // With a free result, reduce the independently sampled elements.
    // With a fixed target, construct a witness in storage width. This
    // path guarantees satisfaction, not uniform conditional sampling.
    static void reduction_code(Arr* a, const SequenceDomain& s, std::string& sample, std::string& verify) {
        const auto& op = s.reduction;
        const auto tmp = "_next_" + a->cpp;
        const auto enabled = "_rand_enabled_" + a->cpp;
        const auto mask = lit(maskv(a->ew));
        const auto output = s.result ? "_next_" + s.result->cpp : lit(s.constant);
        const auto locked = s.result ? "!_rand_enabled_" + s.result->cpp : std::string("true");
        const std::string identity = op=="product" ? "1ULL" : op=="and" ? mask : "0ULL";
        const std::string symbol = op=="sum" ? "+" : op=="product" ? "*" :
                                   op=="and" ? "&" : op=="or" ? "|" : "^";
        const auto fold = [&](const std::string& seq, const std::string& name, bool reverse) {
            const std::string iter = reverse ? "r" : "";
            return "        uint64_t " + name + " = " + identity + ";\n"
                   "        for (auto _it = " + seq + "." + iter + "begin(); _it != " + seq +
                   "." + iter + "end(); ++_it) " + name + " = (" + name + " " + symbol + " *_it) & " + mask + ";\n";
        };
        sample += "      if (" + enabled + " && " + locked + ") {\n"
                  "        auto& _data = " + tmp + ";\n";
        if (s.nonzero) {
            sample += fold("_data", "_bits", false);
            sample += "        if (!_bits) _data.back() = std::uniform_int_distribution<uint64_t>(1, " + mask + ")(_rng);\n";
        } else {
            sample += "        const uint64_t _goal = " + output + ";\n";
            if (op=="and" || op=="or") {
                // No element may set a forbidden OR bit or clear a
                // required AND bit. The final element enforces equality.
                sample += "        for (auto& _x : _data) _x " + std::string(op=="and" ? "|=" : "&=") +
                          " _goal;\n        _data.back() = _goal;\n";
            } else {
                sample += "        uint64_t _prefix = " + identity + ";\n"
                          "        for (size_t _j=0; _j+1<_data.size(); ++_j) {\n";
                if (op=="product") sample += "          _data[_j] |= 1;\n";
                sample += "          _prefix = (_prefix " + symbol + " _data[_j]) & " + mask + ";\n        }\n";
                if (op=="product") {
                    // An odd prefix is invertible modulo 2^w. Each
                    // Newton step doubles the correct low bits (w <= 32).
                    sample += "        uint64_t _inv=1;\n"
                              "        for (unsigned _k=0; _k<5; ++_k) _inv *= 2ULL - _prefix*_inv;\n"
                              "        _data.back() = (_goal * _inv) & " + mask + ";\n";
                } else sample += "        _data.back() = (_goal " + std::string(op=="sum" ? "-" : "^") +
                                 " _prefix) & " + mask + ";\n";
            }
        }
        sample += "      }\n";
        if (s.result) {
            sample += "      if (_rand_enabled_" + s.result->cpp + ") {\n"
                      "        const auto& _data = " + enabled + " ? " + tmp + " : " + a->cpp + ";\n" +
                      fold("_data", "_computed", false) +
                      "        " + output + " = _computed;\n      }\n";
        }
        // Recompute from the final elements in the opposite order.
        verify += fold("_arr", "_actual", true);
        verify += "        if (_actual " + std::string(s.nonzero ? "==" : "!=") + " " + output + ") return false;\n";
    }

    // Reservoir sampling makes each feasible index equally likely, even
    // when frozen storage removes a noncontiguous subset of candidates.
    static void selection_code(Arr* a, const SequenceDomain& s, std::string& sample, std::string& verify) {
        const auto temp = "_next_"+a->cpp, enabled = "_rand_enabled_"+a->cpp;
        const auto idx = "_next_"+s.subscript->cpp, choose = "_rand_enabled_"+s.subscript->cpp;
        const auto step = std::to_string(s.index_offset);
        const auto values = allowed_intervals(s.each);
        sample += "      {\n";
        if (a->akind)
            sample += "        if ("+a->cpp+".size() <= "+std::to_string(s.indices.back().second)+") {\n"
                      "          vsim_log::message(vsim_log::Level::error, \"VSIM_UNSUPPORTED "+s.location+" index domain exceeds sequence size\\n\");\n"
                      "          _g_top->_record_task(true,true); return false;\n        }\n";
        sample += "        uint64_t _seen=0;\n"
                  "        for (int64_t _k=0; _k<="+std::to_string(s.indices.back().second)+"; ++_k) {\n"
                  "          if ((!"+choose+" && "+idx+"!=static_cast<uint64_t>(_k)) || !"+
                  contains_value(s.indices,"_k")+") continue;\n";
        // Filter before reservoir sampling, so holes never dilute the
        // probability of a legal index or cause spurious solve failures.
        if (!s.enum_indices.empty()) {
            sample += "          if ("+choose+" && !"+contains_value(s.enum_indices,"_k")+") continue;\n";
            verify += "        if ("+choose+" && !"+contains_value(s.enum_indices, "static_cast<int64_t>("+idx+")")+
                      ") return false;\n";
        }
        if (s.result) {
            const auto out = "_next_"+s.result->cpp, draw = "_rand_enabled_"+s.result->cpp;
            const auto frozen = a->esgn ? "vsim_sext("+out+", "+std::to_string(a->ew)+")" :
                                         "static_cast<int64_t>("+out+")";
            sample += "          if (!"+draw+" && ("+enabled+" ? !"+contains_value(values,frozen)+
                      " : "+a->cpp+"[_k]!="+out+")) continue;\n";
        } else {
            sample += "          if ("+enabled+" ? !"+contains_value(values,"(_k+"+step+")")+
                      " : "+a->cpp+"[_k]!=static_cast<uint32_t>(_k+"+step+")) continue;\n";
        }
        sample += "          if (++_seen==1 || std::uniform_int_distribution<uint64_t>(1,_seen)(_rng)==1) "+
                  idx+"=_k;\n        }\n        if (!_seen) return false;\n";
        verify += "        if ("+idx+">=_arr.size() || !"+contains_value(s.indices,"static_cast<int64_t>("+idx+")")+
                  ") return false;\n";
        if (s.result) {
            const auto out = "_next_"+s.result->cpp, draw = "_rand_enabled_"+s.result->cpp;
            sample += "        if ("+draw+") "+out+"=("+enabled+" ? "+temp+" : "+a->cpp+")["+idx+"];\n"
                      "        else if ("+enabled+") "+temp+"["+idx+"]="+out+";\n";
            verify += "        if (_arr["+idx+"]!="+out+") return false;\n";
        } else {
            sample += "        if ("+enabled+") "+temp+"["+idx+"]="+idx+"+"+step+";\n";
            verify += "        if (_arr["+idx+"]!="+idx+"+"+step+") return false;\n";
        }
        sample += "      }\n";
    }

    // A target and its occurrences form one draw. Sample the complement
    // by rank, using a sparse partial Fisher-Yates permutation only when
    // other values must be distinct. The domain may contain 2^32 values.
    static void occurrence_code(Arr* a, const SequenceDomain& s, std::string& sample, std::string& verify) {
        const auto temp = "_next_"+a->cpp, target = "_next_"+s.result->cpp;
        const auto enabled = "_rand_enabled_"+a->cpp;
        const auto field_on = "_rand_enabled_"+s.result->cpp;
        const auto count = std::to_string(s.occurrences)+"ULL";
        const auto mask = lit(maskv(a->ew));
        sample += "      if ("+enabled+") {\n"
                  "        auto& _data = "+temp+";\n"
                  "        if ("+field_on+") "+target+" = _rng() & "+mask+";\n"
                  "        std::fill_n(_data.begin(), "+count+", "+target+");\n";
        if (s.unique_others)
            sample += "        std::map<uint64_t,uint64_t> _permutation;\n"
                      "        auto _lookup = [&](uint64_t k) { auto it=_permutation.find(k); return it==_permutation.end()?k:it->second; };\n";
        sample += "        uint64_t _remaining = "+mask+";\n"
                  "        for (size_t j="+count+"; j<_data.size(); ++j) {\n"
                  "          auto rank=std::uniform_int_distribution<uint64_t>(0,_remaining-1)(_rng);\n";
        if (s.unique_others)
            sample += "          auto pick=_lookup(rank); --_remaining; _permutation[rank]=_lookup(_remaining); rank=pick;\n";
        sample += "          _data[j]=rank+(rank>="+target+");\n"
                  "        }\n        std::shuffle(_data.begin(),_data.end(),_rng);\n"
                  "      } else if ("+field_on+") {\n"
                  "        std::map<uint64_t,size_t> _hist;\n"
                  "        for (auto x : "+a->cpp+") ++_hist[x];\n"
                  "        size_t _eligible=0;\n"
                  "        for (const auto& [value,n] : _hist) if (n=="+count+") {\n"
                  "          if (!std::uniform_int_distribution<size_t>(0,_eligible++)(_rng)) "+target+"=value;\n"
                  "        }\n        if (!_eligible) return false;\n      }\n";
        verify += "        size_t _matches=0;\n";
        if (s.unique_others) verify += "        std::map<uint64_t,bool> _seen;\n";
        verify += "        for (auto x : _arr) {\n"
                  "          if (x=="+target+") ++_matches;\n";
        if (s.unique_others) verify += "          else if (!_seen.emplace(x,true).second) return false;\n";
        verify += "        }\n        if (_matches!="+count+") return false;\n";
    }

    // Draw one operand uniformly, then invert in Z/(2^32). A frozen or
    // missing operand instead determines the other one. Final checks read
    // both candidates before either is published.
    static void map_equation_code(const MapEquation& eq,std::string& sample,std::string& verify) {
        auto active=[](Arr* a){return "_rand_enabled_"+a->cpp;};
        auto next=[](Arr* a){return "_next_"+a->cpp;};
        auto read=[&](Arr* a,const std::string& k){
            return "vsim_map_rd(("+active(a)+" ? "+next(a)+" : "+a->cpp+"),"+k+")";
        };
        auto x=read(eq.lhs,eq.left), y=read(eq.rhs,eq.right), z=lit(eq.result);
        auto u=next(eq.lhs), v=next(eq.rhs);
        sample+="      if ("+active(eq.lhs)+" && "+u+".count("+eq.left+"))\n"
                "        "+u+".at("+eq.left+")=static_cast<uint32_t>("+z+(eq.subtract?" + ":" - ")+y+");\n"
                "      else if ("+active(eq.rhs)+" && "+v+".count("+eq.right+"))\n"
                "        "+v+".at("+eq.right+")=static_cast<uint32_t>("+(eq.subtract?x+" - "+z:z+" - "+x)+");\n";
        verify+="      if (static_cast<uint32_t>("+x+(eq.subtract?" - ":" + ")+y+")!="+z+") return false;\n";
    }

    // An edge with gap g means next >= previous + g. Subtract
    // sum(index*g) from each value. The residuals then share one
    // interval and need only be nondecreasing. Each component has at
    // most four cells, so an independent uniform trial succeeds with
    // probability at least 1/4!, even on a chain.
    static void grid_code(Arr* a,const SequenceDomain& s,const std::string& temp,
                          std::string& sample,std::string& audit) {
        std::vector<std::pair<int64_t,int64_t>> cells{{0,0}};
        std::vector<std::pair<size_t,size_t>> edges;
        int64_t span=0;
        std::string origin;
        for (auto [axis,gap]:s.gaps) {
            int64_t stride=1;
            for (size_t i=axis+1;i<a->fixed_axes.size();++i) stride*=a->fixed_axes[i].second;
            const auto count=a->fixed_axes[axis].second;
            const auto block=cells.size();
            // Each slice has all earlier-axis edges as well as the
            // edges crossing to its predecessor on this new axis.
            const auto within=edges.size();
            for (size_t j=1;j<count;++j) {
                for (size_t k=0;k<within;++k) {
                    const auto [from,to]=edges[k];
                    edges.emplace_back(j*block+from,j*block+to);
                }
                for (size_t k=0;k<block;++k) {
                    const auto p=cells.size()-block;
                    edges.emplace_back(p,cells.size());
                    cells.emplace_back(cells[p].first+stride,cells[p].second+gap);
                }
            }
            span+=gap*static_cast<int64_t>(count-1);
            const auto step=std::to_string(stride);
            const auto coord="(_i/"+step+"%"+std::to_string(count)+")";
            origin+=(origin.empty() ? "" : " || ")+coord+"!=0";
            audit+="        for (size_t _i=0;_i<_arr.size();++_i) if ("+coord+"!=0 && uint64_t(_arr[_i]) < "+
                   "uint64_t(_arr[_i-"+step+"])+ "+std::to_string(gap)+"ULL) return false;\n";
        }
        sample+="        for (size_t _i=0;_i<"+temp+".size();++_i) {\n"
                "          if ("+origin+") continue;\n"
                "          std::uniform_int_distribution<int64_t> _value("+std::to_string(s.each.lo)+"LL,"+
                std::to_string(s.each.hi-span)+"LL);\n"
                "          int64_t _v["+std::to_string(cells.size())+"];\n"
                "          for (;;) {\n            for (auto& _cell : _v) _cell=_value(_rng);\n";
        for (auto [from,to]:edges)
            sample+="            if (_v["+std::to_string(from)+"]>_v["+std::to_string(to)+"]) continue;\n";
        sample+="            break;\n          }\n";
        for (size_t j=0;j<cells.size();++j)
            sample+="          "+temp+"[_i+"+std::to_string(cells[j].first)+"]=_v["+std::to_string(j)+"]+"+
                    std::to_string(cells[j].second)+"LL;\n";
        sample+="        }\n";
    }

    // Keep the original ragged shape. Check point references before any
    // access, stage every draw and validate frozen storage just like a draw.
    static void row_code(Arr* a,const SequenceDomain& s,const std::string& enabled,const std::string& temp,
                         std::string& check,std::string& sample,std::string& verify,std::string& commit) {
        const bool nested=!a->axes.empty();
        sample+="      auto "+temp+" = "+a->cpp+";\n      if ("+enabled+") {\n";
        if (s.affine) {
            const auto [i,j,c]=*s.affine;
            auto loop="        for (size_t _i=0; _i<"+temp+".size(); ++_i) ";
            if (nested) loop+="for (size_t _j=0; _j<"+temp+"[_i].size(); ++_j) ";
            const auto item=temp+(nested ? "[_i][_j]" : "[_i]");
            const auto formula=std::to_string(i)+"u*uint32_t(_i)+"+
                (nested ? std::to_string(j)+"u*uint32_t(_j)+" : "")+std::to_string(c)+"u";
            sample+=loop+item+" = "+formula+";\n";
            verify+=loop+"if ("+item+" != ("+formula+")) return false;\n";
        } else {
            sample+=nested ? "        for (auto& _r : "+temp+") for (auto& _v : _r) _v = uint32_t(_rng());\n" :
                             "        for (auto& _v : "+temp+") _v = uint32_t(_rng());\n";
            for (const auto& [cell,domain]:s.cells) {
                const auto [i,j]=cell;
                const auto x=std::to_string(i),y=std::to_string(j);
                if (nested)
                    check+="      if ("+a->cpp+".size() <= "+x+" || "+a->cpp+"["+x+"].size() <= "+y+") return false;\n";
                const auto at=temp+"["+(nested ? x+"]["+y : std::to_string(i*a->fixed_axes[1].second+j))+"]";
                const auto support=allowed_intervals(domain);
                if (support.empty()) check+="      return false;\n";
                else sample+="        "+at+" = uint32_t("+sequence_draw(support)+");\n";
                verify+=predicates(domain,"vsim_sext("+at+", 32)");
            }
        }
        sample+="      }\n";
        commit+="      if ("+enabled+") "+a->cpp+" = std::move("+temp+");\n";
    }

    static void sequence_code(Arr* a, const SequenceDomain& s, std::string& check,
                              std::string& sample, std::string& verify, std::string& commit) {
        const auto enabled = "_rand_enabled_" + a->cpp, temp = "_next_" + a->cpp;
        if (s.affine || !s.cells.empty()) return row_code(a,s,enabled,temp,check,sample,verify,commit);
        const auto sizes = allowed_intervals(s.length), values = allowed_intervals(s.each);
        const auto size = "static_cast<int64_t>(" + a->cpp + ".size())";
        const auto length = "_len_" + a->cpp;
        const auto number = [](int64_t n) { return std::to_string(n) + "LL"; };
        const auto read = [&](const std::string& item) {
            return a->esgn ? "vsim_sext(" + item + ", " + std::to_string(a->ew) + ")" :
                             "static_cast<int64_t>(" + item + ")";
        };
        auto candidate = s.floor_field ? "_joint_length_"+a->cpp :
                         s.dividend ? "_next_"+s.dividend->cpp+"/"+number(s.divisor) :
                         s.length_field ? "_next_" + s.length_field->cpp :
                         s.resize ? sequence_draw(sizes) : size;
        const auto fixed = s.resize ? "!" + enabled : std::string("true");
        check += "      if (" + fixed + " && !" + contains_value(sizes, size) + ") return false;\n";
        sample += "      const int64_t " + length + " = " + enabled + " ? " + candidate + " : " + size + ";\n"
                  "      std::remove_reference_t<decltype(" + a->cpp + ")> " + temp + "{};\n"
                  "      if (" + enabled + ") {\n";
        if (!a->axes.empty()) {
            // Preserve each retained row's independent length. New dynamic
            // rows are empty, fixed rows have their declared extent. Publish
            // only after the common size checks and all sibling checks.
            sample += "        "+temp+" = "+a->cpp+";\n";
            if (a->akind && a->akind!=3) sample += "        "+temp+".resize(static_cast<size_t>("+length+"));\n";
            for (const auto& [index,domain]:s.row_lengths) {
                const auto i=std::to_string(index);
                const auto rows=allowed_intervals(domain);
                if (rows.empty()) { check+="      return false;\n"; continue; }
                sample+="        if ("+temp+".size()>"+i+") "+temp+"["+i+"].resize(static_cast<size_t>("+
                        sequence_draw(rows)+"));\n";
            }
            const std::string row=a->akind==3 ? "_row.second" : "_row";
            if (values.empty()) sample+="        for (auto& _row : "+temp+") if (!"+row+".empty()) return false;\n";
            else {
                const auto draw=s.each.memberships.empty() ? "_rng()" : sequence_draw(values);
                sample += "        for (auto& _row : "+temp+") for (auto& _v : "+row+") _v = "+
                          draw+" & "+lit(maskv(a->ew))+";\n";
            }
        } else if (a->akind == 3) {
            // Copy both keys and fallback. Only mapped values participate
            // in a draw. Empty domains passed preflight only for empty maps.
            sample += "        " + temp + " = " + a->cpp + ";\n";
            if (!values.empty())
                sample += "        for (auto& _entry : " + temp + ") _entry.second = static_cast<uint64_t>(" +
                          sequence_draw(values) + ") & " + lit(maskv(a->ew)) + ";\n";
            // Never materialize absent keys. Missing entries read the
            // fallback, including during constraint validation below.
            for (const auto& [key,domain] : s.keyed) {
                const auto allowed=allowed_intervals(domain);
                sample += "        if (auto _at = "+temp+".find("+key+"); _at != "+temp+".end()) ";
                sample += allowed.empty() ? "return false;\n" :
                    "_at->second = static_cast<uint32_t>("+sequence_draw(allowed)+");\n";
            }
            for (const auto& [key,bits] : s.map_pins)
                sample += "        if (auto _at = "+temp+".find("+key+"); _at != "+temp+
                          ".end()) _at->second = "+lit(bits)+";\n";
        } else if (a->akind) sample += "        " + temp + ".resize(static_cast<size_t>(" + length + "));\n";
        const bool search = !s.predicates.empty() && s.reads_value;
        if (search) sample += "        for (unsigned _trial=0; ; ++_trial) {\n";
        std::string audit;
        if (!s.gaps.empty()) grid_code(a,s,temp,sample,audit);
        else if (!s.whole_unique && a->axes.empty() && a->akind != 3 && !values.empty() && s.occurrences<0) {
            sample += "        for (int64_t _i=0; _i<" + length + "; ++_i) {\n";
            std::string draw = a->ew>32 ? "_rng()" :
                s.index_product>=0 ? "_i * "+number(s.index_product) :
                s.index_scale>=0
                ? "std::uniform_int_distribution<int64_t>(0, _i * "+number(s.index_scale)+")(_rng)"
                : sequence_draw(values);
            for (auto i:s.conditional_zero)
                draw = "_i==" + number(i) + " ? 0ULL : " + draw;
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
        if (s.masked) {
            // Enforce required bits on every element and provide one
            // witness per remaining bit. Leave unmasked bits untouched.
            auto goal = lit(s.mask_goal), bits = lit(s.mask_bits);
            sample += "        for (auto& _x : "+temp+") _x " +
                      (s.mask_and ? "|= "+goal : "&= "+lit(maskv(a->ew) & ~(s.mask_bits & ~s.mask_goal)))+";\n"
                      "        "+temp+".back() = ("+temp+".back() & ~"+bits+") | "+goal+";\n";
        }
        if (search) {
            sample += "          if ("+projected_check(s, temp, false)+") break;\n"
                      "          if (_trial==1023) {\n"
                      "            vsim_log::message(vsim_log::Level::error, \"VSIM_CONSTRAINT_SEARCH_EXHAUSTED "+s.location+
                      " indexed reduction after 1024 draws\\n\");\n"
                      "            _g_top->_record_task(true, true);\n"
                      "            return false;\n          }\n        }\n";
        }
        sample += "      }\n";
        // Re-read the actual truncated candidate (or frozen storage), not
        // the rank or the pre-conversion intermediate used to generate it.
        verify += "      { const auto& _arr = " + enabled + " ? " + temp + " : " + a->cpp + ";\n"
                  "        const auto _size = static_cast<int64_t>(_arr.size());\n"
                  "        if (_size != " + length + ") return false;\n" + predicates(s.length, "_size");
        for (const auto& [index,domain]:s.row_lengths) {
            const auto i=std::to_string(index);
            verify+="        { const int64_t _row_size=_size>"+i+" ? static_cast<int64_t>(_arr["+i+
                    "].size()) : 0;\n"+predicates(domain,"_row_size")+"        }\n";
        }
        if (s.index_scale>=0) {
            const auto value = read("_arr[_j]");
            verify += "        for (int64_t _j=0; _j<_size; ++_j) if ("+value+
                      " < 0 || "+value+" > _j * "+number(s.index_scale)+") return false;\n";
        }
        if (!s.distinct.empty()) {
            // Partial Fisher-Yates, storing only the displaced values. Space
            // grows with the selected subset even for a 32-bit element.
            std::string offsets;
            for (auto i:s.distinct) offsets+=number(i)+",";
            uint64_t choices=0;
            std::string decode;
            // Decode a sampled rank across holes in the enum. Preserve
            // the original bit permutation for unrestricted subsets.
            for (auto& interval:values) {
                const auto [lo,hi]=interval;
                auto offset=lo-static_cast<int64_t>(choices);
                choices+=hi-lo+1;
                if (&interval!=&values.back()) decode+="if (_r < "+lit(choices)+") ";
                decode+="return static_cast<uint64_t>(static_cast<int64_t>(_r)+("+number(offset)+")); ";
            }
            if (!s.whole_unique) decode="return _r;";
            if (!choices || choices<s.distinct.size()) {
                sample+="      return false;\n";
                return;
            }
            sample+="      if ("+enabled+") {\n"
                    "        std::map<uint64_t,uint64_t> _slot;\n"
                    "        auto _read=[&](uint64_t k){ auto it=_slot.find(k); return it==_slot.end()?k:it->second; };\n"
                    "        auto _decode=[](uint64_t _r)->uint64_t { "+decode+"};\n"
                    "        uint64_t _last="+lit(choices-1)+";\n"
                    "        for (auto _j : {"+offsets+"}) {\n"
                    "          auto _k=std::uniform_int_distribution<uint64_t>(0,_last)(_rng);\n"
                    "          "+temp+"[_j]=_decode(_read(_k)) & "+lit(maskv(a->ew))+"; _slot[_k]=_read(_last--);\n"
                    "        }\n      }\n";
            verify+="        std::map<uint64_t,bool> _seen;\n"
                    "        for (auto _j : {"+offsets+"}) if (!_seen.emplace(_arr[_j],true).second) return false;\n";
        }
        if (s.floor_field)
            verify+="        if (_size"+std::string(s.strict ? "<=" : "<")+"_next_"+s.floor_field->cpp+") return false;\n";
        if (s.dividend)
            verify+="        if (_size!=_next_"+s.dividend->cpp+"/"+number(s.divisor)+") return false;\n";
        for (auto i:s.conditional_zero)
            verify+="        if (_size>"+number(i)+" && _arr["+number(i)+"]!=0) return false;\n";
        if (s.index_product>=0)
            verify+="        for (int64_t _j=0; _j<_size; ++_j) if (_arr[_j]!=static_cast<uint32_t>(_j*"+
                    number(s.index_product)+")) return false;\n";
        if (s.subscript) selection_code(a, s, sample, verify);
        if (s.occurrences>=0) occurrence_code(a, s, sample, verify);
        if (!s.predicates.empty())
            verify += "        if (!"+projected_check(s, "_arr", true)+") return false;\n";
        else if (!s.reduction.empty()) reduction_code(a, s, sample, verify);
        if (s.length_field)
            verify += "        if (_size != _next_" + s.length_field->cpp + ") return false;\n";
        verify+=audit;
        const auto each = predicates(s.each, read(a->akind == 3 && a->axes.empty() ? "_item.second" : "_item"));
        if (!each.empty()) {
            const std::string loop=a->akind==3 && !a->axes.empty() ?
                "for (const auto& _row : _arr) for (const auto& _item : _row.second)" :
                a->axes.empty() ? "for (const auto& _item : _arr)" :
                "for (const auto& _row : _arr) for (const auto& _item : _row)";
            verify += "        "+loop+" {\n" + each + "        }\n";
        }
        for (const auto& [i, domain] : s.indexed)
            verify += predicates(domain, read(i<0 ? "_arr.back()" : "_arr[" + number(i) + "]"));
        for (const auto& [key,domain] : s.keyed)
            verify += predicates(domain,read("vsim_map_rd(_arr, "+key+")"));
        for (const auto& [key,bits] : s.map_pins)
            verify += "        if (vsim_map_rd(_arr, "+key+") != "+lit(bits)+") return false;\n";
        if (s.distinct_ends) verify += "        if (_arr.front() == _arr.back()) return false;\n";
        if (s.dst>=0)
            verify += "        if (_arr[" + number(s.dst) + "] != static_cast<uint32_t>(_arr[" +
                      number(s.src) + "] + " + number(s.offset) + ")) return false;\n";
        verify += "      }\n";
        commit += "      if (" + enabled + ") " + a->cpp + " = std::move(" + temp + ");\n";
    }
