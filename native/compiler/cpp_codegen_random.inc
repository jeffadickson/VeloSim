// Included inside Gen. Validate and emit two-state object randomization.
    // Validate the complete dynamic family before emitting any draws.
    // A base handle may designate a constrained derived object. Old packed
    // databases cannot distinguish lost qualifiers from a plain class.
    // Bounds fit in int64_t even after strict comparisons at INT_MAX.
    // Keep the source comparisons for an independent candidate check.
    using RandInterval = std::pair<int64_t, int64_t>;
    using RandSet = std::vector<RandInterval>;
    struct RandDomain {
        int64_t lo, hi;
        bool signed_field;
        std::vector<std::string> comparisons;
        std::vector<RandSet> memberships; // Source order for the postcondition.
    };

    // Clip to the declared field and conjunction of scalar comparisons.
    // Merge overlaps and adjacent values before intersection so duplicates
    // carry no extra sampling weight. All endpoints fit in 32 bits.
    static RandSet allowed_intervals(const RandDomain& domain) {
        if (domain.lo > domain.hi) return {};
        RandSet result{{domain.lo, domain.hi}};
        for (auto source : domain.memberships) {
            std::sort(source.begin(), source.end());
            RandSet merged;
            for (const auto& range : source) {
                if (merged.empty() || range.first > merged.back().second + 1)
                    merged.push_back(range);
                else
                    merged.back().second = std::max(merged.back().second, range.second);
            }
            RandSet intersection;
            size_t i = 0, j = 0;
            while (i < result.size() && j < merged.size()) {
                const auto lo = std::max(result[i].first, merged[j].first);
                const auto hi = std::min(result[i].second, merged[j].second);
                if (lo <= hi) intersection.emplace_back(lo, hi);
                if (result[i].second < merged[j].second) ++i;
                else ++j;
            }
            result = std::move(intersection);
            if (result.empty()) break;
        }
        return result;
    }

    static std::optional<int64_t> interval_bound(Node* bound, bool allow_negative = false) {
        if (!bound || bound->object_type() != OT::Constant || bound->get_field_int("VpiSize") != 32)
            return std::nullopt;
        const auto text = bound->get_field_string("VpiValue");
        if (!text.starts_with("INT:")) return std::nullopt;
        int32_t value = 0;
        const auto end = text.data() + text.size();
        const auto parsed = std::from_chars(text.data() + 4, end, value);
        if (parsed.ec != std::errc{} || parsed.ptr != end || (!allow_negative && value < 0)) return std::nullopt;
        return value;
    }

    // A scalar inside range can have unsigned, sized decimal endpoints.
    // Keep their declared width until both bounds and the field agree.
    static std::optional<int64_t> unsigned_endpoint(Node* c, int64_t width) {
        if (!c || c->object_type()!=OT::Constant || width<1 || width>31 ||
            c->get_field_int("VpiSize")!=width) return {};
        auto text=c->get_field_string("VpiValue");
        if (!text.starts_with("UINT:")) return {};
        uint64_t n=0;
        auto end=text.data()+text.size();
        auto result=std::from_chars(text.data()+5,end,n);
        if (result.ec!=std::errc{} || result.ptr!=end || n>maskv(width)) return {};
        return static_cast<int64_t>(n);
    }

    static std::string contains_value(const RandSet& set, const std::string& value) {
        std::string test;
        for (const auto& [lo, hi] : set) {
            if (!test.empty()) test += " || ";
            test += "(" + value + " >= " + std::to_string(lo) + "LL && " + value + " <= " +
                    std::to_string(hi) + "LL)";
        }
        return "(" + test + ")";
    }

#include "cpp_codegen_sequence_random.inc"
    std::unordered_map<Cls*, Domains> random_domains_;

    // Fixed-array foreach and scalar distributions share the same
    // distribution table. The iterator is bound and checked in the frontend.
    static bool collect_distribution(Node* block, Cls* scope, Cls* dynamic, Domains& domains, bool extended, bool conditional, bool guarded, bool pinned=false) {
        if (!block->get_field_bool("VpiIsConstraintEnabled") || domains.distributed || domains.dist_array)
            return false;
        auto stable = [&](Node* arg) -> std::string {
            if (arg->object_type()!=OT::RefObj) return {};
            auto* input = scope->find_field(arg->name());
            if (!input || input->static_prop || !integral_leaf(input->node) || input->w>32 ||
                input->node->get_field_int("VpiRandType")!=1 ||
                dynamic->find_field(arg->name())!=input) return {};
            return input->node->get_field_bool("VpiSigned")
                ? "vsim_sext("+input->cpp+","+std::to_string(input->w)+")"
                : "static_cast<int64_t>("+input->cpp+")";
        };
        bool any=false;
        for (auto* item : lst(block, "Constraint_items")) {
            const auto args = lst(item, "Tf_call_args");
            const bool each = extended && (item->name()=="vfe.dist.foreach.each" || item->name()=="vfe.dist.foreach.range");
            if (item->object_type()!=OT::SysFuncCall ||
                (pinned ? (args.size()<6 || args.size()>68 || args.size()%2) :
                 guarded ? (!each || args.size()<5 || args.size()>36) : args.size()!=(conditional ? 6 : 4)) ||
                args[0]->object_type()!=OT::RefObj ||
                (!each && item->name()!="vfe.dist.each" && item->name()!="vfe.dist.range")) return false;
            if (pinned) {
                // Every condition must be determined by a hard singleton,
                // independent of declaration order and of the current RNG.
                bool active=true;
                for (size_t k=4;k<args.size();k+=2) {
                    if (args[k]->object_type()!=OT::RefObj || args[k]->name()==args[0]->name()) return false;
                    auto* gate=scalar_target(scope,dynamic,args[k]->name());
                    auto expected=interval_bound(args[k+1]);
                    if (!gate || gate->static_prop || gate->node->object_type()!=OT::BitVar ||
                        !expected || (*expected!=0 && *expected!=1) || !domains.scalars.contains(gate) ||
                        domains.unsigned_terms.contains(gate) || domains.preferences.contains(gate)) return false;
                    auto values=allowed_intervals(domains.scalars.at(gate));
                    if (values.size()!=1 || values[0].first!=values[0].second) return false;
                    active&=(values[0].first!=0)==(*expected!=0);
                }
                // Validate even a vacuous arm. A false premise does not
                // make malformed references or operands valid.
                if (!interval_bound(args[1],true) || !interval_bound(args[2],true) ||
                    !interval_bound(args[3])) return false;
                if (each) {
                    auto* dest=scope->find_arr_field(args[0]->name());
                    if (!dest || dest->akind || !domains.arrays.contains(dest)) return false;
                } else {
                    auto* dest=scalar_target(scope,dynamic,args[0]->name());
                    if (!dest || dest->static_prop) return false;
                }
                any=true;
                if (!active) continue;
            }
            if (each) {
                auto* a = scope->find_arr_field(args[0]->name());
                if (!a || a->akind || dynamic->find_arr_field(args[0]->name())!=a || !domains.arrays.contains(a) ||
                    domains.distributed || (domains.dist_array && domains.dist_array!=a)) return false;
                domains.dist_array = a;
            } else {
                auto* f = scalar_target(scope,dynamic,args[0]->name());
                if (!f || f->static_prop || domains.dist_array || (domains.distributed && domains.distributed!=f)) return false;
                domains.distributed = f;
            }
            auto* f = domains.distributed;
            auto range = f ? integral_domain(f->w, f->node->get_field_bool("VpiSigned")) :
                             integral_domain(domains.dist_array->ew, domains.dist_array->esgn);
            auto endpoint = [&](Node* arg, std::optional<int64_t>& literal) -> std::string {
                literal = interval_bound(arg, extended);
                if (!literal) return extended ? stable(arg) : std::string{};
                if (*literal<range.lo || *literal>range.hi) return {};
                return std::to_string(*literal)+"LL";
            };
            Weight w;
            w.low = endpoint(args[1],w.lo);
            w.high = endpoint(args[2],w.hi);
            if (w.low.empty() || w.high.empty() || (w.lo && w.hi && *w.lo>*w.hi)) return false;
            for (const auto& prev : domains.weights)
                if (prev.lo && prev.hi && w.lo && w.hi && *w.lo<=*prev.hi && *prev.lo<=*w.hi) return false;
            w.literal_mass=interval_bound(args[3]);
            if (w.literal_mass) w.weight=std::to_string(*w.literal_mass)+"LL";
            else w.weight=stable(args[3]);
            if (w.weight.empty() && each && args[3]->object_type()==OT::RefObj) {
                auto* dep = scalar_target(scope,dynamic,args[3]->name());
                if (!dep || dep->static_prop || !integral_leaf(dep->node)) return false;
                w.dependency = dep;
                // Strict positivity makes support independent of the draw.
                // Preflight frozen elements with unit mass before touching RNG.
                w.weight = "1LL";
            }
            if (conditional) {
                if (args[4]->object_type()!=OT::RefObj || !w.lo || !w.hi || *w.lo!=*w.hi) return false;
                auto* guard = scalar_target(scope,dynamic,args[4]->name());
                const auto yes = interval_bound(args[3]), no = interval_bound(args[5]);
                if (!guard || guard==f || guard->static_prop || guard->w!=1 ||
                    !integral_leaf(guard->node) || (domains.dist_guard && domains.dist_guard!=guard) ||
                    !yes || !no || *yes<=0 || *no<=0) return false;
                domains.dist_guard = guard;
                w.alternate_mass = std::to_string(*no)+"LL";
            }
            if (guarded) {
                // Inactive guards remove the constraint. Restrict the table to
                // literals so evaluating it eagerly cannot fault on inactive inputs.
                if (!w.lo || !w.hi || !interval_bound(args[3])) return false;
                std::vector<Sig*> gates;
                for (size_t i=4; i<args.size(); ++i) {
                    if (stable(args[i]).empty()) return false;
                    auto* gate = scope->find_field(args[i]->name());
                    if (gate->w!=1) return false;
                    gates.push_back(gate);
                }
                if (!domains.foreach_gates.empty() && domains.foreach_gates!=gates) return false;
                domains.foreach_gates = std::move(gates);
            }
            if (w.weight.empty()) return false;
            w.shared = item->name()=="vfe.dist.range" || item->name()=="vfe.dist.foreach.range";
            domains.weights.push_back(std::move(w));
        }
        return (pinned && any) || !domains.weights.empty();
    }

    // Validate all live ranges and every frozen element before advancing
    // the stream. Compare signed numeric values, store only their packed bits.
    static void distribution_code(const Domains& d, std::string& check, std::string& sample,
                                  std::string& verify, std::string& commit) {
        auto* a = d.dist_array;
        const auto name = a ? a->cpp : d.distributed->cpp;
        const auto width = a ? a->ew : d.distributed->w;
        const bool sign = a ? a->esgn : d.distributed->node->get_field_bool("VpiSigned");
        const auto range = integral_domain(width,sign);
        const auto enabled = "_rand_enabled_"+name;
        const auto temp = "_next_"+name;
        const auto mask = lit(maskv(width));
        check += "      const std::initializer_list<vsim_rt::DistItem> _items = {\n";
        for (const auto& w : d.weights)
            check += "        {"+w.low+","+w.high+","+w.weight+","+(w.shared ? "true" : "false")+"},\n";
        check += R"CPP(      };
      bool _positive = false;
      for (auto _it=_items.begin(); _it!=_items.end(); ++_it) {
        if (_it->weight<0) { vsim_log::message(vsim_log::Level::error, "VSIM_INVALID_DIST_WEIGHT\n"); _g_top->_record_task(true,true); return false; }
)CPP";
        check += "        if (_it->lo<"+std::to_string(range.lo)+"LL || _it->hi>"+std::to_string(range.hi)+"LL || _it->lo>_it->hi) return false;\n";
        check += R"CPP(        for (auto _p=_items.begin(); _p!=_it; ++_p)
          if (_p->lo<=_it->hi && _it->lo<=_p->hi) {
            vsim_log::message(vsim_log::Level::error, "VSIM_UNSUPPORTED_DIST_OVERLAP\n"); _g_top->_record_task(true,true); return false;
          }
        _positive |= _it->weight>0;
      }
)CPP";
        // Both verification and sampling use the effective support. A false
        // antecedent allows every representable value, including frozen ones.
        for (auto* gate : d.foreach_gates)
            check += "      _positive = _positive && ("+gate->cpp+" != 0);\n";
        check += "      auto _allowed = [&](uint64_t _bits) {\n";
        check += "        const int64_t _v = "+(sign ? "vsim_sext(_bits,"+std::to_string(width)+")" :
                                                      std::string("static_cast<int64_t>(_bits)"))+";\n";
        check += R"CPP(        return !_positive || std::any_of(_items.begin(), _items.end(), [&](const auto& _item) {
          return _item.weight>0 && _v>=_item.lo && _v<=_item.hi; });
      };
)CPP";
        auto allowed = [&](const std::string& value) {
            return a ? "std::all_of("+value+".begin(),"+value+".end(),_allowed)" : "_allowed("+value+")";
        };
        check += "      if (!"+enabled+" && !"+allowed(name)+") return false;\n";
        // Scalar candidates are available after preflight and before array draws.
        // Reuse the same candidate across elements and repeated references.
        std::string items = "_items";
        if (d.dist_guard || std::any_of(d.weights.begin(),d.weights.end(),[](const auto& w){ return w.dependency; })) {
            items = "_weighted";
            sample += "      const std::initializer_list<vsim_rt::DistItem> _weighted = {\n";
            for (const auto& w : d.weights) {
                const auto mass = d.dist_guard
                    ? "(_next_"+d.dist_guard->cpp+" ? "+w.weight+" : "+w.alternate_mass+")"
                    : w.dependency ? "_next_"+w.dependency->cpp : w.weight;
                sample += "        {"+w.low+","+w.high+","+mass+","+(w.shared ? "true" : "false")+"},\n";
            }
            sample += "      };\n";
        }
        // v5.050 compatibility treats an all-zero list as unconstrained.
        sample += "      auto "+temp+" = "+name+";\n      if ("+enabled+") ";
        if (a) sample += "for (auto& _element : "+temp+") ";
        sample += "{\n        int64_t _draw = 0;\n"
                  "        if (!_positive) _draw = _rng() & "+mask+";\n"
                  "        else if (vsim_rt::draw_dist(_rng,"+items+",_draw) != vsim_rt::DistStatus::selected) return false;\n"
                  "        "+(a ? "_element" : temp)+" = static_cast<uint64_t>(_draw) & "+mask+";\n      }\n";
        verify += "      if (!"+allowed(temp)+") return false;\n";
        if (a) commit += "      if ("+enabled+") "+name+" = std::move("+temp+");\n";
    }

    // Map a sized comparison back into the field's native integer domain.
    // Signed negative values form a second monotone segment when an
    // unsigned operand forces zero extension of both operands.
    // The same typed comparison applies to object fields, scope variables
    // and sequence elements. Keep the candidate independent of storage.
    static bool sized_comparison(Node* rhs, int64_t op, uint32_t field_width, const std::string& candidate,
                                 RandDomain& domain, Domains& domains) {
        if (!rhs || rhs->object_type()!=OT::Constant) return false;
        const auto width = rhs->get_field_int("VpiSize");
        if (width<1 || width>32 || !field_width || field_width>32) return false;
        const auto text = rhs->get_field_string("VpiValue");
        const bool sign = text.starts_with("INT:");
        if (!sign && !text.starts_with("UINT:")) return false;
        const auto end = text.data()+text.size();
        uint64_t bits=0;
        const auto result = std::from_chars(text.data()+(sign ? 4 : 5),end,bits);
        if (result.ec!=std::errc{} || result.ptr!=end || bits>maskv(width)) return false;
        const bool signed_compare = sign && domain.signed_field;
        const int64_t span = int64_t{1} << field_width;
        const int64_t bound = signed_compare && (bits & (uint64_t{1} << (width-1)))
            ? static_cast<int64_t>(bits)-(int64_t{1} << width) : static_cast<int64_t>(bits);
        std::string cmp;
        switch (op) {
            case V::VpiEqOp: cmp="=="; break;
            case V::VpiNeqOp: cmp="!="; break;
            case V::VpiLtOp: cmp="<"; break;
            case V::VpiLeOp: cmp="<="; break;
            case V::VpiGtOp: cmp=">"; break;
            case V::VpiGeOp: cmp=">="; break;
            default: return false;
        }
        RandSet ranges;
        auto segment = [&](int64_t lo,int64_t hi,int64_t bias) {
            const auto pivot = bound-bias;
            if (cmp=="!=") {
                if (lo<pivot) ranges.emplace_back(lo,std::min(hi,pivot-1));
                if (hi>pivot) ranges.emplace_back(std::max(lo,pivot+1),hi);
                return;
            }
            if (cmp==">" || cmp==">=" || cmp=="==") lo=std::max(lo,pivot+(cmp==">"));
            if (cmp=="<" || cmp=="<=" || cmp=="==") hi=std::min(hi,pivot-(cmp=="<"));
            if (lo<=hi) ranges.emplace_back(lo,hi);
        };
        if (domain.signed_field) segment(-span/2,-1,signed_compare ? 0 : span);
        segment(0,(domain.signed_field ? span/2 : span)-1,0);
        domain.memberships.push_back(std::move(ranges));

        // Independently evaluate the original relation on the candidate's
        // stored bits before publishing any field, including frozen fields.
        const auto raw = "(static_cast<uint64_t>("+candidate+") & "+lit(maskv(field_width))+")";
        const auto value = signed_compare ? "vsim_sext("+raw+","+std::to_string(field_width)+")"
                                          : "static_cast<int64_t>("+raw+")";
        domains.literal_checks += "      if (!("+value+" "+cmp+" "+std::to_string(bound)+"LL)) return false;\n";
        return true;
    }

    // Enum comparisons use declaration identity. An equal numeric constant
    // in a different enum is not evidence that a label belongs to this field.
    static Node* enum_type(Sig* field) {
        if (!field || field->node->object_type()!=OT::EnumVar || !field->w || field->w>62 ||
            (field->w>32 && field->node->get_field_int("VpiRandType")!=3)) return nullptr;
        auto* type = unwrap_ts(ref1(field->node, "Typespec"));
        return type && type->object_type()==OT::EnumTypespec ? type : nullptr;
    }

    static std::optional<int64_t> enum_number(Node* label, unsigned width, bool sign) {
        if (!label || label->object_type()!=OT::EnumConst || label->get_field_int("VpiSize")!=width)
            return std::nullopt;
        const auto text=label->get_field_string("VpiValue");
        if (!text.starts_with("UINT:") && !text.starts_with("INT:")) return std::nullopt;
        const auto end=text.data()+text.size();
        int64_t value=0;
        const auto parsed=std::from_chars(text.data()+(text.front()=='U'?5:4),end,value);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end) return std::nullopt;
        const int64_t span=int64_t{1}<<width;
        if (value>=span || value < (sign ? -span/2 : 0)) return std::nullopt;
        return sign && value>=span/2 ? value-span : value;
    }

    static std::optional<int64_t> enum_number(Node* label, Sig* field) {
        return enum_number(label,field->w,field->sgn);
    }

    static bool enum_relation(Node* rhs, Node* predicate, Sig* field, Cls* dynamic, RandDomain& d) {
        auto* type=enum_type(field);
        auto* label=ref1(rhs,"Actual_group");
        uint64_t parameter=0;
        if (!type || !label || label->name()!=rhs->name() || dynamic->find_field(rhs->name()) ||
            dynamic->find_arr_field(rhs->name()) || dynamic->find_param(rhs->name(),parameter)) return false;
        auto members=lst(type,"Enum_consts");
        if (std::find(members.begin(),members.end(),label)==members.end()) return false;
        const auto value=enum_number(label,field);
        if (!value) return false;
        const auto op=predicate->get_field_int("VpiOpType");
        if (op!=V::VpiEqOp && op!=V::VpiNeqOp) return restrict_interval(d,predicate,*value);
        if (op==V::VpiEqOp) d.memberships.push_back({{*value,*value}});
        else {
            RandSet rest;
            if (d.lo<*value) rest.emplace_back(d.lo,*value-1);
            if (d.hi>*value) rest.emplace_back(*value+1,d.hi);
            d.memberships.push_back(std::move(rest));
        }
        d.comparisons.push_back(std::string(op==V::VpiEqOp ? "==" : "!=")+std::to_string(*value)+"LL");
        return true;
    }

#include "cpp_codegen_scope_random.inc"

    // Resolve the caller before switching to the receiver. Only pass
    // copied input bits across the virtual method boundary. Do not cache
    // the values, since a call site may run repeatedly with different inputs.
    struct InlineInputs {
        std::string parameters, arguments;
        std::unordered_map<Node*, std::string> names;
    };
    // Unqualified names search the receiver first, including names
    // whose types cannot participate in an integral equality. Never
    // bypass such a declaration by selecting a caller field instead.
    static bool receiver_declares(Cls* type, const std::string& name) {
        uint64_t unused=0;
        return type->find_field(name) || type->find_arr_field(name) ||
               type->find_method(name) || type->find_param(name,unused);
    }

#include "cpp_codegen_ordered_dist.inc"
#include "cpp_codegen_unsigned_bounds.inc"
    bool capture_inputs(Node* block, Cls* receiver, InlineInputs& inputs) {
        if (lst(block,"Attributes").size()==1 && lst(block,"Attributes")[0]->name()=="vfe.unsigned_bounds.1")
            return unsigned_capture(block,inputs);
        if (ordered_block(block,true)) {
            for (auto* op:lst(block,"Constraint_items")) {
                auto args=lst(op,"Operands");
                if (args.size()!=2 || op->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
                auto* rhs=args[1];
                if (interval_bound(rhs)) continue;
                if (!bound_draw_path(rhs) || rhs->object_type()!=OT::RefObj) return false;
                auto* src=resolve_ref(rhs).sig;
                if (!src || src->vkind || src->w!=1) return false;
                auto name="_pin"+std::to_string(inputs.names.size());
                if (!inputs.names.empty()) {inputs.parameters+=", ";inputs.arguments+=", ";}
                inputs.names.emplace(rhs,name);
                inputs.parameters+="bool "+name;
                inputs.arguments+="bool("+rd(src)+")";
            }
            return true;
        }
        auto attrs=lst(block,"Attributes");
        // Explicit local:: captures retain their declaration. A bare name
        // absent on the receiver can refer to the enclosing object instead.
        if (attrs.size()==1 && (attrs.front()->name()=="vfe.hard_intervals.7" ||
                                attrs.front()->name()=="vfe.hard_intervals.8")) {
            auto items=lst(block,"Constraint_items");
            if (items.size()!=(attrs.front()->name()=="vfe.hard_intervals.8" ? 2u : 1u) || !items.back()) return false;
            auto pair=lst(items.back(),"Operands");
            if (pair.size()!=2 || !pair[1]) return false;
            auto* rhs=pair[1];
            if (rhs->object_type()!=OT::RefObj) return true;
            auto* decl=ref1(rhs,"Actual_group");
            if (!decl && receiver_declares(receiver,rhs->name())) return true;
            auto* sig=resolve_ref(rhs).sig;
            if (!decl && !sig && cur_cls_) sig=cur_cls_->find_field(rhs->name());
            if (!sig || sig->vkind || sig->w!=32 || sig->is_net) return false;
            if (decl && (!decl->parent || decl->object_type()!=OT::IntVar ||
                         !bound_draw_path(rhs))) return false;
            if (!decl || decl->parent->object_type()!=OT::ModuleInst) {
                // local:: can name an inherited caller field even when the
                // receiver inherits the very same declaration. Check identity
                // before copying the caller value into the virtual draw.
                if (decl && (decl->parent->object_type()!=OT::ClassDefn ||
                             sig->node!=decl)) return false;
                if (!cur_cls_ || !cur_fn_ || cur_fn_->is_static || sig->static_prop ||
                    sig!=cur_cls_->find_field(rhs->name()) || !sig->node ||
                    sig->node->object_type()!=OT::IntVar) return false;
            }
            inputs.names.emplace(rhs,"_caller_bits");
            inputs.parameters="uint64_t _caller_bits";
            inputs.arguments=and_mask(rd(sig),32);
            return true;
        }
        const bool filtered=attrs.size()==1 && attrs.front()->name()=="vfe.field_order.2";
        if (!filtered && (attrs.size()!=1 || (attrs.front()->name()!="vfe.hard_intervals.6" &&
                                attrs.front()->name()!="vfe.hard_intervals.9"))) return true;
        for (auto* op : lst(block,"Constraint_items")) {
            auto operands=lst(op,"Operands");
            if (operands.size()!=2 || !operands[1] || operands[1]->object_type()!=OT::RefObj) continue;
            auto* rhs=operands[1];
            auto* io=ref1(rhs,"Actual_group");
            if (!io || io->object_type()!=OT::IoDecl) continue;
            auto sig=sig_by_node_.find(io);
            if (!cur_fn_ || io->parent!=cur_fn_->node || io->name()!=rhs->name() ||
                io->get_field_int("VpiDirection")!=V::VpiInput || sig==sig_by_node_.end() ||
                sig->second->vkind || !sig->second->w || sig->second->w>32 ||
                (filtered ? (sig->second->w!=32 || !sig->second->sgn) :
                 op->get_field_int("VpiOpType")!=V::VpiEqOp)) return false;
            if (!inputs.names.empty()) {
                inputs.parameters += ", ";
                inputs.arguments += ", ";
            }
            const auto name="_input_"+std::to_string(inputs.names.size());
            if (!inputs.names.emplace(rhs,name).second) return false;
            inputs.parameters += "uint64_t "+name;
            inputs.arguments += and_mask(rd(sig->second),sig->second->w);
        }
        return filtered || !inputs.names.empty();
    }

    // Match declaration identity as well as member spelling. In an
    // inline constraint a receiver member can shadow the caller root,
    // so a matching text prefix alone is not sufficient.
    std::string object_relation_field(Node* lhs, Node* call, Cls* scope) {
        if (!lhs || !call) return {};
        if (lhs->object_type()==OT::RefObj && !ref1(lhs,"Actual_group")) return lhs->name();
        auto* prefix=ref1(call,"Prefix");
        if (!bound_draw_path(prefix) || lhs->object_type()!=OT::HierPath || !bound_draw_path(lhs)) return {};
        auto path=lst(lhs,"Path_elems");
        auto base=lst(prefix,"Path_elems");
        if (prefix->object_type()==OT::RefObj) base=std::span<Node* const>(&prefix,1);
        if (base.empty() || path.size()!=base.size()+1 ||
            ref1(base[0],"Actual_group")!=ref1(path[0],"Actual_group")) return {};
        uint64_t parameter=0;
        const auto root=base[0]->name();
        if (scope->find_field(root) || scope->find_arr_field(root) || scope->find_param(root,parameter)) return {};
        for (size_t i=0;i<base.size();++i)
            if (path[i]->name()!=base[i]->name()) return {};
        return path.back()->name();
    }

    // Preserve the source comparison as a postcondition as well as
    // intersecting the finite integral domain used for sampling.
    static bool restrict_interval(RandDomain& domain, Node* op, int64_t value) {
        std::string cmp;
        switch (op->get_field_int("VpiOpType")) {
            case V::VpiEqOp:
                domain.lo = std::max(domain.lo, value);
                domain.hi = std::min(domain.hi, value);
                cmp = "=="; break;
            case V::VpiLtOp: domain.hi = std::min(domain.hi, value - 1); cmp = "<"; break;
            case V::VpiLeOp: domain.hi = std::min(domain.hi, value); cmp = "<="; break;
            case V::VpiGtOp: domain.lo = std::max(domain.lo, value + 1); cmp = ">"; break;
            case V::VpiGeOp: domain.lo = std::max(domain.lo, value); cmp = ">="; break;
            default: return false;
        }
        domain.comparisons.push_back(cmp + std::to_string(value) + "LL");
        return true;
    }

    // The frontend has removed the identical receiver prefix. Validate
    // the remaining collection, slot and scalar member independently.
    bool collect_handle_slot(Node* block, Domains& domains) {
        auto* a=domains.handles;
        auto ops=lst(block,"Constraint_items");
        if (!a || !block->get_field_bool("VpiIsConstraintEnabled") || ops.empty()) return false;
        for (auto* op:ops) {
            if (!op || op->object_type()!=OT::Operation) return false;
            auto args=lst(op,"Operands");
            if (args.size()!=2 || !args[0] || !args[1] || args[0]->object_type()!=OT::HierPath ||
                args[1]->object_type()!=OT::Constant) return false;
            auto path=lst(args[0],"Path_elems");
            if (path.size()!=2 || !path[0] || !path[1] || path[0]->object_type()!=OT::BitSelect ||
                path[0]->name()!=a->sv_name || path[1]->object_type()!=OT::RefObj ||
                ref1(path[1],"Actual_group")) return false;
            auto index=interval_bound(ref1(path[0],"VpiIndex"));
            if (!index || (domains.slot && *domains.slot!=*index)) return false;
            domains.slot=*index;
            auto* f=scalar_target(a->elem_cls,a->elem_cls,path[1]->name());
            if (!f || f->static_prop || !integral_leaf(f->node)) return false;
            auto bound=interval_bound(args[1]);
            if (!bound) {
                // Sized decimal literals are unsigned. Restrict these
                // comparisons to unsigned fields and lossless literals.
                auto text=args[1]->get_field_string("VpiValue");
                auto width=args[1]->get_field_int("VpiSize");
                if (f->sgn || !text.starts_with("DEC:") || width<1 || width>32) return false;
                uint64_t n=0;
                const auto end=text.data()+text.size();
                auto parsed=std::from_chars(text.data()+4,end,n);
                if (parsed.ec!=std::errc{} || parsed.ptr!=end || n>maskv(width)) return false;
                bound=static_cast<int64_t>(n);
            }
            auto& term=domains.projections.try_emplace(f,integral_domain(f->w,f->sgn)).first->second;
            if (!restrict_interval(term,op,*bound)) return false;
        }
        return true;
    }

    // Recognize only a complete, zero-based adjacent chain. Revalidate
    // declaration identity, binder and the i!=0 guard on packed input.
    bool collect_fixed_objects(Node* block,Cls* scope,Domains& domains) {
        auto* a=domains.handles;
        auto items=lst(block,"Constraint_items");
        if (!a || a->akind || a->lo!=0 || a->depth<1 || a->depth>4096 || !a->axes.empty() ||
            !block->get_field_bool("VpiIsConstraintEnabled") || items.empty() || !items.front() ||
            lst(scope->node,"Constraints").size()!=1 || scope->arr_fields.size()!=1) return false;
        auto* child=a->elem_cls;
        if (!child || child->fields.size()!=1 || !lst(child->node,"Constraints").empty()) return false;
        auto* f=child->fields.front();
        if (f->static_prop || f->sgn || f->vkind || !f->w || f->w>32 ||
            f->node->object_type()!=OT::BitVar || f->node->get_field_int("VpiRandType")!=2) return false;
        auto is_array=[&](Node* n){
            auto* decl=ref1(n,"Actual_group");
            return n && decl && decl->parent==scope->node && n->name()==a->sv_name &&
                decl->name()==a->sv_name && decl->object_type()==OT::ArrayVar;
        };
        Node* index=nullptr;
        auto bound=[&](Node* n){
            return n && index && n->object_type()==OT::RefObj &&
                n->name()==index->name() && ref1(n,"Actual_group")==index;
        };
        auto match=[&](Node* path,int64_t offset) {
            if (!path || path->object_type()!=OT::HierPath) return false;
            auto parts=lst(path,"Path_elems");
            if (parts.size()!=2 || !parts[0] || !parts[1] || parts[0]->object_type()!=OT::BitSelect ||
                !is_array(parts[0]) || parts[1]->object_type()!=OT::RefObj ||
                ref1(parts[1],"Actual_group") || parts[1]->name()!=f->sv_name) return false;
            auto* sub=ref1(parts[0],"VpiIndex");
            if (!index) return interval_bound(sub)==offset;
            if (!offset) return bound(sub);
            if (!sub || sub->object_type()!=OT::Operation || sub->get_field_int("VpiOpType")!=V::VpiSubOp)
                return false;
            auto args=lst(sub,"Operands");
            return args.size()==2 && bound(args[0]) && interval_bound(args[1])==1;
        };
        if (items.front()->object_type()==OT::ConstrForeach) {
            auto* group=items.front();
            auto binders=lst(group,"VpiLoopVars");
            auto body=lst(group,"Constraint_exprs");
            if (items.size()!=1 || !is_array(ref1(group,"Variable")) || binders.size()!=1 ||
                !(index=binders[0]) || index->object_type()!=OT::IntVar || body.size()!=1 || !body[0]) return false;
            auto* item=body[0];
            if (item->object_type()==OT::Operation && item->get_field_int("VpiOpType")==V::VpiInsideOp) {
                auto args=lst(item,"Operands");
                if (args.size()!=2 || !match(args[0],0) || !args[1] || args[1]->object_type()!=OT::Range) return false;
                auto lo=interval_bound(ref1(args[1],"Left_expr")),hi=interval_bound(ref1(args[1],"Right_expr"));
                if (!lo || !hi || *lo>*hi || static_cast<uint64_t>(*hi)>maskv(f->w)) return false;
                auto d=integral_domain(f->w,false);
                d.lo=*lo; d.hi=*hi;
                d.comparisons={">="+std::to_string(*lo)+"LL","<="+std::to_string(*hi)+"LL"};
                domains.projections.emplace(f,std::move(d));
                return true;
            }
            auto* guard=ref1(item,"Condition");
            if (item->object_type()!=OT::ConstrIf || !guard || guard->object_type()!=OT::Operation ||
                guard->get_field_int("VpiOpType")!=V::VpiNeqOp) return false;
            auto args=lst(guard,"Operands");
            if (args.size()!=2 || !bound(args[0]) || interval_bound(args[1])!=0) return false;
            items=lst(item,"Constraint_exprs");
            if (items.size()!=1) return false;
        } else if (items.size()!=static_cast<size_t>(a->depth-1)) return false;
        int64_t pos=0;
        for (auto* item:items) {
            if (!item || item->object_type()!=OT::Operation || item->get_field_int("VpiOpType")!=V::VpiLtOp)
                return false;
            auto args=lst(item,"Operands");
            if (args.size()!=2 || !match(args[0],index ? -1:pos) || !match(args[1],index ? 0:pos+1)) return false;
            ++pos;
        }
        domains.increasing=f;
        return true;
    }

    // A strictly increasing sequence is a sorted subset. Split the
    // domain at frozen entries, then use Floyd's subset algorithm in
    // each open gap. Aliased handles cannot be strictly ordered.
    std::string increasing_objects(Arr* array,Sig* field) {
        const auto f=field->cpp;
        return "      {\n"
               "        const auto& _rows=this->"+array->cpp+";\n"
               "        constexpr size_t _n="+std::to_string(array->depth)+";\n"
               "        std::array<uint64_t,_n> _values{};\n"
               "        std::map<const void*,bool> _identities;\n"
               "        size_t _start=0; uint64_t _floor=0;\n"
               "        for (size_t _i=0;_i<=_n;++_i) {\n"
               "          uint64_t _bound="+lit(1ULL<<field->w)+";\n"
               "          if (_i<_n) {\n"
               "            auto& _row=_rows[_i];\n"
               "            if (!_row || !_identities.emplace(_row.get(),true).second) return false;\n"
               "            if (_rand_enabled_"+array->cpp+" && _row->_rand_enabled_"+f+") continue;\n"
               "            _values[_i]=_bound=_row->"+f+";\n"
               "          }\n"
               "          const size_t _need=_i-_start;\n"
               "          if (_bound<_floor+_need) return false;\n"
               "          std::map<uint64_t,bool> _subset;\n"
               "          for (uint64_t _j=_bound-_need;_j<_bound;++_j) {\n"
               "            auto _r=std::uniform_int_distribution<uint64_t>(_floor,_j)(_rng);\n"
               "            if (!_subset.emplace(_r,true).second) _subset.emplace(_j,true);\n"
               "          }\n"
               "          for (const auto& _pair:_subset) _values[_start++]=_pair.first;\n"
               "          _start=_i+1; _floor=_bound+1;\n"
               "        }\n"
               "        for (size_t _i=1;_i<_n;++_i) if (_values[_i-1]>=_values[_i]) return false;\n"
               "        for (size_t _i=0;_i<_n;++_i) if (_rand_enabled_"+array->cpp+" && _rows[_i]->_rand_enabled_"+f+")\n"
               "          _rows[_i]->"+f+"=static_cast<"+stype(field->w)+">(_values[_i]);\n"
               "      }\n";
    }

    bool collect_handle_foreach(Node* block, Domains& domains,Cls* owner=nullptr) {
        auto* a=domains.handles;
        auto items=lst(block,"Constraint_items");
        if (!a || !block->get_field_bool("VpiIsConstraintEnabled") ||
            (items.size()!=1 && (!owner || items.size()!=2)) || !items[0] ||
            items[0]->object_type()!=OT::ConstrForeach || !domains.peer_handles.empty()) return false;
        auto* loop=items[0];
        Node* decl=nullptr;
        if (owner) {
            for (auto* v:lst(owner->node,"Variables")) if (v->name()==a->sv_name) decl=v;
            if (!decl || owner->find_arr_field(a->sv_name)!=a || !a->akind ||
                block->get_field_int("VpiAllocScheme")!=2) return false;
            if (items.size()==2) {
                auto* op=items[1];
                if (!op || op->object_type()!=OT::Operation || op->get_field_int("VpiOpType")!=V::VpiEqOp)
                    return false;
                auto args=lst(op,"Operands");
                if (args.size()!=2 || !args[0] || args[0]->object_type()!=OT::FuncCall ||
                    args[0]->name()!="vfe.array.size") return false;
                auto parts=lst(args[0],"Tf_call_args");
                if (parts.size()!=1 || !parts[0] || ref1(parts[0],"Actual_group")!=decl) return false;
                RandDomain* domain=nullptr;
                int width=0;
                if (!array_term(op,owner,owner,domains,domain,width)) return false;
            }
        }
        auto* var=ref1(loop,"Variable");
        auto binder=lst(loop,"VpiLoopVars");
        auto ops=lst(loop,"Constraint_exprs");
        if (!var || var->object_type()!=OT::RefObj || ref1(var,"Actual_group")!=decl ||
            var->name()!=a->sv_name || binder.size()!=1 || !binder[0] ||
            binder[0]->object_type()!=OT::IntVar || binder[0]->name().empty() ||
            binder[0]->name()==a->sv_name || ops.empty()) return false;
        for (auto* op:ops) {
            if (!op || op->object_type()!=OT::Operation) return false;
            auto args=lst(op,"Operands");
            if (args.size()!=2 || !args[0] || args[0]->object_type()!=OT::RefObj ||
                (!owner && ref1(args[0],"Actual_group"))) return false;
            auto* field=scalar_target(a->elem_cls,a->elem_cls,args[0]->name());
            if (owner && (!field || ref1(args[0],"Actual_group")!=field->node)) return false;
            const auto bound=interval_bound(args[1]);
            if (!field || !bound || !integral_leaf(field->node) || field->static_prop) return false;
            auto& term=domains.projections.try_emplace(field,integral_domain(field->w,field->sgn)).first->second;
            if (!restrict_interval(term,op,*bound)) return false;
        }
        return true;
    }

#include "cpp_codegen_alignment.inc"

    // The C# producer retains the declaring field and the exact enum
    // constant identities. Restrict wide fields to finite low supports
    // or a nonzero predicate whose sampler can retain every high bit.
    static bool packed_set(Node* block,Cls* scope,Cls* dynamic,Domains& d) {
        const auto items=lst(block,"Constraint_items");
        if (!block->get_field_bool("VpiIsConstraintEnabled") || items.empty()) return false;
        for (auto* op:items) {
            if (!op || op->object_type()!=OT::Operation) return false;
            const auto parts=lst(op,"Operands");
            if (parts.size()<2 || !parts[0] || parts[0]->object_type()!=OT::RefObj) return false;
            auto* f=scope->find_field(parts[0]->name());
            if (!f || f!=dynamic->find_field(parts[0]->name()) || !f->node ||
                f->node!=ref1(parts[0],"Actual_group") || f->sgn || f->vkind || f->static_prop ||
                !f->w || f->node->get_field_int("VpiRandType")!=2) return false;
            auto* spec=enum_type(f);
            if (!spec && f->node->object_type()!=OT::BitVar && f->node->object_type()!=OT::LogicVar) return false;
            const auto kind=op->get_field_int("VpiOpType");
            RandSet values;
            for (size_t i=1;i<parts.size();++i) {
                auto* atom=parts[i];
                if (!atom) return false;
                if (spec) {
                    auto* label=ref1(atom,"Actual_group");
                    const auto labels=lst(spec,"Enum_consts");
                    if (atom->object_type()!=OT::RefObj || !label || label->name()!=atom->name() ||
                        std::find(labels.begin(),labels.end(),label)==labels.end()) return false;
                    auto value=enum_number(label,f);
                    if (!value) return false;
                    values.emplace_back(*value,*value);
                } else {
                    if (atom->object_type()!=OT::Constant || atom->get_field_int("VpiSize")!=32) return false;
                    auto text=atom->get_field_string("VpiValue");
                    if (!text.starts_with("UINT:")) return false;
                    uint32_t value=0;
                    auto end=text.data()+text.size();
                    auto parsed=std::from_chars(text.data()+5,end,value);
                    if (parsed.ec!=std::errc{} || parsed.ptr!=end || value>INT32_MAX) return false;
                    values.emplace_back(value,value);
                }
            }
            if (kind!=V::VpiInsideOp && (spec || values.size()!=1 ||
                (kind!=V::VpiLtOp && kind!=V::VpiGtOp && kind!=V::VpiEqOp))) return false;
            const auto bound=values.front().first;
            if (f->w>64) {
                if (kind!=V::VpiGtOp || bound!=0 || scope!=dynamic || scope->base) return false;
                d.wide_nonzero.insert(f);
                continue;
            }
            // For equality, membership and upper bounds on wider fields
            // every feasible result still fits a nonnegative int32.
            if (kind==V::VpiGtOp && f->w>62) return false;
            auto& dest=d.scalars.try_emplace(f,integral_domain(std::min<unsigned>(62,f->w),false)).first->second;
            if (kind==V::VpiInsideOp) dest.memberships.push_back(std::move(values));
            else if (!restrict_interval(dest,op,bound)) return false;
        }
        return true;
    }

    // Reject rank or binding drift at the packed graph boundary. Fixed
    // matrices are flattened in row-major order. Ragged matrices must keep
    // their runtime row lengths and cannot use a rectangular stride.
    static bool row_block(Node* block,Cls* scope,Cls* dynamic,Domains& d) {
        const auto terms=lst(block,"Constraint_items"), vars=lst(scope->node,"Variables");
        if (terms.empty() || !block->get_field_bool("VpiIsConstraintEnabled")) return false;
        for (auto* op:terms) {
            if (!op || op->object_type()!=OT::Operation) return false;
            const auto parts=lst(op,"Operands");
            if (parts.size()<5 || !parts[0] || parts[0]->object_type()!=OT::RefObj) return false;
            auto* node=ref1(parts[0],"Actual_group");
            auto* a=scope->find_arr_field(parts[0]->name());
            if (!node || node->object_type()!=OT::ArrayVar || node->name()!=parts[0]->name() ||
                std::find(vars.begin(),vars.end(),node)==vars.end() || !a ||
                a!=dynamic->find_arr_field(node->name()) || !d.arrays.contains(a) || a->ew!=32 ||
                !a->esgn || a->akind==3 || (!a->akind && (a->lo!=0 || a->left!=0))) return false;
            const bool flat=a->fixed_axes.size()==2;
            if (flat && (a->akind || a->fixed_axes[0].first || a->fixed_axes[1].first)) return false;
            if (!a->axes.empty() && (a->axes.size()!=2 || a->axes[1].first || a->axes[1].descending))
                return false;
            std::vector<uint32_t> values;
            for (size_t i=1;i<parts.size();++i) {
                auto n=interval_bound(parts[i]);
                if (!n) return false;
                values.push_back(static_cast<uint32_t>(*n));
            }
            auto& s=d.arrays.at(a);
            const auto kind=op->get_field_int("VpiOpType");
            if (values[0]!=0) {
                if (values.size()!=4 || flat || kind!=V::VpiEqOp || s.affine || !s.cells.empty() ||
                    (a->axes.empty() ? !a->akind || values[0]!=1 || values[2]!=0 : values[0]!=2)) return false;
                s.affine=std::array{values[1],values[2],values[3]};
            } else {
                values.erase(values.begin()); // Point rule, followed by two coordinates.
                if (s.affine || (!flat && a->axes.empty()) ||
                    (flat && (values[0]>=a->fixed_axes[0].second || values[1]>=a->fixed_axes[1].second))) return false;
                auto& domain=s.cells.try_emplace(std::pair{values[0],values[1]},integral_domain(32,true)).first->second;
                if (kind==V::VpiInsideOp) {
                    RandSet points;
                    for (size_t i=2;i<values.size();++i) points.emplace_back(values[i],values[i]);
                    domain.memberships.push_back(std::move(points));
                } else if (values.size()!=3 || !restrict_interval(domain,op,values[2])) return false;
            }
        }
        return true;
    }

    // Bind a fixed-grid constraint to the exact class array and loop
    // declarations. A predecessor edge is meaningful only on its own axis.
    static bool grid_block(Node* block,Cls* scope,Cls* dynamic,Domains& d) {
        auto items=lst(block,"Constraint_items");
        if (!block->get_field_bool("VpiIsConstraintEnabled") || items.size()!=1 ||
            !items[0] || items[0]->object_type()!=OT::ConstrForeach) return false;
        auto* loop=items[0];
        auto* ref=ref1(loop,"Variable");
        if (!ref || ref->object_type()!=OT::RefObj) return false;
        auto* a=scope->find_arr_field(ref->name());
        const auto indices=lst(loop,"VpiLoopVars");
        if (!a || a!=dynamic->find_arr_field(ref->name()) || !d.arrays.contains(a) ||
            a->akind || a->esgn || a->ew>31 || a->fixed_axes.size()!=indices.size() ||
            indices.size()<2 || indices.size()>8 || lst(loop,"Constraint_exprs").empty()) return false;
        auto* storage=ref1(ref,"Actual_group");
        const auto vars=lst(scope->node,"Variables");
        if (!storage || storage->name()!=ref->name() || storage->object_type()!=OT::ArrayVar ||
            std::find(vars.begin(),vars.end(),storage)==vars.end()) return false;
        auto& s=d.arrays.at(a);
        if (s.grid) return false;
        s.grid=true;
        std::set<std::string> names;
        for (size_t i=0;i<indices.size();++i)
            if (a->fixed_axes[i].first!=0 || !indices[i] || indices[i]->object_type()!=OT::IntVar ||
                indices[i]->name().empty() || !names.insert(indices[i]->name()).second) return false;
        for (auto* op:lst(loop,"Constraint_exprs")) {
            if (!op || op->object_type()!=OT::Operation) return false;
            const auto parts=lst(op,"Operands");
            if (parts.size()<2 || !parts[0] || !parts[1] || parts[0]->object_type()!=OT::RefObj ||
                parts[0]->name()!=storage->name() || ref1(parts[0],"Actual_group")!=storage) return false;
            const auto kind=op->get_field_int("VpiOpType");
            if (kind==V::VpiLeOp || kind==V::VpiGeOp) {
                auto bound=unsigned_endpoint(parts[1],a->ew);
                if (parts.size()!=2 || !bound || !restrict_interval(s.each,op,*bound)) return false;
                continue;
            }
            if (kind!=V::VpiGtOp || parts.size()>3 || parts[1]->object_type()!=OT::RefObj) return false;
            auto binding=std::find(indices.begin(),indices.end(),ref1(parts[1],"Actual_group"));
            if (binding==indices.end() || (*binding)->name()!=parts[1]->name()) return false;
            auto delta=parts.size()==3 ? unsigned_endpoint(parts[2],a->ew) : std::optional<int64_t>{0};
            if (!delta || !s.gaps.emplace(binding-indices.begin(),*delta+1).second) return false;
        }
        return true;
    }

    static bool equality_choice(Node* block, Cls* scope, Cls* dynamic, Domains& d) {
        auto items=lst(block,"Constraint_items");
        if (d.choice[0] || !block->get_field_bool("VpiIsConstraintEnabled") || items.size()!=1 ||
            !items[0] || items[0]->object_type()!=OT::Operation ||
            items[0]->get_field_int("VpiOpType")!=V::VpiLogOrOp) return false;
        auto pair=lst(items[0],"Operands");
        if (pair.size()!=2) return false;
        Sig* fields[4]{};
        unsigned index=0;
        for (auto* eq:pair) {
            if (!eq || eq->object_type()!=OT::Operation || eq->get_field_int("VpiOpType")!=V::VpiEqOp ||
                lst(eq,"Operands").size()!=2) return false;
            for (auto* side:lst(eq,"Operands")) {
                if (!side || side->object_type()!=OT::RefObj) return false;
                auto* f=scalar_target(scope,dynamic,side->name());
                if (!f || f->node->object_type()!=OT::IntVar || !f->sgn || f->w!=32 || f->static_prop ||
                    (ref1(side,"Actual_group") && ref1(side,"Actual_group")!=f->node)) return false;
                fields[index++]=f;
                d.scalars.try_emplace(f,integral_domain(32,true));
            }
        }
        if (fields[0]==fields[1] || fields[2]==fields[3]) return false;
        for (unsigned i=0;i<2;++i) for (unsigned j=2;j<4;++j)
            if (fields[i]==fields[j] && fields[1-i]!=fields[5-j]) {
                d.choice={fields[i],fields[1-i],fields[5-j]};
                return true;
            }
        return false;
    }

    // Validate and stage all three candidates before descending into a
    // child. Generic scalar sampling must never overwrite a joint draw.
    bool emit_choice(const Domains& d,std::string& sample,std::string& verify,std::string& commit) {
        std::string bounds,outputs;
        for (auto* f:d.choice) {
            const auto& domain=d.scalars.at(f);
            const auto legal=allowed_intervals(domain);
            if (legal.empty()) return false;
            if (legal.size()!=1) return false;
            const auto [lo,hi]=legal.front();
            const auto value="_next_"+f->cpp, enabled="_rand_enabled_"+f->cpp;
            const auto state="vsim_sext("+f->cpp+",32)";
            sample+="      int64_t "+value+"=0;\n";
            bounds+=",{"+enabled+" ? "+std::to_string(lo)+"LL : "+state+","+
                enabled+" ? "+std::to_string(hi)+"LL : "+state+"}";
            outputs+=","+value;
            verify+=predicates(domain,value);
            verify+="      if ("+value+"<"+std::to_string(lo)+"LL || "+value+">"+std::to_string(hi)+"LL || (!"+
                    enabled+" && "+value+"!="+state+")) return false;\n";
            commit+="      if ("+enabled+") "+f->cpp+"=static_cast<uint32_t>("+value+");\n";
        }
        sample+="      if (!vsim_rt::draw_equal_choice(_rng"+bounds+outputs+")) return false;\n";
        verify+="      if (_next_"+d.choice[0]->cpp+"!=_next_"+d.choice[1]->cpp+" && _next_"+
                d.choice[0]->cpp+"!=_next_"+d.choice[2]->cpp+") return false;\n";
        return true;
    }

    // Solve order changes the distribution of coupled variables. Preserve
    // storage, coordinate and member identity separately. Independent leaves
    // have a product measure, so no RNG-call ordering is required for them.
    bool element_order(Node* block,Cls* c,Domains& d) {
        auto items=lst(block,"Constraint_items");
        if (items.size()!=1 || !items[0] || !block->get_field_bool("VpiIsConstraintEnabled") || c->base)
            return false;
        auto declared=lst(c->node,"Variables");
        auto storage=[&](Node* ref)->Node* {
            auto* v=ref ? ref1(ref,"Actual_group"):nullptr;
            if (!v || ref->name()!=v->name() || v->get_field_int("VpiRandType")!=2 ||
                std::find(declared.begin(),declared.end(),v)==declared.end()) return nullptr;
            return v;
        };
        auto fixed=[&](Node* v)->Arr* {
            if (!v || v->object_type()!=OT::ArrayVar) return nullptr;
            auto* a=c->find_arr_field(v->name());
            if (!a || !d.arrays.contains(a) || a->akind || a->lo || !a->axes.empty() ||
                a->ew>32 || a->fixed_axes.size()>1 || a->depth<1 || a->depth>256) return nullptr;
            return a;
        };
        Node* binder=nullptr;
        Node* target=nullptr;
        Arr* a=nullptr;
        if (items[0]->object_type()==OT::ConstrForeach) {
            auto* loop=items[0];
            auto vars=lst(loop,"VpiLoopVars");
            auto* ref=ref1(loop,"Variable");
            if (!ref || ref->object_type()!=OT::RefObj || vars.size()!=1 || !vars[0] ||
                vars[0]->object_type()!=OT::IntVar || !(a=fixed(target=storage(ref)))) return false;
            binder=vars[0];
            items=lst(loop,"Constraint_exprs");
        }
        if (items.empty() || !items.front() || items.front()->object_type()!=OT::ConstraintOrdering) return false;
        using Key=Domains::Element;
        auto endpoint=[&](Node* expr,int64_t index)->std::optional<Key> {
            if (!expr) return {};
            Node* member=nullptr;
            if (expr->object_type()==OT::HierPath) {
                auto path=lst(expr,"Path_elems");
                if (path.size()!=2 || !path[0] || !path[1] || path[1]->object_type()!=OT::RefObj ||
                    !(member=ref1(path[1],"Actual_group")) || member->name()!=path[1]->name()) return {};
                expr=path[0];
            }
            auto* v=storage(expr);
            if (!v) return {};
            if (expr->object_type()==OT::RefObj && !member && integral_leaf(v)) {
                auto* f=c->find_field(v->name());
                if (f && f->node==v && f->w<=32) return Key{v,-1,nullptr};
                return {};
            }
            auto* arr=fixed(v);
            if (!arr || expr->object_type()!=OT::BitSelect) return {};
            auto* sub=ref1(expr,"VpiIndex");
            if (binder) {
                if (v!=target || !sub || sub->object_type()!=OT::RefObj ||
                    sub->name()!=binder->name() || ref1(sub,"Actual_group")!=binder) return {};
            } else {
                auto literal=interval_bound(sub);
                if (!literal || *literal>=arr->depth) return {};
                index=*literal;
            }
            auto leaves=lst(v,"Variables");
            if (leaves.size()!=1 || !leaves[0]) return {};
            if (member) {
                auto* type=unwrap_ts(ref1(leaves[0],"Typespec"));
                if (!type || type->object_type()!=OT::StructTypespec || ts_width(type)!=arr->ew) return {};
                auto fields=lst(type,"Members");
                if (std::find(fields.begin(),fields.end(),member)==fields.end()) return {};
            } else if (!integral_leaf(leaves[0])) return {};
            return Key{v,index,member};
        };
        auto predicate=[&](Node* op,RandDomain& domain) {
            if (!op || op->object_type()!=OT::Operation || !a || a->esgn || a->ew>31) return false;
            auto args=lst(op,"Operands");
            if (args.size()<2 || endpoint(args[0],0)!=Key{target,0,nullptr}) return false;
            auto kind=op->get_field_int("VpiOpType");
            if (kind==V::VpiEqOp) {
                auto bound=unsigned_endpoint(args[1],a->ew);
                return args.size()==2 && bound && restrict_interval(domain,op,*bound);
            }
            if (kind!=V::VpiInsideOp) return false;
            RandSet set;
            for (auto* term:args.subspan(1)) {
                if (!term) return false;
                const bool range=term->object_type()==OT::Range;
                auto lo=unsigned_endpoint(range ? ref1(term,"Left_expr"):term,a->ew);
                auto hi=range ? unsigned_endpoint(ref1(term,"Right_expr"),a->ew):lo;
                if (!lo || !hi || *lo>*hi) return false;
                set.emplace_back(*lo,*hi);
            }
            domain.memberships.push_back(std::move(set));
            return true;
        };
        for (auto* term:items) {
            if (!term) return false;
            if (term->object_type()==OT::ConstraintOrdering) {
                auto before=lst(term,"Solve_befores"),after=lst(term,"Solve_afters");
                if (before.size()!=1 || after.empty()) return false;
                for (int64_t i=0;i<(a?a->depth:1);++i) {
                    auto source=endpoint(before.front(),i);
                    if (!source) return false;
                    for (auto* val:after) {
                        auto dest=endpoint(val,i);
                        if (!dest || source==dest || d.precedence.size()>=4096) return false;
                        d.precedence[*source].insert(*dest);
                    }
                }
            } else if (a && term->object_type()==OT::ConstrIfElse) {
                auto* cond=ref1(term,"Condition");
                if (d.ordered_field || !cond || cond->object_type()!=OT::Operation ||
                    cond->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
                auto args=lst(cond,"Operands"),yes=lst(term,"Constraint_exprs"),no=lst(term,"Else_constraint_exprs");
                if (args.size()!=2 || yes.size()!=1 || no.size()!=1) return false;
                auto* v=storage(args[0]);
                auto* mode=v ? c->find_field(v->name()):nullptr;
                auto value=interval_bound(args[1]);
                if (!mode || !value || mode->node!=v || mode->sgn || !mode->w || mode->w>31 ||
                    *value>static_cast<int64_t>(maskv(mode->w))) return false;
                d.scalars.try_emplace(mode,integral_domain(mode->w,false));
                for (int64_t i=0;i<a->depth;++i)
                    if (!d.precedence[Key{v,-1,nullptr}].contains(Key{target,i,nullptr})) return false;
                d.ordered_field=mode;
                d.ordered_array=a;
                d.match=*value;
                d.on_match=d.otherwise=integral_domain(a->ew,false);
                if (!predicate(yes[0],d.on_match) || !predicate(no[0],d.otherwise)) return false;
            } else if (!a || !predicate(term,d.arrays.at(a).each)) return false;
        }
        return true;
    }

    static bool valid_precedence(const Domains& d) {
        // Kahn's algorithm avoids recursion on long chains of elements.
        std::map<Domains::Element,size_t> incoming;
        for (const auto& [source,edges]:d.precedence) {
            incoming.try_emplace(source,0);
            for (const auto& dest:edges) ++incoming[dest];
        }
        std::vector<Domains::Element> ready;
        for (const auto& [v,count]:incoming) if (!count) ready.push_back(v);
        size_t visited=0;
        while (!ready.empty()) {
            auto node=ready.back();
            ready.pop_back();
            ++visited;
            auto pos=d.precedence.find(node);
            if (pos!=d.precedence.end()) for (const auto& dest:pos->second)
                if (!--incoming[dest]) ready.push_back(dest);
        }
        return visited==incoming.size();
    }

    bool collect_block(Node* block, Cls* scope, Cls* dynamic, Domains& domains,
                       const InlineInputs* inputs=nullptr) {
        auto attrs = lst(block, "Attributes");
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.packed_set.1")
            return packed_set(block,scope,dynamic,domains);
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.row_domain.1")
            return row_block(block,scope,dynamic,domains);
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.grid.1")
            return grid_block(block,scope,dynamic,domains);
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.equality_choice.1")
            return equality_choice(block,scope,dynamic,domains);
        // A source-declared empty conjunction is true. Never treat an
        // untagged block or one with unrecognized children as empty.
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.empty_constraint.1")
            return block->get_field_bool("VpiIsConstraintEnabled") && lst(block,"Constraint_items").empty();
        if (attrs.size()==1 && attrs.front()->name()=="vfe.unsigned_bounds.1")
            return !domains.ordered && unsigned_terms(block,scope,dynamic,domains,inputs);
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.unique_array.1") {
            auto items=lst(block,"Constraint_items");
            if (!block->get_field_bool("VpiIsConstraintEnabled") || items.empty() || !items.front() ||
                items.front()->object_type()!=OT::Operation ||
                items.front()->get_field_int("VpiOpType")!=V::VpiListOp) return false;
            auto refs=lst(items.front(),"Operands");
            if (refs.size()!=1 || !refs[0] || refs[0]->object_type()!=OT::RefObj) return false;
            auto* field=ref1(refs[0],"Actual_group");
            auto* a=scope->find_arr_field(refs[0]->name());
            auto vars=lst(scope->node,"Variables");
            if (!a || !field || field->name()!=refs[0]->name() || field->object_type()!=OT::ArrayVar ||
                std::find(vars.begin(),vars.end(),field)==vars.end() || dynamic->find_arr_field(field->name())!=a ||
                !domains.arrays.contains(a) || a->akind || !a->axes.empty() || a->fixed_axes.size()>1 ||
                a->depth<1 || a->depth>4096 || a->ew>32 || a->esgn) return false;
            auto& seq=domains.arrays.at(a);
            if (!seq.distinct.empty()) return false;
            // A common domain yields an exact permutation. Never merge
            // non-equivalent element domains into a union or intersection.
            std::vector<RandDomain> bounds(a->depth,integral_domain(a->ew,false));
            for (auto* op:items.subspan(1)) {
                if (!op || op->object_type()!=OT::Operation) return false;
                auto pair=lst(op,"Operands");
                if (pair.size()!=2 || !pair[0] || pair[0]->object_type()!=OT::BitSelect ||
                    pair[0]->name()!=field->name() || ref1(pair[0],"Actual_group")!=field) return false;
                auto ix=interval_bound(ref1(pair[0],"VpiIndex")),bound=interval_bound(pair[1]);
                if (!ix || !bound || *ix<a->lo || *ix>=a->lo+a->depth ||
                    !restrict_interval(bounds[*ix-a->lo],op,*bound)) return false;
            }
            const auto& common=bounds.front();
            for (const auto& d:bounds) if (d.lo!=common.lo || d.hi!=common.hi) return false;
            seq.each.lo=std::max(seq.each.lo,common.lo);
            seq.each.hi=std::min(seq.each.hi,common.hi);
            seq.each.comparisons.insert(seq.each.comparisons.end(),common.comparisons.begin(),common.comparisons.end());
            for (int64_t i=0;i<a->depth;++i) seq.distinct.push_back(i);
            seq.whole_unique=true;
            return true;
        }
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.unique_elements.1") {
            const auto items=lst(block,"Constraint_items");
            if (!block->get_field_bool("VpiIsConstraintEnabled") || items.size()!=1 || !items[0] ||
                items[0]->object_type()!=OT::Operation || items[0]->get_field_int("VpiOpType")!=V::VpiListOp) return false;
            Arr* array=nullptr;
            std::vector<int64_t> positions;
            for (auto* item:lst(items[0],"Operands")) {
                if (!item || item->object_type()!=OT::BitSelect) return false;
                auto* a=scope->find_arr_field(item->name());
                const auto index=ordered_literal(ref1(item,"VpiIndex"));
                if (!a || (array && a!=array) || dynamic->find_arr_field(item->name())!=a ||
                    !domains.arrays.contains(a) || a->akind || !a->axes.empty() || a->fixed_axes.size()>1 ||
                    !index || *index<a->lo || *index>=int64_t(a->lo)+a->depth) return false;
                array=a;
                positions.push_back(*index-a->lo);
            }
            if (!array || !domains.arrays.at(array).distinct.empty()) return false;
            domains.arrays.at(array).distinct=std::move(positions);
            return true;
        }
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.member_bounds.1") {
            const auto items=lst(block,"Constraint_items");
            if (items.size()!=1 || !block->get_field_bool("VpiIsConstraintEnabled") ||
                items[0]->get_field_int("VpiOpType")!=V::VpiGeOp) return false;
            auto args=lst(items[0],"Operands");
            if (args.size()!=2 || !args[0] || !args[1] || args[0]->object_type()!=OT::RefObj ||
                args[1]->object_type()!=OT::RefObj) return false;
            auto* a=scope->find_field(args[0]->name());
            auto* b=scope->find_field(args[1]->name());
            return a && b && a->node && b->node && !a->vkind && !b->vkind && !a->static_prop && !b->static_prop &&
                dynamic->find_field(a->sv_name)==a && dynamic->find_field(b->sv_name)==b &&
                a->node->get_field_int("VpiRandType")==3 && b->node->get_field_int("VpiRandType")==1 &&
                !a->sgn && !b->sgn && a->w==b->w && a->w<=16 && a->node->object_type()!=OT::EnumVar &&
                domains.cycle_floor.emplace(a,b).second;
        }
        if (!inputs && ordered_block(block)) {domains.ordered=true;return true;}
        if (inputs && domains.ordered) {
            if (!ordered_block(block,true) || lst(block,"Constraint_items").empty()) return false;
            for (auto* op:lst(block,"Constraint_items")) {
                auto args=lst(op,"Operands");
                if (args.size()!=2 || args[0]->object_type()!=OT::RefObj || ref1(args[0],"Actual_group") ||
                    op->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
                auto* f=scalar_target(scope,dynamic,args[0]->name());
                if (!f) return false;
                if (auto k=interval_bound(args[1]); k && (f->w==32 || *k<=1))
                    domains.captures[f].push_back(std::to_string(*k)+"LL");
                else if (f->w==1 && inputs->names.contains(args[1]))
                    domains.captures[f].push_back(inputs->names.at(args[1]));
                else return false;
            }
            return true;
        }
        if (!inputs && attrs.size()==1 && attrs.front()->name()=="vfe.alignment.1")
            return collect_alignment(block,scope,dynamic,domains);
        if (attrs.size()==1 && (attrs.front()->name()=="vfe.dist.1" || attrs.front()->name()=="vfe.dist.2" ||
                                attrs.front()->name()=="vfe.dist.3" || attrs.front()->name()=="vfe.dist.4")) {
            const auto tag = attrs.front()->name();
            return collect_distribution(block, scope, dynamic, domains, tag=="vfe.dist.2" || tag=="vfe.dist.4",
                                        tag=="vfe.dist.3", tag=="vfe.dist.4");
        }
        const bool filtered=inputs && attrs.size()==1 && attrs.front()->name()=="vfe.field_order.2";
        if (filtered || (attrs.size()==1 && attrs.front()->name()=="vfe.field_order.1")) {
            auto items=lst(block,"Constraint_items");
            if (items.empty() || !block->get_field_bool("VpiIsConstraintEnabled")) return false;
            for (auto* op:items) {
                if (!op || op->object_type()!=OT::Operation) return false;
                auto pair=lst(op,"Operands");
                if (pair.size()!=2) return false;
                Sig* fields[2]{};
                for (unsigned i=0;i<2;++i) {
                    auto* r=pair[i];
                    if (i==1 && filtered && r && (r->object_type()==OT::Constant || ref1(r,"Actual_group"))) {
                        const auto kind=op->get_field_int("VpiOpType");
                        if (kind!=V::VpiGtOp && kind!=V::VpiLtOp) return false;
                        std::string endpoint;
                        if (auto bound=interval_bound(r)) endpoint=std::to_string(*bound)+"LL";
                        else if (inputs->names.contains(r) && !dynamic->find_method("pre_randomize"))
                            endpoint="vsim_sext("+inputs->names.at(r)+",32)";
                        else return false;
                        domains.order_bounds.push_back({fields[0],kind==V::VpiGtOp,endpoint});
                        break;
                    }
                    if (!r || r->object_type()!=OT::RefObj || ref1(r,"Actual_group")) return false;
                    // A non-rand receiver property is state. It fixes one
                    // endpoint for this invocation and must never be written.
                    auto* f=scope->find_field(r->name());
                    if (!f || f!=dynamic->find_field(r->name()) || f->static_prop || !f->sgn ||
                        f->w!=32 || !f->node || f->node->object_type()!=OT::IntVar ||
                        (f->node->get_field_int("VpiRandType")!=1 && f->node->get_field_int("VpiRandType")!=2))
                        return false;
                    domains.scalars.try_emplace(f,integral_domain(32,true));
                    fields[i]=f;
                }
                if (!fields[1]) continue;
                const auto kind=op->get_field_int("VpiOpType");
                if (kind==V::VpiGtOp) std::swap(fields[0],fields[1]);
                else if (kind!=V::VpiLtOp) return false;
                domains.order.emplace_back(fields[0],fields[1]);
            }
            return true;
        }
        if (!inputs && attrs.size()==1 && attrs[0]->name()=="vfe.fixed_objects.1")
            return collect_fixed_objects(block,scope,domains);
        if (inputs && attrs.size()==1 && attrs[0]->name()=="vfe.handle_slot.1")
            return collect_handle_slot(block,domains);
        if (!inputs && scope==dynamic && attrs.size()==1 && attrs[0]->name()=="vfe.handle_members.1")
            return collect_handle_foreach(block,domains,scope);
        if (inputs && attrs.size()==1 && attrs[0]->name()=="vfe.handle_foreach.1")
            return collect_handle_foreach(block,domains);
        const bool functions=!inputs && scope==dynamic && attrs.size()==1 && attrs[0]->name()=="vfe.function_bounds.1";
        const bool implicit=inputs && attrs.size()==1 && attrs[0]->name()=="vfe.hard_intervals.9";
        const bool guarded=inputs && attrs.size()==1 && attrs[0]->name()=="vfe.hard_intervals.8";
        const bool relation=guarded || (inputs && attrs.size()==1 && attrs[0]->name()=="vfe.hard_intervals.7");
        if (attrs.size() != 1 || (!relation && !implicit && !functions && attrs[0]->name() != "vfe.hard_intervals.1" &&
                                  attrs[0]->name() != "vfe.hard_intervals.2" &&
                                  attrs[0]->name() != "vfe.hard_intervals.3" &&
                                  attrs[0]->name() != "vfe.hard_intervals.4" &&
                                  attrs[0]->name() != "vfe.hard_intervals.5" &&
                                  !(inputs==nullptr && attrs[0]->name()=="vfe.soft_intervals.4") &&
                                  !(inputs && attrs[0]->name()=="vfe.hard_intervals.6")) ||
            !block->get_field_bool("VpiIsConstraintEnabled")) return false;
        const bool labels=implicit || attrs[0]->name()=="vfe.hard_intervals.5" || attrs[0]->name()=="vfe.hard_intervals.6";
        auto items=lst(block,"Constraint_items");
        // Guarded selectors are solved separately from unconditional restrictions.
        if (guarded && items.size()!=2) return false;
        for (auto* op : guarded ? items.subspan(1) : items) {
            if (!op || op->object_type()!=OT::Operation ||
                (guarded && op->get_field_int("VpiOpType")!=V::VpiEqOp)) return false;
            auto operands = lst(op, "Operands");
            if (operands.size() < 2) return false;
            const bool inside = op->get_field_int("VpiOpType") == V::VpiInsideOp;
            RandDomain* target = nullptr;
            int hex_width = 0;
            if (relation && (inside || operands.size()!=2 || !operands[0] || !operands[1])) return false;
            if (relation || operands[0]->object_type()==OT::RefObj) {
                const auto name=relation ? object_relation_field(operands[0],domains.invocation,scope) : operands[0]->name();
                auto* field = scalar_target(scope, dynamic, name, !inputs);
                if (!field) return false;
                target = &domains.scalars.try_emplace(field,
                    integral_domain(field->w, field->node->get_field_bool("VpiSigned"))).first->second;
                if (functions && !inside) {
                    auto* call=operands[1];
                    auto code=op->get_field_int("VpiOpType");
                    if (!call || operands.size()!=2 || call->object_type()!=OT::FuncCall ||
                        (code!=V::VpiEqOp && code!=V::VpiLeOp && code!=V::VpiGeOp)) return false;
                    auto* method=scope->find_method(call->name());
                    if (!method || method->node!=ref1(call,"Function") || method->owner_cls!=scope) return false;
                    Domains::FunctionBound bound{code,method,{}};
                    for (auto* arg:lst(call,"Tf_call_args")) {
                        if (!arg || arg->object_type()!=OT::RefObj) return false;
                        auto* source=scope->find_field(arg->name());
                        if (!source || source==field || source->vkind || source->static_prop || source->w>32 ||
                            !source->node || ref1(arg,"Actual_group")!=source->node ||
                            (source->node->get_field_int("VpiRandType")!=1 &&
                             source->node->get_field_int("VpiRandType")!=2)) return false;
                        bound.args.push_back(source);
                    }
                    if (bound.args.empty()) return false;
                    domains.function_bounds[field].push_back(std::move(bound));
                    continue;
                }
                if (guarded && operands[1]->object_type()==OT::Constant) {
                    auto pin=interval_bound(operands[1]);
                    if (!pin) return false;
                    domains.captures[field].push_back(std::to_string(*pin)+"LL");
                    continue;
                }
                if (relation && operands[1]->object_type()==OT::RefObj) {
                    auto* rhs=operands[1];
                    if (op->get_field_int("VpiOpType")!=V::VpiEqOp || field->w!=32 ||
                        field->node->object_type()==OT::EnumVar) return false;
                    std::string bits;
                    if (ref1(rhs,"Actual_group") || inputs->names.contains(rhs)) {
                        // A derived receiver must not change lexical lookup.
                        if (!ref1(rhs,"Actual_group") && receiver_declares(dynamic,rhs->name())) return false;
                        // A callback could modify caller storage between
                        // argument evaluation and solving. Reject that case.
                        if (!inputs->names.contains(rhs) || dynamic->find_method("pre_randomize")) return false;
                        bits=inputs->names.at(rhs);
                    } else {
                        auto* state=scope->find_field(rhs->name());
                        if (!state || dynamic->find_field(rhs->name())!=state || state->static_prop ||
                            state->vkind || state->w!=32 || !state->node ||
                            state->node->object_type()!=OT::IntVar || state->node->get_field_int("VpiRandType")!=1)
                            return false;
                        bits=and_mask("this->"+state->cpp,32);
                    }
                    domains.captures[field].push_back(field->sgn ? "vsim_sext("+bits+",32)" :
                        "static_cast<int64_t>("+bits+")");
                    continue;
                }
                if (labels && !inside && operands[1]->object_type()==OT::RefObj) {
                    if (inputs && inputs->names.contains(operands[1])) {
                        auto* formal=ref1(operands[1],"Actual_group");
                        // A bare name searches the object before the caller.
                        // Never capture a same-named input through that shadow.
                        if (implicit && receiver_declares(dynamic,operands[1]->name())) {
                            unsupported(operands[1],"RAND_CAPTURE_SHADOW: qualify a caller input with local::");
                            return false;
                        }
                        // Equal widths make equality a bit-pattern comparison
                        // even when the two signedness flags differ.
                        if (formal->get_field_int("VpiSize")!=field->w) {
                            unsupported(operands[1],"RAND_CAPTURE_WIDTH: equal operand widths required");
                            return false;
                        }
                        const auto& bits=inputs->names.at(operands[1]);
                        domains.captures[field].push_back(field->sgn ?
                            "vsim_sext("+bits+", "+std::to_string(field->w)+")" :
                            "static_cast<int64_t>("+bits+")");
                        continue;
                    }
                    if (operands.size()!=2 || !enum_relation(operands[1],op,
                                                             field,dynamic,*target)) return false;
                    continue;
                }
                if (!inside && (labels || attrs[0]->name()=="vfe.hard_intervals.4" || attrs[0]->name()=="vfe.soft_intervals.4")) {
                    if (operands.size()!=2 || !sized_comparison(operands[1],op->get_field_int("VpiOpType"),
                                                               field->w,"_next_"+field->cpp,*target,domains)) return false;
                    continue;
                }
            } else if ((labels || attrs[0]->name()=="vfe.hard_intervals.3" || attrs[0]->name()=="vfe.hard_intervals.4") &&
                       operands[0]->object_type()==OT::SysFuncCall &&
                       array_term(op, scope, dynamic, domains, target, hex_width)) {
                domains.array_terms = true;
                if (!target) continue;
            } else return false;
            auto& domain = *target;
            if (inside) {
                if (attrs[0]->name() == "vfe.hard_intervals.1") return false;
                RandSet set;
                for (size_t i = 1; i < operands.size(); ++i) {
                    if (operands[i]->object_type() != OT::Range) return false;
                    auto* left=ref1(operands[i], "Left_expr");
                    auto* right=ref1(operands[i], "Right_expr");
                    auto lo=interval_bound(left), hi=interval_bound(right);
                    // A sized unsigned endpoint of at most 31 bits cannot
                    // include a negative 32-bit signed candidate.
                    if (!lo && !hi && left && (!domain.signed_field || domain.hi==2147483647LL) &&
                        operands[0]->object_type()==OT::RefObj && (functions || attrs[0]->name()=="vfe.hard_intervals.4" || attrs[0]->name()=="vfe.soft_intervals.4")) {
                        auto width=left->get_field_int("VpiSize");
                        lo=unsigned_endpoint(left,width);
                        hi=unsigned_endpoint(right,width);
                    }
                    if (!lo || !hi || *lo > *hi) return false;
                    if (hex_width) {
                        const int64_t span = int64_t{1} << hex_width;
                        if (*lo<0 || *hi>=span) return false;
                        if (*lo!=*hi) {
                            if (domain.signed_field) return false;
                            set.emplace_back(*lo,*hi);
                            continue;
                        }
                        const auto x = domain.signed_field && *lo>=span/2 ? *lo-span : *lo;
                        set.emplace_back(x, x);
                    } else set.emplace_back(*lo, *hi);
                }
                domain.memberships.push_back(std::move(set));
                continue;
            }
            const auto bound = interval_bound(operands[1]);
            if (!bound || operands.size() != 2) return false;
            const auto value = *bound;
            if (!restrict_interval(domain,op,value)) return false;
            if (!inputs && operands[0]->object_type()==OT::RefObj) {
                auto* field=scalar_target(scope,dynamic,operands[0]->name(),true);
                if (!field) return false;
                auto local=integral_domain(field->w,field->sgn);
                if (!restrict_interval(local,op,value)) return false;
                domains.origins[field].push_back({block,local.lo,local.hi});
            }
        }
        return true;
    }

    bool collect_domains(Cls* dynamic, Domains& domains,std::optional<unsigned> active=std::nullopt) {
        // Report both the call and the offending declaration. A source-only
        // constraint requires frontend lowering before solver work can help.
        auto reject = [&](Node* decl, const char* reason) {
            unsupported(domains.invocation, std::string("class randomization requires constraint solving: ") +
                reason + " '" + decl->name() + "' at " + decl->file + ":" +
                std::to_string(decl->line_no) + ":" + std::to_string(decl->column_no));
            return false;
        };
        for (auto* c = dynamic; c; c = c->base) {
            for (auto* v : lst(c->node, "Variables")) {
                const bool cyclic=v->get_field_int("VpiRandType")==3;
                if (!cyclic && v->get_field_int("VpiRandType")!=2) continue;
                if (cyclic && v->object_type()!=OT::EnumVar) {
                    auto* f=c->find_field(v->name());
                    if (!f || f->node!=v || !integral_leaf(v) || f->sgn || !f->w || f->w>32)
                        return reject(v,"RAND_CYCLE requires unsigned rand integral fields through 32 bits or enum");
                    domains.scalars.try_emplace(f,integral_domain(f->w,false));
                    continue;
                }
                if (v->object_type()==OT::EnumVar) {
                    auto* f=c->find_field(v->name());
                    auto* type=enum_type(f);
                    if (!type || f->node!=v || lst(type,"Enum_consts").empty())
                        return reject(v,"RAND_ENUM_TYPE");
                    auto& values=domains.enum_values[f];
                    std::set<int64_t> unique;
                    for (auto* label : lst(type,"Enum_consts")) {
                        const auto value=enum_number(label,f);
                        if (!value || !unique.insert(*value).second) return reject(v,"RAND_ENUM_VALUE");
                        values.emplace_back(*value,*value);
                    }
                    domains.scalars.try_emplace(f,integral_domain(f->w,f->sgn));
                    continue;
                }
                if (v->object_type()!=OT::ArrayVar) continue;
                auto* a = c->find_arr_field(v->name());
                if (handle_sequence(v,a)) {
                    if (!prepare_handle_sequence(dynamic,a,domains.invocation))
                        return reject(v,"RAND_HANDLE_GRAPH");
                    if (domains.handles) {
                        if (domains.handles->elem_cls!=a->elem_cls || !domains.handles->akind || !a->akind ||
                            !lst(dynamic->node,"Constraints").empty()) return reject(v,"RAND_HANDLE_GRAPH");
                        domains.peer_handles.push_back(a);
                    } else domains.handles=a;
                    continue;
                }
                if (!random_sequence(v, a) || dynamic->find_arr_field(v->name())!=a)
                    return reject(v, "RAND_ARRAY_SHAPE");
                if (a->ew > 64) {
                    domains.wide.try_emplace(a);
                    continue;
                }
                auto& seq = domains.arrays[a];
                // Widths 33..64 use raw engine bits. Their selectors
                // never enter the signed interval machinery.
                if (a->ew<=32) seq.each = integral_domain(a->ew, a->esgn);
                // The encoded range is not the enum domain. A sparse
                // enumeration may leave arbitrary holes between labels.
                auto leaves=lst(v,"Variables");
                if (leaves.size()==1 && leaves[0]->object_type()==OT::EnumVar) {
                    auto* spec=unwrap_ts(ref1(leaves[0],"Typespec"));
                    if (!spec || spec->object_type()!=OT::EnumTypespec || a->esgn || a->ew>32 ||
                        ts_width(spec)!=a->ew || lst(spec,"Enum_consts").empty())
                        return reject(v,"RAND_ARRAY_ENUM");
                    std::set<int64_t> codes;
                    RandSet legal;
                    for (auto* label:lst(spec,"Enum_consts")) {
                        auto value=enum_number(label,a->ew,false);
                        if (!value || !codes.insert(*value).second) return reject(v,"RAND_ARRAY_LABEL");
                        legal.emplace_back(*value,*value);
                    }
                    seq.each.memberships.push_back(std::move(legal));
                    seq.enum_elements=true;
                }
            }
        }
        std::unordered_set<std::string> names;
        Node* table=nullptr;
        for (auto* scope = dynamic; scope; scope = scope->base) {
            unsigned slot=active ? rule_count(scope->base) : 0;
            // A derived class outranks its bases, and a later rule outranks an earlier one.
            std::map<Sig*,size_t> own;
            for (auto* block : lst(scope->node, "Constraints")) {
                if (!names.insert(block->name()).second) return reject(block, "RAND_OVERRIDE");
                if (active) {
                    const auto bit=1u<<slot++;
                    if (!(*active & bit)) continue;
                }

                auto tags=lst(block,"Attributes");
                if (tags.size()==1 && tags.front()->name()=="vfe.element_order.1") {
                    if (active || !element_order(block,dynamic,domains)) return reject(block,"RAND_ELEMENT_ORDER");
                    continue;
                }
                if (tags.size()==1 && tags.front()->name()=="vfe.guard_tree.1") {
                    auto items=lst(block,"Constraint_items");
                    if (!block->get_field_bool("VpiIsConstraintEnabled") || items.empty() || active)
                        return reject(block,"RAND_GUARD_MODE");
                    domains.guards.insert(domains.guards.end(),items.begin(),items.end());
                    continue;
                }
                if (tags.size()==1 && tags[0]->name()=="vfe.dist.5") {
                    if (table || dynamic->base) return reject(block,"RAND_DIST_GUARD");
                    table=block;
                    continue;
                }
                if (tags.size()==1 && tags[0]->name()=="vfe.soft_intervals.4") {
                    Domains trial;
                    trial.invocation=domains.invocation;
                    if (lst(block,"Constraint_items").size()!=1 ||
                        !collect_block(block,scope,dynamic,trial) || trial.scalars.size()!=1)
                        return reject(block,"RAND_SOFT_SHAPE");
                    auto& [f,term]=*trial.scalars.begin();
                    if (!integral_leaf(f->node) || f->node->get_field_int("VpiRandType")!=2)
                        return reject(block,"RAND_SOFT_FIELD");
                    domains.scalars.try_emplace(f,integral_domain(f->w,f->sgn));
                    auto& terms=domains.preferences[f];
                    terms.insert(terms.begin()+static_cast<std::ptrdiff_t>(own[f]++),
                                 {std::move(term),std::move(trial.literal_checks)});
                    continue;
                }
                if (!collect_block(block, scope, dynamic, domains)) {
                    auto attrs = lst(block, "Attributes");
                    if (attrs.size() == 1 && attrs.front()->name() == "vfe.unsolved_constraint")
                        return reject(block, "RAND_OPAQUE");
                    return reject(block, "RAND_DOMAIN");
                }
            }
        }
        if (!domains.precedence.empty()) {
            if (!valid_precedence(domains)) return reject(dynamic->node,"RAND_ELEMENT_CYCLE");
            for (auto* block:lst(dynamic->node,"Constraints")) {
                auto tags=lst(block,"Attributes");
                if (tags.size()!=1 || (tags[0]->name()!="vfe.element_order.1" &&
                    tags[0]->name()!="vfe.hard_intervals.1" && tags[0]->name()!="vfe.hard_intervals.2" &&
                    tags[0]->name()!="vfe.hard_intervals.4")) return reject(block,"RAND_ELEMENT_COMPANION");
            }
        }
        if (table && !collect_distribution(table,dynamic,dynamic,domains,true,false,false,true))
            return reject(table,"RAND_DIST_GUARD");
        return true;
    }

    // Class handles have no integral element width. Keep their shape
    // separate from the resizable integral sequence solver.
    static bool handle_sequence(Node* v, Arr* a) {
        if (a && !a->akind && a->elem_cls && !a->static_prop && a->axes.empty() &&
            a->fixed_axes.size()<=1 && v->get_field_bool("VpiIsRandomized") && v->parent) {
            auto rules=lst(v->parent,"Constraints");
            if (rules.size()!=1) return false;
            auto tags=lst(rules[0],"Attributes");
            return tags.size()==1 && tags[0]->name()=="vfe.fixed_objects.1";
        }
        return a && a->elem_cls && !a->static_prop && !a->bounded_queue &&
               (a->akind==1 || a->akind==2) && a->axes.empty() &&
               v->get_field_bool("VpiIsRandomized");
    }

    // Admit a single layer of independent scalar objects. Check the
    // entire graph before recursively preparing an element type.
    bool prepare_handle_sequence(Cls* owner, Arr* a, Node* call) {
        auto* child=a->elem_cls;
        if (child==owner) return false;
        for (auto* c : {owner,child}) {
            if (c->base || c->is_interface || c->find_method("randomize") ||
                c->find_method("pre_randomize") || c->find_method("post_randomize")) return false;
            for (auto& other:classes_)
                if (other.get()!=c && class_assignable(other.get(),c)) return false;
            for (auto* v:lst(c->node,"Variables")) {
                if (v->get_field_int("VpiRandType")==1) continue;
                if (v->object_type()==OT::ArrayVar && c==owner) {
                    auto* array=c->find_arr_field(v->name());
                    if (handle_sequence(v,array) || random_sequence(v,array)) continue;
                }
                if (v->object_type()==OT::ArrayVar && c==child) {
                    auto* array=c->find_arr_field(v->name());
                    if (random_sequence(v,array) && (array->akind==1 || array->akind==2) &&
                        array->ew<=32 && !array->elem_cls) continue;
                }
                if (!integral_leaf(v)) return false;
            }
        }
        // Handle-sequence draws inline the interval solver. A finite
        // predicate plan cannot be treated as an unconstrained leaf.
        if (!prepare_random(child,call) || scalar_draws_.contains(child)) return false;
        auto it=random_domains_.find(child);
        return it==random_domains_.end() || (!it->second.ordered && !it->second.address && !it->second.distributed && !it->second.dist_array &&
               it->second.solve_order.empty() && it->second.captures.empty());
    }

    // A handle may occur at several indices. Sample each distinct
    // object once, in first-occurrence order. Map keys are valid for
    // the entire draw because the original sequence retains ownership.
    std::string handle_sequence_draw(const Domains& parent) {
        auto* a=parent.handles;
        if (parent.handle_count && (parent.increasing || parent.slot)) {
            unsupported(parent.invocation,"RAND_HANDLE_SIZE: resizing with member projections");
            return {};
        }
        if (parent.increasing && !parent.peer_handles.empty()) {
            unsupported(parent.invocation,"RAND_HANDLE_GRAPH: ordered peer sequences");
            return {};
        }
        if (parent.increasing) return increasing_objects(a,parent.increasing);
        auto* child=a->elem_cls;
        Domains leaf;
        if (auto it=random_domains_.find(child); it!=random_domains_.end()) leaf=it->second;
        leaf.invocation=parent.invocation;
        std::string members, bind, publish, frozen, select, ordinary;
        if (parent.slot) {
            auto index=std::to_string(*parent.slot)+"ULL";
            select="      if (this->"+a->cpp+".size() <= "+index+") return false;\n"
                   "      auto* _selected_object = this->"+a->cpp+"["+index+"].get();\n"
                   "      if (!_selected_object) return false;\n";
            // Select by identity, not by iteration index. An earlier slot
            // can alias the requested object and must see the same pin.
            ordinary="            if (_item != _selected_object) {\n"+interval_draw(child,leaf)+"            }\n";
            frozen="          if (_item.get() != _selected_object) continue;\n";
        }
        // Walk declaration order so regenerated checks are deterministic.
        for (auto* f:child->fields) {
            auto projection=parent.projections.find(f);
            if (projection==parent.projections.end()) continue;
            const auto& term=projection->second;
            auto& field=leaf.scalars.try_emplace(f,integral_domain(f->w,f->sgn)).first->second;
            intersect_domain(field,term);
            // When the entire sequence is disabled, only the explicit
            // caller predicate applies to the existing state.
            const auto current=f->sgn ? "vsim_sext(_item->"+f->cpp+","+std::to_string(f->w)+")" :
                                        "static_cast<int64_t>(_item->"+f->cpp+")";
            for (const auto& cmp:term.comparisons)
                frozen+="          if (!("+current+" "+cmp+")) return false;\n";
        }
        if (!frozen.empty()) frozen=" else {\n        for (const auto& _item : this->"+a->cpp+") {\n"
            "          if (!_item) return false;\n"+frozen+"        }\n      }";
        for (auto* f:child->fields) {
            if (f->node->get_field_int("VpiRandType")!=2) continue;
            const auto& name=f->cpp;
            members+="          "+stype(f->w)+" "+name+";\n";
            bind+="          auto& "+name+" = _row."+name+";\n"
                  "          "+name+" = _item->"+name+";\n"
                  "          const bool _rand_enabled_"+name+" = _item->_rand_enabled_"+name+";\n";
            publish+="          _item->"+name+" = _row."+name+";\n";
        }
        // Copy retained child sequences into the same transaction as
        // scalar fields. No object is published if any child is unsatisfiable.
        for (auto* array:child->arr_fields) if (leaf.arrays.contains(array)) {
            const auto name=array->cpp;
            members+="          decltype("+child->cpp+"::"+name+") "+name+";\n";
            bind+="          auto& "+name+" = _row."+name+";\n"
                  "          "+name+" = _item->"+name+";\n"
                  "          const bool _rand_enabled_"+name+" = _item->_rand_enabled_"+name+";\n";
            publish+="          _item->"+name+"=std::move(_row."+name+");\n";
        }
        std::string staged,install,objects="this->"+a->cpp;
        if (parent.handle_count) {
            const auto count=std::to_string(*parent.handle_count)+"ULL";
            select+="      if (!_rand_enabled_"+a->cpp+" && "+objects+".size()!="+count+") return false;\n";
            // Resizing a handle sequence cannot construct new objects.
            // Every retained handle must exist for a member predicate.
            if (!parent.projections.empty())
                select+="      if ("+objects+".size()<"+count+") return false;\n";
            staged="        auto _handles="+objects+"; _handles.resize("+count+");\n";
            install="        "+objects+"=std::move(_handles);\n";
            objects="_handles";
        }
        auto enabled="_rand_enabled_"+a->cpp;
        if (!parent.peer_handles.empty()) {
            if (parent.slot || parent.handle_count || !parent.projections.empty()) {
                unsupported(parent.invocation,"RAND_HANDLE_GRAPH: coupled sequences");
                return {};
            }
            // Flatten only enabled views. Identity deduplication below must
            // span every sequence, even when objects alias across fields.
            staged="        decltype(this->"+a->cpp+") _joint;\n";
            auto append=[&](Arr* view) {
                const auto id=view->cpp;
                staged+="        if (_rand_enabled_"+id+") _joint.insert(_joint.end(),this->"+id+".begin(),this->"+id+".end());\n";
            };
            append(a);
            for (auto* peer:parent.peer_handles) {
                enabled+=" || _rand_enabled_"+peer->cpp;
                append(peer);
            }
            objects="_joint";
        }
        return select+"      if ("+enabled+") {\n"+staged+
               "        struct _Candidate {\n"+members+"        };\n"
               "        std::map<"+child->cpp+"*, _Candidate> _pending;\n"
               "        for (const auto& _handle : "+objects+") {\n"
               "          if (!_handle) "+(parent.projections.empty() ? "continue;" : "return false;")+"\n"
               "          auto* _item = _handle.get();\n"
               "          auto [_entry, _first] = _pending.try_emplace(_item);\n"
               "          if (!_first) continue;\n"
               "          auto& _row = _entry->second;\n"
               "          auto& _rng = _item->_rng;\n"+bind+
               "          if (![&]() -> bool {\n"+ordinary+interval_draw(child,leaf)+
               "          }()) return false;\n"
               "        }\n"
               "        for (auto& [_item, _row] : _pending) {\n"+publish+
               "        }\n"+install+"      }"+frozen+"\n";
    }

    // Only report a contradiction when both sources are available. Keep
    // source text in the graph so a packed model need not reopen any files.
    static std::string conflict_warning(Node* first, Node* second) {
        std::string message;
        for (auto* source:{first,second}) {
            if (!source || !source->line_no || source->file.empty()) return {};
            auto attrs=lst(source,"Attributes");
            if (attrs.size()!=1) return {};
            auto raw=std::string(attrs[0]->get_field_string("VpiValue"));
            // Protected exports retain source identity and line numbers but
            // never embed the original predicate text in generated models.
            if (raw=="vfe.redacted.1") {
                message+="%Warning-UNSATCONSTR: "+source->file+":"+std::to_string(source->line_no)+
                         ": Unsatisfied constraint\n";
                if (first==second) break;
                continue;
            }
            auto begin=raw.find_first_not_of(" \r\n\t");
            if (begin==std::string::npos) return {};
            auto text=raw.substr(begin,raw.find_last_not_of(" \r\n\t")-begin+1);
            message+="%Warning-UNSATCONSTR: "+source->file+":"+std::to_string(source->line_no)+
                     ": Unsatisfied constraint: '"+text+"'\n";
            if (first==second) break;
        }
        std::string escaped;
        for (char ch:cstr(message)) {
            if (ch=='\n') escaped+="\\n";
            else if (ch=='\r') escaped+="\\r";
            else if (!ch) return {};
            else escaped+=ch;
        }
        return "      { auto* _context=_g_top->_ctx; bool _quiet=false;\n"
               "        if (_context) for (int _i=1;_i<_context->argc();++_i) {\n"
               "          const std::string_view _arg(_context->argv()[_i]);\n"
               "          if (_arg==\"+verilator+wno+unsatconstr+1\") _quiet=true;\n"
               "          if (_arg==\"+verilator+wno+unsatconstr+0\") _quiet=false;\n"
               "        }\n"
               "        if (!_quiet) vsim_log::print(\""+escaped+"\"); }\n";
    }

    // Solve a strict partial order over closed, contiguous integer domains.
    // Generate straight-line code in a stable topological order. Frozen fields
    // contribute singleton intervals before we consume any random numbers.
    bool order_draw(const Domains& domains, std::string& check, std::string& sample,
                    std::string& verify, std::string& commit, bool& impossible) {
        if (domains.order.empty() && domains.order_bounds.empty()) return true;
        if (!domains.arrays.empty() || !domains.wide.empty() || domains.distributed ||
            domains.dist_array || domains.handles || !domains.solve_order.empty() ||
            !domains.captures.empty()) return false;
        std::vector<Sig*> pending, sorted;
        for (auto [a,b]:domains.order)
            for (auto* f:{a,b})
                if (std::find(pending.begin(),pending.end(),f)==pending.end()) pending.push_back(f);
        for (const auto& bound:domains.order_bounds)
            if (std::find(pending.begin(),pending.end(),bound.field)==pending.end()) pending.push_back(bound.field);
        while (!pending.empty()) {
            auto next=std::find_if(pending.begin(),pending.end(),[&](Sig* field) {
                return std::none_of(domains.order.begin(),domains.order.end(),[&](auto edge) {
                    return edge.second==field &&
                        std::find(sorted.begin(),sorted.end(),edge.first)==sorted.end();
                });
            });
            if (next==pending.end()) {
                impossible=true;
                check+="      return false; // strict cycle\n";
                return true;
            }
            sorted.push_back(*next);
            pending.erase(next);
        }
        auto lo=[](Sig* f){return "_order_lo_"+f->cpp;};
        auto hi=[](Sig* f){return "_order_hi_"+f->cpp;};
        auto value=[](Sig* f){return "_next_"+f->cpp;};
        for (auto* f:sorted) {
            auto domain=domains.scalars.find(f);
            if (domain==domains.scalars.end()) return false;
            const auto ranges=allowed_intervals(domain->second);
            if (ranges.empty()) { impossible=true; check+="      return false;\n"; return true; }
            if (ranges.size()!=1) return false;
            auto [lower,upper]=ranges.front();
            const auto enabled=f->node->get_field_int("VpiRandType")==2 ? "_rand_enabled_"+f->cpp : "false";
            const auto old="vsim_sext("+f->cpp+",32)";
            check+="      int64_t "+lo(f)+"="+std::to_string(lower)+"LL, "+hi(f)+"="+std::to_string(upper)+"LL;\n"
                   "      if (!"+enabled+") {\n"
                   "        if ("+old+" < "+lo(f)+" || "+old+" > "+hi(f)+") return false;\n"
                   "        "+lo(f)+"="+hi(f)+"="+old+";\n      }\n";
        }
        // Apply caller bounds after freezing state and before reserving
        // successor space. Promote strict endpoint arithmetic to int64_t.
        for (const auto& [f,lower,endpoint]:domains.order_bounds) {
            const auto limit=lower ? lo(f) : hi(f);
            check+="      "+limit+"=std::"+(lower ? "max" : "min")+"<int64_t>("+
                limit+", "+endpoint+(lower ? "+1" : "-1")+");\n";
            verify+="      if (!("+value(f)+(lower ? " > " : " < ")+endpoint+")) return false;\n";
        }
        // Reserve space for all successors. Integer endpoints are 32-bit,
        // so the extra unit on each strict edge is safe in int64_t.
        for (auto it=sorted.rbegin();it!=sorted.rend();++it) {
            for (auto [a,b]:domains.order) if (a==*it)
                check+="      "+hi(a)+"=std::min("+hi(a)+", "+hi(b)+"-1);\n";
            check+="      if ("+lo(*it)+" > "+hi(*it)+") return false;\n";
        }
        for (auto* f:sorted) {
            for (auto [a,b]:domains.order) if (b==f) {
                sample+="      "+lo(b)+"=std::max("+lo(b)+", "+value(a)+"+1);\n";
                verify+="      if (!("+value(a)+" < "+value(b)+")) return false;\n";
            }
            const bool random=f->node->get_field_int("VpiRandType")==2;
            const auto pick=random ? "_rand_enabled_"+f->cpp+
                " ? std::uniform_int_distribution<int64_t>("+lo(f)+","+hi(f)+")(_rng) : "+lo(f) : lo(f);
            sample+="      if ("+lo(f)+" > "+hi(f)+") return false;\n"
                    "      const int64_t "+value(f)+"="+pick+";\n";
            const auto& d=domains.scalars.at(f);
            for (auto& cmp:d.comparisons) verify+="      if (!("+value(f)+" "+cmp+")) return false;\n";
            for (auto& set:d.memberships) verify+="      if (!"+contains_value(set,value(f))+") return false;\n";
            if (random) commit+="      if (_rand_enabled_"+f->cpp+") "+f->cpp+
                "=static_cast<uint32_t>("+value(f)+");\n";
        }
        return true;
    }

    // A function's inputs have higher solve priority. Only independent
    // scalar inputs may feed a single layer of dependent intervals.
    bool function_sample(Sig* f, Domains& d, const RandSet& allowed,
                         std::string& deferred, std::string& verify) {
        if (allowed.size()!=1 || f->node->get_field_int("VpiRandType")!=2 ||
            f->node->object_type()==OT::EnumVar || f->w>32 || !d.preferences.empty() ||
            !d.arrays.empty() || !d.wide.empty() || !d.captures.empty() ||
            !d.unsigned_terms.empty() || !d.order.empty() || !d.order_bounds.empty() ||
            d.distributed || d.ordered || d.address) return false;
        const auto [lo,hi]=allowed.front();
        const auto temp="_next_"+f->cpp, low=temp+"_lo", high=temp+"_hi";
        deferred+="      int64_t "+low+"="+std::to_string(lo)+"LL, "+high+"="+std::to_string(hi)+"LL;\n";
        size_t index=0;
        for (const auto& bound:d.function_bounds.at(f)) {
            auto* method=bound.method;
            if (method->is_virtual || method->is_static || method->is_task || method->ret_cls ||
                method->ret_str || method->ret_akind || method->rw!=f->w || method->rsgn!=f->sgn ||
                method->params.size()!=bound.args.size() || method->param_dirs.size()!=bound.args.size()) return false;
            std::string expr="this->"+method->cpp+"(";
            for (size_t i=0;i<bound.args.size();++i) {
                auto* arg=bound.args[i];
                auto* formal=method->params[i];
                if (method->param_dirs[i]!=1 || arg->w!=formal->w || arg->sgn!=formal->sgn ||
                    formal->vkind || d.function_bounds.contains(arg)) return false;
                if (i) expr+=", ";
                expr+=(arg->node->get_field_int("VpiRandType")==2 ? "_next_" : "")+arg->cpp;
            }
            expr+=")";
            const auto value=temp+"_bound"+std::to_string(index++);
            deferred+="      const int64_t "+value+" = "+(f->sgn ?
                "vsim_sext("+expr+","+std::to_string(f->w)+")" : "static_cast<int64_t>("+expr+")")+";\n";
            if (bound.op!=V::VpiLeOp) deferred+="      if ("+value+">"+low+") "+low+"="+value+";\n";
            if (bound.op!=V::VpiGeOp) deferred+="      if ("+value+"<"+high+") "+high+"="+value+";\n";
            verify+="      if (!("+temp+(bound.op==V::VpiEqOp ? "==" : bound.op==V::VpiLeOp ? "<=" : ">=")+value+")) return false;\n";
        }
        const auto old=f->sgn ? "vsim_sext("+f->cpp+","+std::to_string(f->w)+")" : "static_cast<int64_t>("+f->cpp+")";
        deferred+="      if ("+low+">"+high+") return false;\n"
                  "      const int64_t "+temp+" = !_rand_enabled_"+f->cpp+" ? "+old+" : "+low+"=="+high+
                  " ? "+low+" : std::uniform_int_distribution<int64_t>("+low+","+high+")(_rng);\n";
        return true;
    }

    // Preflight disabled fields, sample enabled fields into temporaries,
    // then publish together. Never draw or partially commit an empty domain.
    // A validated one-field activation reuses the ordinary cyclic bag.
    // Its temporary mode overrides do not change persistent rand_mode.
    // Specialize guarded conjunctions over disjoint selector regions. Split
    // only on live guards and prune empty supports before descending. Every
    // leaf uses the ordinary staged interval/array solver, including its
    // frozen checks. A losing leaf cannot change storage.
    std::string guard_draw(Cls* c,Domains initial) {
        auto reject=[&](Node* at,const std::string& why) {
            unsupported(at,"RAND_GUARD_TREE: "+why);
            return std::string{};
        };
        if (c->base || has_cycles(c) || !initial.captures.empty() || !initial.unsigned_terms.empty() ||
            c->fields.size()+c->arr_fields.size()>32)
            return reject(c->node,"expected independent literal pins and simple fields");
        for (auto* block:lst(c->node,"Constraints")) {
            auto tags=lst(block,"Attributes");
            if (tags.size()!=1 || tags[0]->name()!="vfe.guard_tree.1")
                return reject(block,"mixed constraint families require a joint solve");
        }
        for (auto* f:c->fields)
            if (f->vkind || f->sgn || f->w==0 || f->w>32 || f->node->get_field_int("VpiRandType")!=2)
                return reject(f->node,"expected unsigned rand fields through 32 bits");
        for (auto* a:c->arr_fields)
            if (a->akind || a->esgn || a->ew>31 || !a->axes.empty() || !initial.arrays.contains(a) ||
                a->lo || a->depth<1 || a->depth>256)
                return reject(c->node,"expected a small fixed array");
        std::vector<std::string> code,relaxed;
        Node* preference=nullptr;
        size_t budget=1024;
        std::function<bool(Domains,std::vector<Node*>)> expand;
        expand=[&](Domains d,std::vector<Node*> todo) {
            while (!todo.empty()) {
                if (!budget) return false;
                --budget;
                auto* n=todo.back();
                todo.pop_back();
                if (!n) return false;
                if (n->object_type()==OT::ConstrIf || n->object_type()==OT::ConstrIfElse) {
                    auto* op=ref1(n,"Condition");
                    if (!op || op->object_type()!=OT::Operation || op->get_field_int("VpiOpType")!=V::VpiEqOp)
                        return false;
                    auto pair=lst(op,"Operands");
                    if (pair.size()!=2 || !pair[0] || !pair[1] || pair[0]->object_type()!=OT::RefObj)
                        return false;
                    auto* f=c->find_field(pair[0]->name());
                    if (!f || f->w>31 || ref1(pair[0],"Actual_group")!=f->node || d.cleared.contains(f)) return false;
                    auto& field=d.scalars.try_emplace(f,integral_domain(f->w,false)).first->second;
                    auto yes=field;
                    if (pair[1]->object_type()==OT::RefObj) {
                        if (!enum_relation(pair[1],op,f,c,yes)) return false;
                    } else {
                        auto bound=unsigned_endpoint(pair[1],f->w);
                        if (!bound || !restrict_interval(yes,op,*bound)) return false;
                    }
                    auto match=allowed_intervals(yes);
                    auto group=lst(n,"Constraint_exprs");
                    if (group.empty()) return false;
                    if (match.empty()) {
                        auto other=lst(n,"Else_constraint_exprs");
                        todo.insert(todo.end(),other.rbegin(),other.rend());
                        continue;
                    }
                    if (match.size()!=1 || match[0].first!=match[0].second) return false;
                    const auto v=match[0].first;
                    RandSet complement;
                    if (field.lo<v) complement.emplace_back(field.lo,v-1);
                    if (field.hi>v) complement.emplace_back(v+1,field.hi);
                    field.memberships.push_back(std::move(complement));
                    if (!allowed_intervals(field).empty()) {
                        auto alternate=todo;
                        auto other=lst(n,"Else_constraint_exprs");
                        alternate.insert(alternate.end(),other.rbegin(),other.rend());
                        if (!expand(d,std::move(alternate))) return false;
                    }
                    field=std::move(yes);
                    todo.insert(todo.end(),group.rbegin(),group.rend());
                    continue;
                }
                if (n->object_type()!=OT::Constraint || lst(n,"Constraint_items").size()!=1) return false;
                auto* op=lst(n,"Constraint_items").front();
                if (!op || op->object_type()!=OT::Operation) return false;
                auto args=lst(op,"Operands");
                if (args.empty() || !args[0] || args[0]->object_type()!=OT::RefObj) return false;
                auto* decl=ref1(args[0],"Actual_group");
                auto tag=n->name();
                auto kind=op->get_field_int("VpiOpType");
                if (tag=="unique" || tag=="each_lt") {
                    auto* a=c->find_arr_field(args[0]->name());
                    if (!a || !decl || !d.arrays.contains(a) || decl->parent!=c->node || decl->name()!=args[0]->name() ||
                        decl->object_type()!=OT::ArrayVar) return false;
                    auto& seq=d.arrays.at(a);
                    if (tag=="unique") {
                        if (kind!=V::VpiNeqOp || args.size()!=1 || !seq.distinct.empty()) return false;
                        seq.whole_unique=true;
                        for (int64_t i=0;i<a->depth;++i) seq.distinct.push_back(i);
                    } else {
                        if (kind!=V::VpiLtOp || args.size()!=2) return false;
                        auto upper=unsigned_endpoint(args[1],a->ew);
                        if (!upper || !restrict_interval(seq.each,op,*upper)) return false;
                    }
                    continue;
                }
                auto* f=c->find_field(args[0]->name());
                if (!f || decl!=f->node || args.size()!=2 || enum_type(f)) return false;
                auto value=unsigned_endpoint(args[1],f->w);
                if (!value && f->w==32 && args[1] && args[1]->object_type()==OT::Constant &&
                    args[1]->get_field_int("VpiSize")==32) {
                    const auto raw=args[1]->get_field_string("VpiValue");
                    if (!raw.starts_with("UINT:")) return false;
                    uint32_t bits=0;
                    const auto end=raw.data()+raw.size();
                    auto parsed=std::from_chars(raw.data()+5,end,bits);
                    if (parsed.ec!=std::errc{} || parsed.ptr!=end) return false;
                    value=bits;
                }
                if (!value) return false;
                if (tag=="clear" && kind==V::VpiBitAndOp) {
                    if (d.scalars.contains(f)) return false;
                    d.cleared[f]|=*value;
                } else {
                    if (kind!=V::VpiEqOp || d.cleared.contains(f)) return false;
                    auto& field=d.scalars.try_emplace(f,integral_domain(f->w,false)).first->second;
                    auto pin=integral_domain(f->w,false);
                    if (!restrict_interval(pin,op,*value)) return false;
                    if (tag=="pin") intersect_domain(field,pin);
                    else if (tag=="prefer") {
                        if (preference && preference!=op) return false;
                        preference=op;
                        d.preferences[f].push_back({std::move(pin),{}});
                    }
                    else return false;
                }
            }
            if (code.size()>=32) return false;
            // One guarded preference: try every region with the preference
            // active or vacuous before permitting a conflicting frozen value.
            if (!d.preferences.empty()) {
                auto [field,pins]=*d.preferences.begin();
                d.preferences.clear();
                auto fallback=interval_draw(c,d);
                if (fallback.empty()) return false;
                relaxed.push_back(std::move(fallback));
                intersect_domain(d.scalars.at(field),pins.front().domain);
            }
            auto body=interval_draw(c,std::move(d));
            if (body.empty()) return false;
            code.push_back(std::move(body));
            return true;
        };
        auto pending=std::move(initial.guards);
        initial.guards.clear();
        std::reverse(pending.begin(),pending.end());
        if (!expand(std::move(initial),std::move(pending)) || code.empty())
            return reject(c->node,"unsupported action, overlapping domains or excessive partition count");
        if (code.size()==1 && relaxed.empty()) return code.front();
        // Visit candidate regions without replacement. Region selection
        // does not imply a uniform distribution over all satisfying tuples.
        std::string result="      std::array<unsigned,"+std::to_string(code.size())+"> _order{};\n"
            "      for (unsigned i=0;i<_order.size();++i) _order[i]=i;\n"
            "      std::shuffle(_order.begin(),_order.end(),_rng);\n"
            "      for (auto _case:_order) switch (_case) {\n";
        for (size_t k=0;k<code.size();++k)
            result+="        case "+std::to_string(k)+": if ([&]() -> bool {\n"+code[k]+
                    "        }()) return true; break;\n";
        result+="      }\n";
        for (const auto& fallback:relaxed)
            result+="      if ([&]() -> bool {\n"+fallback+"      }()) return true;\n";
        return result+"      return false;\n";
    }

    // Choose a feasible selector uniformly before drawing array elements.
    // Sampling satisfying tuples would over-weight a branch with more legal
    // arrays. If frozen storage excludes one branch, the other still applies.
    std::string element_draw(Cls* c,Domains d) {
        auto* selector=d.ordered_field;
        auto* array=d.ordered_array;
        d.ordered_field=nullptr;
        auto& choice=d.scalars.at(selector);
        const auto value=d.match;
        const auto support=allowed_intervals(choice);
        bool possible=false;
        int64_t total=0;
        for (auto [lo,hi]:support) {
            possible|=lo<=value && value<=hi;
            total+=hi-lo+1;
        }
        auto yes=d;
        auto& pin=yes.scalars.at(selector);
        pin.memberships.push_back({{value,value}});
        RandSet rest;
        if (choice.lo<value) rest.emplace_back(choice.lo,value-1);
        if (choice.hi>value) rest.emplace_back(value+1,choice.hi);
        choice.memberships.push_back(std::move(rest));
        intersect_domain(yes.arrays.at(array).each,d.on_match);
        intersect_domain(d.arrays.at(array).each,d.otherwise);
        if (!possible) return interval_draw(c,std::move(d));
        if (total==1) return interval_draw(c,std::move(yes));
        auto pass=interval_draw(c,std::move(yes));
        auto fail=interval_draw(c,std::move(d));
        return "      auto _equal=[&]() -> bool {\n"+pass+"      };\n"
               "      auto _different=[&]() -> bool {\n"+fail+"      };\n"
               "      if (std::uniform_int_distribution<int64_t>(1,"+std::to_string(total)+"LL)(_rng)==1)\n"
               "          return _equal() || _different();\n"
               "      return _different() || _equal();\n";
    }

    std::string interval_draw(Cls* c, Domains domains, Sig* only=nullptr, bool validate_others=false) {
        if (domains.ordered_field) {
            if (!only && !validate_others && !has_cycles(c) && !domains.handles && !domains.distributed &&
                !domains.address && domains.captures.empty() && domains.unsigned_terms.empty() &&
                !ref1(domains.invocation,"With"))
                return element_draw(c,std::move(domains));
            unsupported(c->node,"RAND_ELEMENT_ORDER: incompatible activation");
            return {};
        }
        if (!domains.guards.empty()) {
            if (!only && !validate_others) return guard_draw(c,std::move(domains));
            unsupported(c->node,"RAND_GUARD_TREE: partial activation");
            return {};
        }
        if (!domains.function_bounds.empty() && (domains.address || domains.ordered || domains.distributed ||
            !domains.order.empty() || !domains.order_bounds.empty() || !domains.unsigned_terms.empty() ||
            !domains.arrays.empty() || !domains.wide.empty() || !domains.captures.empty() || !domains.preferences.empty())) {
            unsupported(domains.invocation,"RAND_FUNCTION_DOMAIN: expected independent scalar arguments");
            return {};
        }
        if (!domains.preferences.empty() && (domains.address || domains.ordered || domains.distributed ||
            !domains.order.empty() || !domains.order_bounds.empty() || !domains.unsigned_terms.empty() ||
            !domains.arrays.empty() || !domains.wide.empty() || !domains.captures.empty())) {
            unsupported(domains.invocation,"RAND_SOFT_DOMAIN: expected independent scalar restrictions");
            return {};
        }
        if (!domains.unsigned_terms.empty() && (domains.address || domains.ordered || !domains.order.empty() ||
            !domains.order_bounds.empty())) {
            unsupported(domains.invocation,"RAND_UNSIGNED: unsupported coupled relation");
            return {};
        }
        if (domains.choice[0]) {
            if (only || domains.ordered || domains.address || domains.distributed || !domains.order.empty() ||
                !domains.order_bounds.empty() || !domains.unsigned_terms.empty() || !domains.preferences.empty() ||
                !domains.captures.empty() || !domains.function_bounds.empty() || !domains.arrays.empty() ||
                !domains.wide.empty() || has_cycles(c)) {
                unsupported(domains.invocation,"RAND_EQUAL_CHOICE: expected independent signed intervals");
                return {};
            }
            for (auto* f:domains.choice)
                if (allowed_intervals(domains.scalars.at(f)).empty()) return "      return false;\n";
        }
        if (domains.ordered) return ordered_draw(c,domains);
        if (domains.address) return alignment_draw(c,domains);
        // Intersect per-value literal weights with the hard support.
        // A shared range would need a rational mass after clipping.
        if (auto* target=domains.distributed;target && domains.scalars.contains(target)) {
            auto allowed=allowed_intervals(domains.scalars.at(target));
            std::vector<Weight> clipped;
            bool positive=false;
            for (const auto& w:domains.weights) {
                if (!w.lo || !w.hi || !w.literal_mass || w.dependency ||
                    domains.dist_guard || domains.unsigned_terms.contains(target) ||
                    !domains.order.empty() || !domains.order_bounds.empty()) {
                    unsupported(domains.invocation,"RAND_DIST_INTERSECTION: expected literal independent bins");
                    return {};
                }
                if (*w.literal_mass==0) continue;
                positive=true;
                for (auto [lo,hi]:allowed) {
                    lo=std::max(lo,*w.lo);
                    hi=std::min(hi,*w.hi);
                    if (lo>hi) continue;
                    if (w.shared && (lo!=*w.lo || hi!=*w.hi)) {
                        unsupported(domains.invocation,"RAND_DIST_INTERSECTION: partially clipped shared range");
                        return {};
                    }
                    auto copy=w;
                    copy.lo=lo; copy.hi=hi;
                    copy.low=std::to_string(lo)+"LL";
                    copy.high=std::to_string(hi)+"LL";
                    clipped.push_back(std::move(copy));
                }
            }
            if (!positive) domains.distributed=nullptr;
            else if (clipped.empty()) return "      return false;\n";
            else domains.weights=std::move(clipped);
        }
        if (domains.distributed && (!domains.unsigned_terms.empty() || !domains.arrays.empty() || !domains.order.empty() || !domains.order_bounds.empty() ||
                                    !domains.wide.empty() || !domains.solve_order.empty())) {
            unsupported(domains.invocation, "combined distribution and other constraints");
            return {};
        }
        if (domains.dist_array) {
            if (domains.array_terms || !domains.solve_order.empty()) {
                unsupported(domains.invocation, "RAND_COMBINED_DIST: additional array constraints");
                return {};
            }
            for (const auto& w : domains.weights) if (w.dependency) {
                const auto it = domains.scalars.find(w.dependency);
                if (it != domains.scalars.end()) {
                    const auto values = allowed_intervals(it->second);
                    if (!values.empty() && values.front().first > 0) continue;
                }
                unsupported(domains.invocation, "RAND_DIST_WEIGHT: expected strictly positive domain for " +
                            w.dependency->sv_name);
                return {};
            }
        }
        // A joint array draw needs its own feasibility calculation.
        if (!domains.captures.empty() && (!domains.arrays.empty() || !domains.wide.empty())) {
            unsupported(domains.invocation,"RAND_CAPTURE_ARRAY: coupled array draws unsupported");
            return {};
        }
        if (!shape_domains(domains)) {
            unsupported(domains.invocation, "unsupported dependent or unbounded array constraint");
            return {};
        }
        // Defer conditional scalar sampling until its selector has a candidate
        // regardless of class member declaration order.
        std::string check, sample, verify, commit, conditional_sample, child_draw;
        if (domains.choice[0] && !emit_choice(domains,sample,verify,commit)) {
            unsupported(domains.invocation,"RAND_EQUAL_CHOICE: disjoint domain");
            return {};
        }
        bool impossible=false;
        if (!order_draw(domains,check,sample,verify,commit,impossible)) {
            unsupported(domains.invocation,"RAND_FIELD_ORDER: expected independent contiguous int domains");
            return {};
        }
        // A proven empty order has no candidates for the later
        // width-aware postconditions to reference.
        if (impossible) return check;
        for (const auto& [a, seq] : domains.arrays)
            if (allowed_intervals(seq.length).empty()) return "      return false;\n";
        for (auto* scope = c; scope; scope = scope->base) for (auto* f : scope->fields) {
            const bool cyclic=f->node->get_field_int("VpiRandType")==3;
            if (!cyclic && f->node->get_field_int("VpiRandType") != 2) continue;
            if (only && f!=only && !validate_others) continue;
            if (std::find(domains.choice.begin(),domains.choice.end(),f)!=domains.choice.end()) continue;
            const auto enabled = only ? std::string(f==only ? "true" : "false") : "_rand_enabled_" + f->cpp;
            if (f->vkind==3) {
                // Null handles have no subobject to randomize. The child
                // draw is the last fallible operation at each depth, so
                // failed descendants leave all ancestor candidates private.
                child_draw="      if ("+enabled+" && "+f->cpp+" && !"+f->cpp+"->_draw_fields()) return false;\n";
                continue;
            }
            if (std::any_of(domains.order.begin(),domains.order.end(),[f](auto edge) {
                return edge.first==f || edge.second==f;
            }) || std::any_of(domains.order_bounds.begin(),domains.order_bounds.end(),
                              [f](const auto& bound){return bound.field==f;})) continue;
            const auto temp = "_next_" + f->cpp;
            if (f->w>64) {
                // Generate every limb independently and clear padding before
                // testing nonzero. An inactive rule allows zero. A frozen
                // value still participates in the final check, without a draw.
                const bool nonzero=domains.wide_nonzero.contains(f);
                if (domains.scalars.contains(f) || domains.unsigned_terms.contains(f)) {
                    unsupported(domains.invocation,"RAND_WIDE: incompatible scalar predicate");
                    return {};
                }
                sample+="      auto "+temp+"="+f->cpp+";\n"
                        "      if ("+enabled+") do {\n"
                        "        for (unsigned _j=0;_j<decltype("+temp+")::Words;++_j) "+temp+".w[_j]=_rng();\n"
                        "        "+temp+".norm();\n"
                        "      } while ("+(nonzero ? "!"+temp+".any()" : "false")+");\n";
                if (nonzero) verify+="      if (!"+temp+".any()) return false;\n";
                commit+="      if ("+enabled+") "+f->cpp+"="+temp+";\n";
                continue;
            }
            bool coupled=false;
            for (const auto& [a,seq]:domains.arrays) {
                if (seq.floor_field!=f) continue;
                // Project both live domains before rejection sampling.
                // With contiguous intervals the surviving rectangle is
                // at least half legal. Reject a point only, never the solve.
                const auto bounds=allowed_intervals(seq.length);
                const auto domain=allowed_intervals(domains.scalars.at(f));
                if (domain.empty() || bounds.empty()) return "      return false;\n";
                auto num=[](int64_t n){ return std::to_string(n)+"LL"; };
                const auto size="_joint_length_"+a->cpp;
                const auto delta=num(seq.strict);
                sample+="      int64_t "+temp+"=0,"+size+"=0;\n      {\n"
                        "        int64_t lo="+num(domain[0].first)+", hi="+num(domain[0].second)+";\n"
                        "        int64_t first="+num(bounds[0].first)+", last="+num(bounds[0].second)+";\n"
                        "        if (!"+enabled+") { auto v=vsim_sext("+f->cpp+",32); if (v<lo || v>hi) return false; lo=hi=v; }\n"
                        "        if (!_rand_enabled_"+a->cpp+") first=last=static_cast<int64_t>("+a->cpp+".size());\n"
                        "        hi=std::min<int64_t>(hi,last-"+delta+"); first=std::max<int64_t>(first,lo+"+delta+");\n"
                        "        if (lo>hi || first>last) return false;\n"
                        "        do {\n"
                        "          "+temp+"=std::uniform_int_distribution<int64_t>(lo,hi)(_rng);\n"
                        "          "+size+"=std::uniform_int_distribution<int64_t>(first,last)(_rng);\n"
                        "        } while ("+size+"<"+temp+"+"+delta+");\n      }\n";
                verify+=predicates(domains.scalars.at(f),temp);
                commit+="      if ("+enabled+") "+f->cpp+"=static_cast<uint32_t>("+temp+");\n";
                coupled=true;
            }
            if (coupled) continue;
            if (domains.cleared.contains(f)) {
                auto mask=domains.cleared.at(f);
                sample+="      const auto "+temp+" = "+enabled+" ? (_rng() & "+lit(maskv(f->w)&~uint64_t(mask))+") : "+f->cpp+";\n";
                verify+="      if ("+temp+" & "+lit(mask)+") return false;\n";
                commit+="      if ("+enabled+") "+f->cpp+"="+temp+";\n";
                continue;
            }
            auto it = domains.scalars.find(f);
            if (domains.unsigned_terms.contains(f)) {
                if (!unsigned_sample(f,domains,sample,verify,commit)) {
                    unsupported(domains.invocation,"RAND_UNSIGNED: unsupported combined constraints");
                    return {};
                }
            } else if (domains.distributed==f)
                distribution_code(domains, check, domains.dist_guard ? conditional_sample : sample, verify, commit);
            // The array sampler owns the index draw, including frozen-element filtering.
            else if (std::any_of(domains.arrays.begin(),domains.arrays.end(),
                            [f](const auto& pair) { return pair.second.subscript==f; }))
                sample += "      uint64_t " + temp + " = " + f->cpp + ";\n";
            else if (it == domains.scalars.end()) {
                const bool reduced = std::any_of(domains.arrays.begin(), domains.arrays.end(),
                    [f](const auto& pair) { return pair.second.result == f; });
                if (reduced)
                    sample += "      uint64_t " + temp + " = " + f->cpp + ";\n";
                else
                    sample += "      const auto " + temp + " = " + enabled + " ? (_rng() & " +
                              lit(maskv(f->w)) + ") : " + f->cpp + ";\n";
            } else {
                const auto& d = it->second;
                const auto frozen_values = allowed_intervals(d);
                if (frozen_values.empty()) {
                    // For intervals a disjoint pair witnesses an empty
                    // intersection. Never blame unrelated predicates.
                    const auto& origins=domains.origins[f];
                    for (size_t i=0;i<origins.size();++i)
                        for (size_t j=i;j<origins.size();++j)
                            if (std::max(origins[i].lo,origins[j].lo)>std::min(origins[i].hi,origins[j].hi))
                                return conflict_warning(origins[i].block,origins[j].block)+"      return false;\n";
                    return "      return false;\n";
                }
                auto allowed = frozen_values;
                if (auto entry=domains.enum_values.find(f); entry!=domains.enum_values.end()) {
                    // Membership constrains draws only. A disabled variable
                    // (including a default zero outside the enum) is state.
                    const auto& values=entry->second;
                    auto active=d;
                    active.memberships.push_back(values);
                    allowed=allowed_intervals(active);
                    verify += "      if (" + enabled + " && !" + contains_value(values,temp) + ") return false;\n";
                }
                if (auto found=domains.preferences.find(f);found!=domains.preferences.end()) {
                    // Newest preference first. A conflict only removes
                    // the current term. Frozen values see hard checks only.
                    auto active=d;
                    const auto& terms=found->second;
                    for (auto at=terms.rbegin();at!=terms.rend();++at) {
                        auto trial=active;
                        intersect_domain(trial,at->domain);
                        auto candidates=allowed_intervals(trial);
                        if (candidates.empty()) continue;
                        active=std::move(trial);
                        allowed=std::move(candidates);
                        verify+="      if ("+enabled+") {\n"+predicates(at->domain,temp)+at->checks+"      }\n";
                    }
                }
                const auto old = d.signed_field ? "vsim_sext(" + f->cpp + ", " + std::to_string(f->w) + ")"
                                                : "static_cast<int64_t>(" + f->cpp + ")";
                check += "      if (!" + enabled + " && !" + contains_value(frozen_values, old) + ") return false;\n";
                if (allowed.empty()) {
                    check += "      if (" + enabled + ") return false;\n";
                    sample += "      const int64_t " + temp + " = " + old + ";\n";
                    if (auto input=domains.captures.find(f); input!=domains.captures.end())
                        for (const auto& value : input->second)
                            check += "      if ("+old+" != "+value+") return false;\n";
                    continue;
                }
                // A frozen array fixes the common scalar length even
                // when the scalar itself remains enabled.
                std::string fixed;
                for (const auto& [a, seq] : domains.arrays) {
                    if (seq.dividend==f) {
                        // Invert floor division only for the frozen length.
                        // Keep every numerator in its preimage eligible.
                        if (allowed.size()!=1 || !fixed.empty()) {
                            unsupported(domains.invocation,"RAND_SIZE_DIV: expected one contiguous numerator domain");
                            return {};
                        }
                        fixed="_fixed_"+f->cpp;
                        auto scale=std::to_string(seq.divisor)+"LL";
                        check+="      int64_t "+fixed+"=-1;\n"
                               "      if (!_rand_enabled_"+a->cpp+") {\n"
                               "        auto _n=static_cast<int64_t>("+a->cpp+".size());\n"
                               "        if (_n>"+std::to_string(seq.length.hi)+"LL) return false;\n"
                               "        auto _lo=std::max<int64_t>(_n*"+scale+","+std::to_string(allowed.front().first)+"LL);\n"
                               "        auto _hi=std::min<int64_t>((_n+1)*"+scale+"-1,"+std::to_string(allowed.front().second)+"LL);\n"
                               "        if (_lo>_hi) return false;\n"
                               "        if ("+enabled+") "+fixed+"=std::uniform_int_distribution<int64_t>(_lo,_hi)(_rng);\n"
                               "      }\n";
                        continue;
                    }
                    if (seq.length_field != f) continue;
                    if (fixed.empty()) {
                        fixed = "_fixed_" + f->cpp;
                        check += "      int64_t " + fixed + " = -1;\n";
                    }
                    const auto size = "static_cast<int64_t>(" + a->cpp + ".size())";
                    // Map cardinality is fixed even when its values are enabled.
                    const auto frozen = a->akind == 3 ? std::string("true") : "!_rand_enabled_" + a->cpp;
                    check += "      if (" + frozen + ") {\n"
                             "        if (" + fixed + " >= 0 && " + fixed + " != " + size + ") return false;\n"
                             "        " + fixed + " = " + size + ";\n      }\n";
                }
                if (auto input=domains.captures.find(f); input!=domains.captures.end()) {
                    const auto& pin=input->second.front();
                    // An input pin and the first declared bound excluding
                    // it form a witness even if several fields conflict.
                    auto* caller=domains.invocation ? ref1(domains.invocation,"With") : nullptr;
                    if (caller && lst(caller,"Attributes").size()==1 &&
                        lst(caller,"Attributes").front()->name()=="vfe.hard_intervals.9") {
                        for (const auto& origin:domains.origins[f]) {
                            auto warning=conflict_warning(origin.block,caller);
                            if (!warning.empty())
                                check+="      if ("+pin+" < "+std::to_string(origin.lo)+"LL || "+
                                       pin+" > "+std::to_string(origin.hi)+"LL) {\n"+warning+
                                       "        return false;\n      }\n";
                        }
                    }
                    // Check pins against the full intersection before consuming
                    // randomness. A frozen field must already equal every pin.
                    check += "      if (" + enabled + " && !" + contains_value(allowed,pin) + ") return false;\n";
                    for (const auto& value : input->second) {
                        check += "      if (("+enabled+" ? "+pin+" : "+old+") != "+value+") return false;\n";
                        verify += "      if ("+temp+" != "+value+") return false;\n";
                    }
                    sample += "      const int64_t "+temp+" = "+enabled+" ? "+pin+" : "+old+";\n";
                } else if (!fixed.empty()) {
                    sample += "      const int64_t " + temp + " = !" + enabled + " ? " + old + " : " +
                              fixed + " >= 0 ? " + fixed + " : " + sequence_draw(allowed) + ";\n";
                } else if (cyclic) {
                    // Shuffle a finite domain only when the previous cycle
                    // finished. Do not consume a value until all checks pass.
                    int64_t count=0;
                    for (const auto& [lo,hi]:allowed) count+=hi-lo+1;
                    const auto bag="_cycle_"+f->cpp;
                    if (count>65536) {
                        // Full unsigned bit domains admit a constant-space
                        // permutation. Translation, right xor-shift and
                        // multiplication by an odd number are bijections
                        // modulo 2^w. Each round has fresh per-cycle keys.
                        if (f->w<17 || f->w>32 || f->sgn || f->node->object_type()!=OT::BitVar ||
                            domains.cycle_floor.contains(f) || count!=(int64_t{1}<<f->w) ||
                            allowed.size()!=1 || allowed.front().first!=0) {
                            unsupported(domains.invocation,"RAND_CYCLE_SIZE: large cycle needs a full unsigned bit domain through 32 bits");
                            return {};
                        }
                        const auto mask=lit(maskv(f->w));
                        // Slot zero is the cursor. A nonempty vector lasts
                        // until the last candidate commits or a rule changes.
                        sample+="      const int64_t "+temp+" = !"+enabled+" ? "+old+" : [&]() -> int64_t {\n"
                                "        auto& _bag="+bag+";\n"
                                "        if (_bag.empty()) {\n"
                                "          _bag.resize(10);\n"
                                "          for (unsigned i=1;i<10;++i) _bag[i]=_rng() & "+mask+";\n"
                                "        }\n"
                                "        uint64_t x=_bag[0];\n"
                                "        for (unsigned i=1;i<9;i+=2) {\n"
                                "          x=(x+_bag[i]) & "+mask+";\n"
                                "          x^=x>>"+std::to_string(f->w/2)+";\n"
                                "          x=(x*(_bag[i+1]|1ULL)) & "+mask+";\n"
                                "        }\n"
                                "        return x^_bag[9];\n"
                                "      }();\n";
                        commit+="      if ("+enabled+" && ++"+bag+"[0]=="+std::to_string(count)+"LL) "+bag+".clear();\n";
                    } else {
                        std::string keep;
                        if (auto at=domains.cycle_floor.find(f);at!=domains.cycle_floor.end()) {
                            const auto floor=at->second->cpp, prior="_cycle_floor_"+f->cpp;
                            check+="      if (!"+enabled+" && "+f->cpp+"<"+floor+") return false;\n";
                            sample+="      if ("+enabled+" && "+prior+"!="+floor+") { "+bag+".clear(); "+
                                prior+"="+floor+"; }\n";
                            keep="if (i>="+floor+") ";
                            verify+="      if ("+temp+"<"+floor+") return false;\n";
                        }
                        sample+="      if ("+enabled+" && "+bag+".empty()) {\n"
                                "        "+bag+".reserve("+std::to_string(count)+");\n";
                        for (const auto& [lo,hi]:allowed)
                            sample+="        for (int64_t i="+std::to_string(lo)+"LL; i<="+std::to_string(hi)+
                                    "LL; ++i) "+keep+bag+".push_back(i);\n";
                        if (!keep.empty()) sample+="        if ("+bag+".empty()) return false;\n";
                        sample+="        std::shuffle("+bag+".begin(), "+bag+".end(), _rng);\n      }\n"
                                "      const int64_t "+temp+" = "+enabled+" ? "+bag+".back() : "+old+";\n";
                        commit+="      if ("+enabled+") "+bag+".pop_back();\n";
                    }
                } else if (domains.function_bounds.contains(f)) {
                    if (!function_sample(f,domains,allowed,conditional_sample,verify)) {
                        unsupported(domains.invocation,"RAND_FUNCTION_CALL: expected matching scalar types and acyclic inputs");
                        return {};
                    }
                } else if (allowed.size() == 1) {
                    const auto [lo, hi] = allowed.front();
                    sample += "      const int64_t " + temp + " = " + enabled +
                              " ? std::uniform_int_distribution<int64_t>(" + std::to_string(lo) + "LL, " +
                              std::to_string(hi) + "LL)(_rng) : " + old + ";\n";
                } else {
                    // One rank per legal value. No rejection loop, heap
                    // allocation or modulo bias in the generated simulation.
                    int64_t count = 0;
                    for (const auto& [lo, hi] : allowed) count += hi - lo + 1;
                    sample += "      const int64_t " + temp + " = " + enabled + " ? [&]() -> int64_t {\n"
                              "        const auto rank = std::uniform_int_distribution<int64_t>(0, " +
                              std::to_string(count - 1) + "LL)(_rng);\n";
                    int64_t start = 0;
                    for (const auto& [lo, hi] : allowed) {
                        const auto end = start + hi - lo + 1;
                        sample += "        ";
                        if (end != count) sample += "if (rank < " + std::to_string(end) + "LL) ";
                        sample += "return rank + " + std::to_string(lo - start) + "LL;\n";
                        start = end;
                    }
                    sample += "      }() : " + old + ";\n";
                }
                // Recheck the original, unmerged sets independently of
                // interval intersection and rank translation.
                for (const auto& set : d.memberships)
                    verify += "      if (!" + contains_value(set, temp) + ") return false;\n";
                for (const auto& cmp : d.comparisons)
                    verify += "      if (!(" + temp + " " + cmp + ")) return false;\n";
            }
            commit += "      if (" + enabled + ") " + f->cpp + " = static_cast<" + stype(f->w) +
                      ">(static_cast<uint64_t>(" + temp + ") & " + lit(maskv(f->w)) + ");\n";
        }
        for (auto* scope = c; scope; scope = scope->base)
            for (auto* a : scope->arr_fields)
                if (a==domains.dist_array) distribution_code(domains,check,sample,verify,commit);
                else if (auto it = domains.arrays.find(a); it != domains.arrays.end())
                    sequence_code(a, it->second, check, sample, verify, commit);
                else if (auto wide = domains.wide.find(a); wide != domains.wide.end())
                    wide_sequence_code(a, wide->second, check, sample, verify, commit);
        for (const auto& equation:domains.map_equations)
            map_equation_code(equation,sample,verify);
        if (domains.handles) child_draw=handle_sequence_draw(domains);
        return check + sample + conditional_sample + verify + domains.literal_checks + child_draw + commit + "      return true;\n";
    }
    // Independent chains can commit from leaf to root. Siblings would
    // need a joint commit plan. Track only the current preparation stack
    // so that another root can reuse a previously verified child type.
    std::unordered_set<Cls*> preparing_children_;
    std::unordered_set<Sig*> independent_edges_;
    std::unordered_set<Sig*> family_edges_;
    bool independent_child(Cls* owner, Sig* handle, Node* call) {
        auto* child=handle->cls;
        auto independent=[&](Cls* c) {
            if (c->is_interface || c->find_method("randomize") || needs_graph(c)) return false;
            for (auto name:{"pre_randomize","post_randomize"})
                if (auto* fn=c->find_method(name))
                    if (!fn->is_virtual || fn->is_static || !fn->is_task || !fn->params.empty()) return false;
            for (auto* v:lst(c->node,"Variables")) {
                if (v->object_type()!=OT::ArrayVar || v->get_field_int("VpiRandType")==1) continue;
                // Child draws stage the array with all of their scalars.
                // A parent's staged array would instead span two commits.
                auto* a=c->find_arr_field(v->name());
                if (c!=child || !random_sequence(v,a) || a->akind || a->ew>32) return false;
            }
            for (auto* f:c->fields)
                if (c!=child && f!=handle && f->vkind==3 && f->node->get_field_int("VpiRandType")!=1) return false;
            return true;
        };
        // Every dynamic parent sharing this declaration must have
        // exactly this random handle. A child's own outgoing edge is
        // validated recursively. A storage-free root can dispatch
        // into independently validated descendant families. A derived
        // owner may also link back to its own concrete base type.
        const bool local=child && child!=owner && class_assignable(owner,child);
        if (local) {
            for (auto* f:child->fields)
                if (f->vkind==3 && f->node->get_field_int("VpiRandType")==2) {
                    unsupported(call,"RAND_CHILD_GRAPH: multiple dynamic child handles");
                    return false;
                }
        }
        const bool dispatch=child && (local || (lst(child->node,"Variables").empty() &&
            lst(child->node,"Constraints").empty()));
        bool safe=child && (local || !child->base) && child!=owner && independent(child);
        for (const auto& entry:classes_) {
            auto* c=entry.get();
            if (safe && c!=child && class_assignable(c,child))
                safe=dispatch && !c->is_interface && !c->find_method("randomize") &&
                     !c->find_method("pre_randomize") && !c->find_method("post_randomize") &&
                     !uses_pins(c) && scalar_relation(c)==ScalarRelation::none;
            if (class_assignable(c,owner) || class_assignable(owner,c))
                safe=safe && (local || c!=child) && independent(c);
        }
        if (safe && local) {
            // The ongoing family walk validates the base and siblings.
            // Defer object identity checks to the live chain.
            independent_edges_.insert(handle);
            family_edges_.insert(handle);
            return true;
        }
        if (!safe || !preparing_children_.insert(child).second) {
            unsupported(call,"RAND_CHILD_GRAPH: expected an acyclic chain of independent concrete children with validated callbacks");
            return false;
        }
        const bool ok=prepare_random(child,call);
        preparing_children_.erase(child);
        if (ok) independent_edges_.insert(handle);
        return ok;
    }
#include "cpp_codegen_graph_random.inc"

    static bool has_cycles(Cls* c) {
        for (;c;c=c->base)
            for (auto* f:c->fields) if (f->node->get_field_int("VpiRandType")==3) return true;
        return false;
    }

    // Pure scalar predicates over small unsigned domains. Pack candidate
    // fields into a rank. The generated predicate takes values by copy so
    // enumeration and frozen-field filtering cannot publish partial draws.
    std::unordered_map<Cls*,std::string> scalar_draws_;

#include "cpp_codegen_scalar_relations.inc"

    std::string bit_draw(Cls* type,Node* call) {
        auto reject=[&](Node* where,const std::string& why) {
            unsupported(where,"RAND_BIT_PREDICATE: "+why);
            return std::string{};
        };
        if (type->base || !type->arr_fields.empty() || type->fields.empty() ||
            type->fields.size()!=lst(type->node,"Variables").size())
            return reject(call,"expected scalar class");
        for (const auto& c:classes_)
            if (c.get()!=type && class_assignable(c.get(),type))
                return reject(call,"polymorphic class");
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        if (!marked) return reject(call,"missing field metadata");
        std::string params,args,frozen,commit;
        unsigned width=0;
        for (auto* f:type->fields) {
            if (f->vkind || f->static_prop || f->sgn || !f->w || width+f->w>64 ||
                f->node->object_type()!=OT::BitVar || f->node->get_field_int("VpiRandType")!=2 ||
                !f->node->get_field_bool("VpiIsRandomized"))
                return reject(f->node,"expected unsigned rand bit");
            const auto slice="((_rank >> "+std::to_string(width)+") & "+lit(maskv(f->w))+")";
            params+=(width?", ":"")+std::string("uint64_t ")+f->cpp;
            args+=(width?", ":"")+slice;
            frozen+=" && (_rand_enabled_"+f->cpp+" || "+f->cpp+" == "+slice+")";
            commit+="      "+f->cpp+" = static_cast<"+stype(f->w)+">("+slice+");\n";
            width+=f->w;
        }
        // Recheck the packed input before calling the ordinary expression
        // emitter. Only deterministic, declaration-bound reads are allowed.
        unsigned budget=128;
        std::function<bool(Node*,unsigned)> valid=[&](Node* n,unsigned depth) {
            if (!n || depth>24 || !budget) return false;
            --budget;
            if (n->object_type()==OT::RefObj) {
                auto* f=type->find_field(n->name());
                return f && (!ref1(n,"Actual_group") || ref1(n,"Actual_group")==f->node);
            }
            if (n->object_type()==OT::Constant) {
                const auto k=parse_const(n);
                return k.ok && k.w<=64 && (k.b4.empty() || !k.b4[0]);
            }
            if (n->object_type()==OT::Operation) {
                auto op=n->get_field_int("VpiOpType");
                auto values=lst(n,"Operands");
                if (op==V::VpiCastOp)
                    return values.size()==1 && n->get_field_int("VpiSize")>0 &&
                        n->get_field_int("VpiSize")<=64 && !ref1(n,"Typespec") && valid(values[0],depth+1);
                return (op==V::VpiEqOp || op==V::VpiAddOp || op==V::VpiGtOp) &&
                    values.size()==2 && valid(values[0],depth+1) && valid(values[1],depth+1);
            }
            if (n->object_type()!=OT::SysFuncCall) return false;
            const auto name=n->name();
            auto values=lst(n,"Tf_call_args");
            if (name=="$countbits")
                return values.size()==2 && valid(values[0],depth+1) && valid(values[1],depth+1) &&
                       values[1]->object_type()==OT::Constant && parse_const(values[1]).fill;
            return (name=="$onehot" || name=="$onehot0" || name=="$countones" || name=="$clog2") &&
                values.size()==1 && valid(values[0],depth+1);
        };
        std::vector<Node*> terms;
        for (auto* b:lst(type->node,"Constraints")) {
            auto tags=lst(b,"Attributes"),items=lst(b,"Constraint_items");
            if (!b->get_field_bool("VpiIsConstraintEnabled") || tags.size()!=1 || items.empty() ||
                (tags[0]->name()!="vfe.bit_predicate.1" && tags[0]->name()!="vfe.hard_intervals.1"))
                return reject(b,"unsupported companion constraint");
            for (auto* term:items) {
                if (!valid(term,0)) return reject(term,"unsupported predicate node");
                terms.push_back(term);
            }
        }
        // One-hot domains are sparse even at 64 bits. Enumerate positions
        // only if a mandatory term explicitly requires exactly one set bit.
        bool sparse=false;
        if (type->fields.size()==1) for (auto* term:terms) {
            auto* fn=term;
            bool equality=term->object_type()==OT::Operation && term->get_field_int("VpiOpType")==V::VpiEqOp;
            if (equality) {
                auto operands=lst(term,"Operands");
                if (operands[1]->object_type()!=OT::Constant || parse_const(operands[1]).v()!=1) continue;
                fn=operands[0];
            }
            if (fn->object_type()==OT::SysFuncCall &&
                (fn->name()=="$onehot" || (equality && fn->name()=="$countones")) &&
                lst(fn,"Tf_call_args").front()->object_type()==OT::RefObj) sparse=true;
        }
        if (width>16 && !sparse) return reject(call,"dense domain exceeds 16 bits");
        auto* saved=cur_cls_;
        auto* scope=cur_scope_;
        auto* fn=cur_fn_;
        cur_cls_=type;
        cur_scope_=type->node;
        cur_fn_=nullptr;
        std::string predicate="true";
        for (auto* term:terms) {
            auto shape=self(term);
            predicate+=" && (("+gen(term,shape.w,shape.s)+") != 0)";
        }
        cur_fn_=fn;
        cur_scope_=scope;
        cur_cls_=saved;
        auto count=std::to_string(sparse ? width : (1u<<width));
        // Reservoir sampling over all legal ranks is uniform, consumes
        // constant scratch space and reports failure only after exhaustion.
        return "      const auto _legal=[]("+params+") { return "+predicate+"; };\n"
               "      uint64_t _choice=0, _seen=0;\n"
               "      for (unsigned _i=0; _i<"+count+"; ++_i) {\n"
               "        const uint64_t _rank="+(sparse?"(1ULL << _i)":"_i")+";\n"
               "        if (true"+frozen+" && _legal("+args+") &&\n"
               "            std::uniform_int_distribution<uint64_t>(1,++_seen)(_rng)==1) _choice=_rank;\n"
               "      }\n"
               "      const uint64_t _rank=_choice;\n"
               "      if (!_seen || !_legal("+args+")) return false;\n"+commit+
               "      return true;\n";
    }

    std::unordered_set<Cls*> random_classes_;
    // Library classes whose random draw has no translation, with the first refusal. A package such
    // as UVM declares many classes that a design never randomizes, but they share a base with
    // the ones it does. Drawing one of these stops the simulation with that message instead.
    std::unordered_map<Cls*, std::string> undrawn_;

    static bool in_package(Node* n) {
        for (; n; n = n->parent)
            if (n->object_type() == OT::Package) return true;
        return false;
    }

    // Runs a check of one class and turns its refusal into a stop at run time, unless the design
    // itself randomizes that very class.
    template <class Check> bool allow_undrawn(Cls* c, Cls* called, Node* call, Check&& check) {
        const size_t errors = res_.errors.size();
        if (check()) return true;
        if (!in_package(c->node) || (c == called && !in_package(call))) return false;
        std::string reason = res_.errors.size() > errors ? res_.errors[errors] : "class randomization requires constraint solving";
        while (res_.errors.size() > errors) {
            errset_.erase(res_.errors.back());
            res_.errors.pop_back();
        }
        random_domains_.erase(c);
        graph_draws_.erase(c);
        scalar_draws_.erase(c);
        random_classes_.insert(c);
        undrawn_.emplace(c, std::move(reason));
        return true;
    }

    std::string undrawn_stop(Cls* c) const {
        return "      vsim_log::message(vsim_log::Level::error, \"" + cstr("%Error: randomize() of " + c->sv_name + ": " + undrawn_.at(c)) + "\\n\");\n"
               "      _g_top->_record_task(true, true);\n"
               "      return false;\n";
    }

    bool prepare_random(Cls* type, Node* call) {
        if (auto it = undrawn_.find(type); type && it != undrawn_.end()) {
            if (in_package(call)) return true;
            err(it->second);
            return false;
        }
        if (!type || !compat() || opts_.four_state || opts_.threads != 1 || type->is_interface)
            return prepare_family(type, call);
        return allow_undrawn(type, type, call, [&] { return prepare_family(type, call); });
    }

    bool prepare_family(Cls* type, Node* call) {
        Cls* const called = type;
        const bool general = general_class(type);
        if (!compat() || opts_.four_state || opts_.threads != 1 || !type || type->is_interface) {
            unsupported(call, "object randomization requires a concrete single-thread two-state model");
            return false;
        }
        if (!general && uses_pins(type)) return prepare_pins(type,call);
        const auto relation=general ? ScalarRelation::none : scalar_relation(type);
        if (relation==ScalarRelation::shift) return prepare_shift_tree(type,call,true);
        for (auto* f:type->fields)
            if (!general && f->vkind==3 && f->cls && scalar_relation(f->cls)==ScalarRelation::shift &&
                f->node->get_field_int("VpiRandType")==2)
                return prepare_shift_tree(type,call,false);
        if (relation!=ScalarRelation::none) {
            if (ref1(call,"With") || (call->name()=="randomize" && !lst(call,"Tf_call_args").empty())) {
                unsupported(call,"RAND_BIT_PREDICATE: inline or partial activation");
                return false;
            }
            if (scalar_draws_.contains(type)) return true;
            auto result=relation==ScalarRelation::words ? word_draw(type,call) :
                        relation==ScalarRelation::guarded ? guarded_draw(type,call) :
                        relation==ScalarRelation::reduction ? reduction_draw(type,call) :
                        relation==ScalarRelation::queues ? queue_bounds_draw(type,call) :
                        relation==ScalarRelation::bundle ? bundle_draw(type,call) :
                        relation==ScalarRelation::structure ? struct_draw(type,call) :
                        relation==ScalarRelation::members ? member_draw(type,call) :
                        relation==ScalarRelation::chain ? chain_draw(type,call) :
                        relation==ScalarRelation::power ? power_draw(type,call) : bit_draw(type,call);
            if (result.empty()) return false;
            scalar_draws_.emplace(type,std::move(result));
            random_classes_.insert(type);
            return true;
        }
        if (graph_draws_.contains(type)) return true;
        if (!general && !type->base && (graph_block(ref1(call,"With")) || needs_graph(type))) {
            if (has_cycles(type)) {
                unsupported(call,"RAND_CYCLE_DOMAIN: joint cyclic domains require a joint permutation");
                return false;
            }
            auto draw=graph_draw(type,call,nullptr);
            if (draw.empty()) return false;
            graph_draws_.emplace(type,std::move(draw));
            random_classes_.insert(type);
            return true;
        }
        while (type->base) type = type->base;
        if (random_classes_.contains(type)) return true;
        std::vector<Cls*> family;
        for (auto& entry : classes_) {
            auto* c = entry.get();
            if (!class_assignable(c, type)) continue;
            family.push_back(c);
            if (!allow_undrawn(c, called, call, [&] { return prepare_class(c, call); })) return false;
        }
        random_classes_.insert(family.begin(), family.end());
        return true;
    }

    // One class of the family. Its draw replaces the inherited one.
    bool prepare_class(Cls* c, Node* call) {
        if (general_class(c)) return prepare_general(c, call);
        bool marked = false;
        for (auto* tag : lst(c->node, "Attributes"))
            if (tag->name() == "vfe.random_fields" && tag->get_field_string("VpiValue") == "1")
                marked = true;
        Domains domains;
        domains.invocation = call;
        if (!marked) {
            unsupported(call, "random field metadata missing, rebuild with VFE-M10-RAND-029");
            return false;
        }
        // A sibling may need a graph draw even when the method
        // was looked up through an unconstrained base. Never feed
        // those predicates to the independent interval solver.
        if (c->base && needs_graph(c)) {
            if (has_cycles(c)) {
                unsupported(call,"RAND_CYCLE_DOMAIN: joint cyclic domains require a joint permutation");
                return false;
            }
            auto draw=graph_draw(c,call,nullptr);
            if (draw.empty()) return false;
            graph_draws_.emplace(c,std::move(draw));
            return true;
        }
        if (!collect_domains(c, domains)) return false;
        // Even an unconstrained parent needs deferred scalar writes
        // when a child draw can fail.
        bool has_child=false;
        for (auto* scope=c; scope && !has_child; scope=scope->base)
            has_child=std::any_of(scope->fields.begin(),scope->fields.end(),[](auto* f) {
                return f->vkind==3 && f->node->get_field_int("VpiRandType")==2;
            });
        if (has_cycles(c) && (has_child || domains.ordered || domains.address || domains.handles ||
            domains.distributed || !domains.arrays.empty() || !domains.wide.empty() ||
            !domains.order.empty() || !domains.order_bounds.empty() || !domains.unsigned_terms.empty())) {
            unsupported(call,"RAND_CYCLE_DOMAIN: expected independent scalar intervals");
            return false;
        }
        for (auto* f:c->fields) if (f->w>64 && !f->sgn && !f->static_prop &&
            f->node->object_type()==OT::BitVar && f->node->get_field_int("VpiRandType")==2)
            domains.independent_wide=true;
        if ((domains.independent_wide || !domains.wide_nonzero.empty()) && (has_child || c->base || has_cycles(c) ||
            domains.ordered || domains.address || domains.distributed || domains.handles ||
            !domains.arrays.empty() || !domains.wide.empty() || !domains.order.empty())) {
            unsupported(call,"RAND_WIDE: expected independent unsigned fields");
            return false;
        }
        if (!domains.guards.empty() || has_child || domains.ordered || domains.address || domains.handles || domains.distributed ||
            domains.independent_wide || !domains.wide_nonzero.empty() || !domains.scalars.empty() || !domains.arrays.empty() || !domains.wide.empty()) {
            for (auto* scope = c; scope; scope = scope->base) for (auto* f : scope->fields) {
                if (f != c->find_field(f->sv_name)) {
                    unsupported(call, "shadowed fields in constrained class");
                    return false;
                }
            }
            random_domains_[c] = std::move(domains);
        }
        for (auto* v : lst(c->node, "Variables")) {
            const auto kind = v->get_field_int("VpiRandType");
            if (kind == 1) continue;
            if (kind==2 && v->object_type()==OT::ArrayVar &&
                (random_sequence(v, c->find_arr_field(v->name())) ||
                 handle_sequence(v,c->find_arr_field(v->name())))) continue;
            const auto field = c->field_map.find(v->name());
            const auto t = v->object_type();
            if (kind==2 && t==OT::ClassVar && field!=c->field_map.end() && field->second->node==v &&
                field->second->vkind==3 && !field->second->static_prop && v->get_field_bool("VpiIsRandomized")) {
                if (!independent_child(c,field->second,call)) return false;
                continue;
            }
            if (t==OT::RealVar) {
                // Constrained real arithmetic and cyclic real variables have
                // no translation to the bounded integral domain solver.
                if (kind!=2 || field==c->field_map.end() || field->second->node!=v ||
                    field->second->vkind!=1 || field->second->w!=64 || field->second->static_prop ||
                    !v->get_field_bool("VpiIsRandomized") || c->base || random_domains_.contains(c) ||
                    !lst(c->node,"Constraints").empty()) {
                    unsupported(v,"RAND_REAL: expected independent instance rand real");
                    return false;
                }
                continue;
            }
            const bool integral = t == OT::ByteVar || t == OT::ShortIntVar || t == OT::IntVar ||
                t == OT::LongIntVar || t == OT::IntegerVar || t == OT::BitVar || t == OT::LogicVar ||
                t == OT::EnumVar;
            if ((kind != 2 && kind != 3) || !integral || field == c->field_map.end() || field->second->node != v ||
                (field->second->static_prop && kind!=2) || !v->get_field_bool("VpiIsRandomized") ||
                (field->second->w>64 && (!random_domains_.contains(c) ||
                 (!random_domains_.at(c).wide_nonzero.contains(field->second) &&
                  !(random_domains_.at(c).independent_wide && kind==2 && t==OT::BitVar &&
                    !field->second->sgn && !field->second->static_prop))))) {
                unsupported(call, "object randomization needs rand or nonstatic randc integral fields up to 64 bits: " + v->name());
                return false;
            }
        }
        return true;
    }

    static bool random_builtin(const std::string& name) {
        return name == "randomize" || name == "srandom" || name == "get_randstate" ||
               name == "set_randstate" || name == "rand_mode";
    }

    // Compile one virtual draw per call site. The static receiver controls
    // name visibility. Each possible dynamic class contributes its own
    // inherited hard bounds, with no mutation of the ordinary draw plan.
    // Contract .8 represents (selector == k) -> (target == pin).
    // Remove k only when the pin is impossible, then sample the target
    // from its original domain on the false arm. The ordinary scalar
    // pipeline checks frozen fields and both candidates before publishing.
    bool guarded_candidates(Node* block, Cls* scope, Cls* dynamic, Domains& domains, std::string& code) {
        auto items=lst(block,"Constraint_items");
        if (items.size()!=2 || !items[0] || items[0]->object_type()!=OT::Operation ||
            items[0]->get_field_int("VpiOpType")!=V::VpiEqOp || domains.captures.size()!=1 ||
            !domains.solve_order.empty() || !domains.arrays.empty() || !domains.wide.empty() ||
            domains.distributed || domains.dist_array) return false;
        auto test=lst(items[0],"Operands");
        if (test.size()!=2) return false;
        auto* sel=scope->find_field(object_relation_field(test[0],domains.invocation,scope));
        auto k=interval_bound(test[1]);
        auto* target=domains.captures.begin()->first;
        if (!k || !sel || sel==target || sel->static_prop || sel->vkind || sel->w!=32 ||
            !sel->node || !integral_leaf(sel->node) || dynamic->find_field(sel->sv_name)!=sel ||
            target->w!=32 || !integral_leaf(target->node) || domains.captures.at(target).size()!=1)
            return false;
        const auto kind=sel->node->get_field_int("VpiRandType");
        if (kind!=1 && kind!=2) return false;
        const auto trigger=std::to_string(*k)+"LL";
        const auto pin=domains.captures.at(target).front();
        const auto values=allowed_intervals(domains.scalars.at(target));
        if (values.empty()) { code="      return false;\n"; return true; }
        auto old=[](Sig* f) {
            return f->sgn ? "vsim_sext("+f->cpp+",32)" : "static_cast<int64_t>("+f->cpp+")";
        };
        const auto enable="_rand_enabled_"+target->cpp;
        code="      const bool _can_pin = "+contains_value(values,pin)+
             " && ("+enable+" || "+old(target)+" == "+pin+");\n";
        std::string actual=old(sel);
        if (kind==2) {
            auto domain=domains.scalars.try_emplace(sel,integral_domain(32,sel->sgn)).first->second;
            const auto all=allowed_intervals(domain);
            if (all.empty()) { code="      return false;\n"; return true; }
            RandSet rest;
            for (const auto& [lo,hi]:all) {
                if (lo<*k) rest.emplace_back(lo,std::min(hi,*k-1));
                if (hi>*k) rest.emplace_back(std::max(lo,*k+1),hi);
            }
            if (rest.empty()) code+="      if (!_can_pin) return false;\n";
            auto draw=sequence_draw(all);
            if (!rest.empty()) draw="(_can_pin ? "+draw+" : "+sequence_draw(rest)+")";
            code+="      const int64_t _selector = _rand_enabled_"+sel->cpp+" ? "+draw+" : "+old(sel)+";\n";
            domains.captures[sel]={"_selector"};
            actual="_next_"+sel->cpp;
        } else code+="      const int64_t _selector = "+old(sel)+";\n";
        code+="      if (_selector == "+trigger+" && !_can_pin) return false;\n"
              "      const int64_t _selected = _selector == "+trigger+" ? "+pin+" : ("+
              enable+" ? "+sequence_draw(values)+" : "+old(target)+");\n";
        domains.captures[target]={"_selected"};
        domains.literal_checks+="      if ("+actual+" == "+trigger+" && _next_"+target->cpp+
                                " != "+pin+") return false;\n";
        return true;
    }

#include "cpp_codegen_scoped_equality.inc"
#include "cpp_codegen_general_random.inc"
    std::unordered_map<Cls*, std::string> inline_draws_;
    std::unordered_map<Cls*, std::unordered_map<Node*, std::string>> inline_methods_;
    size_t inline_serial_ = 0;
    std::string inline_random_call(Node* call, Cls* type, const std::string& receiver, Node* block) {
        if (graph_draws_.contains(type)) {
            auto& methods=inline_methods_[type];
            if (auto it=methods.find(block);it!=methods.end()) return receiver+it->second+"()";
            auto draw=graph_draw(type,call,block);
            if (draw.empty()) return "0ULL";
            auto method="_inline_random_"+std::to_string(inline_serial_++);
            unmasked_inline_.insert(type); inline_draws_[type]+="    int "+method+"() {\n"+draw+"    }\n";
            methods.emplace(block,method);
            return receiver+method+"()";
        }
        // Sizing and expression emission may visit the same call twice.
        // Scope the cache to the concrete static specialization.
        InlineInputs inputs;
        if (!capture_inputs(block,type,inputs)) {
            unsupported(call,"RAND_CAPTURE_INPUT: expected a bound input formal or an unambiguous caller int");
            return "0ULL";
        }
        auto attrs=lst(block,"Attributes");
        const bool scoped=attrs.size()==1 && attrs.front()->name()=="vfe.scoped_equality.1";
        if (scoped && cur_cls_) {
            inputs.parameters=cur_cls_->cpp+"* _caller";
            inputs.arguments="this";
        }
        auto& methods = inline_methods_[type];
        const auto args="("+inputs.arguments+")";
        if (auto it = methods.find(block); it != methods.end()) return receiver + it->second + args;
        const auto method = "_inline_random_" + std::to_string(inline_serial_++);
        for (auto& entry : classes_) {
            auto* dynamic = entry.get();
            if (!class_assignable(dynamic, type)) continue;
            if (undrawn_.contains(dynamic)) {
                inline_draws_[dynamic] += "    virtual int " + method + "(" + inputs.parameters + ")" +
                    (dynamic == type ? "" : " override") + " {\n" + undrawn_stop(dynamic) + "    }\n";
                continue;
            }
            Domains domains;
            if (auto found = random_domains_.find(dynamic); found != random_domains_.end())
                domains = found->second;
            domains.invocation = call;
            for (auto* scope = dynamic; scope; scope = scope->base)
                for (auto* f : scope->fields)
                    if (dynamic->find_field(f->sv_name) != f) {
                        unsupported(call, "shadowed fields in inline randomization");
                        return "0ULL";
                    }
            std::string preamble;
            if (block->object_type()!=OT::Constraint || (scoped ?
                !scoped_equality(block,type,dynamic,domains,preamble) :
                !collect_block(block,type,dynamic,domains,&inputs))) {
                unsupported(call,scoped ? "RAND_SCOPED: expected a pure supported getter or scoped scalar equality" :
                    "inline constraint requires visible nonstatic rand integral fields up to 32 bits");
                return "0ULL";
            }
            if (lst(block,"Attributes").front()->name()=="vfe.hard_intervals.8" &&
                !guarded_candidates(block,type,dynamic,domains,preamble)) {
                unsupported(call,"RAND_GUARD_DOMAIN: expected independent 32-bit selector and target");
                return "0ULL";
            }
            std::string body;
            if (family_modes_.contains(dynamic) || has_choice(dynamic)) {
                if (!family_mode(dynamic,call) || !preamble.empty() || !inputs.parameters.empty() ||
                    attrs.size()!=1 || (attrs[0]->name()!="vfe.hard_intervals.1" && attrs[0]->name()!="vfe.hard_intervals.4")) {
                    unsupported(call,"RAND_CONSTRAINT_MODE: expected an inline literal interval");
                    return "0ULL";
                }
                body=masked_draw(dynamic,call,block,type,&inputs);
            } else {
                unmasked_inline_.insert(dynamic);
                body=interval_draw(dynamic,domains);
            }
            inline_draws_[dynamic] += "    virtual int " + method + "(" + inputs.parameters + ")" +
                (dynamic == type ? "" : " override") + " {\n"
                "      _pre_tree();\n"
                "      const bool solved = [&]() -> bool {\n" + preamble + body +
                "      }();\n"
                "      if (!solved) return 0;\n"
                "      _post_tree();\n"
                "      return 1;\n"
                "    }\n";
        }
        methods.emplace(block, method);
        return receiver + method + args;
    }

    // A one-property activation list is transient. Never toggle rand_mode
    // or publish a candidate before all comparisons have been checked.
    std::string explicit_field_call(Node* call, Cls* type, const std::string& receiver, Node* block, Node* arg) {
        auto reject=[&]() {
            unsupported(call,"RAND_FIELD_LIST: expected one writable integral field and independent comparisons");
            return std::string("0ULL");
        };
        auto attrs=lst(block,"Attributes");
        auto items=lst(block,"Constraint_items");
        if (!arg || arg->object_type()!=OT::RefObj || ref1(arg,"Actual_group") ||
            attrs.size()!=1 || attrs[0]->name()!="vfe.object.field.1" || items.empty() ||
            !block->get_field_bool("VpiIsConstraintEnabled")) return reject();
        auto* f=type->find_field(arg->name());
        if (!f || !f->node || f->static_prop || f->node->get_field_bool("VpiConstantVariable") ||
            !integral_leaf(f->node) || !f->w || f->w>32) return reject();
        // A derived object may add constraints or hide the field. The
        // one-dimensional solver cannot drop those conditions.
        for (auto& cls:classes_) {
            if (!class_assignable(cls.get(),type)) continue;
            if (cls->find_field(f->sv_name)!=f) return reject();
            for (auto* base=cls.get();base;base=base->base)
                if (!lst(base->node,"Constraints").empty()) return reject();
        }
        auto domain=integral_domain(f->w,f->sgn);
        for (auto* op:items) {
            if (!op || op->object_type()!=OT::Operation) return reject();
            auto args=lst(op,"Operands");
            if (args.size()!=2 || !args[0] || args[0]->object_type()!=OT::RefObj ||
                args[0]->name()!=f->sv_name || ref1(args[0],"Actual_group")) return reject();
            auto n=interval_bound(args[1]);
            if (!n || !restrict_interval(domain,op,*n)) return reject();
        }
        auto& methods=inline_methods_[type];
        if (auto it=methods.find(block);it!=methods.end()) return receiver+it->second+"()";
        auto name="_inline_random_"+std::to_string(inline_serial_++);
        std::string body="      m_pre_randomize();\n";
        if (domain.lo>domain.hi) body+="      return 0;\n";
        else {
            body+="      const auto _pick=std::uniform_int_distribution<int64_t>("+
                  std::to_string(domain.lo)+"LL,"+std::to_string(domain.hi)+"LL)(_rng);\n";
            for (auto& cmp:domain.comparisons)
                body+="      if (!(_pick "+cmp+")) return 0;\n";
            body+="      "+f->cpp+"=static_cast<decltype("+f->cpp+")>(static_cast<uint64_t>(_pick) & "+
                  lit(maskv(f->w))+");\n      m_post_randomize();\n      return 1;\n";
        }
        unmasked_inline_.insert(type); inline_draws_[type]+="    int "+name+"() {\n"+body+"    }\n";
        methods.emplace(block,name);
        return receiver+name+"()";
    }

    // An unconstrained activation list describes a temporary set of storage
    // locations, independent of the receiver's persistent rand_mode bits.
    // Resolve only simple property paths. A selected handle draws its active
    // fields through dynamic dispatch, without traversing non-rand handles.
    std::string activation_call(Node* call, Cls* type, const std::string& receiver) {
        auto reject=[&]() {
            unsupported(call,"RAND_ACTIVATION: expected writable integral paths and at most one independent handle without constraints or hooks");
            return std::string("0ULL");
        };
        auto& methods=inline_methods_[type];
        if (auto it=methods.find(call);it!=methods.end()) return receiver+it->second+"()";
        // The arguments name variables of the object itself (IEEE 1800-2023 18.11). A path from the object's own
        // handle, as in o.randomize(o.x), means the same.
        const auto owns=[&](std::string_view name) {
            const std::string root(name.substr(0,name.find_first_of(".[(:")));
            return !root.empty() && (type->find_field(root) || type->find_arr_field(root));
        };
        for (auto* arg:lst(call,"Tf_call_args")) {
            if (arg && (arg->object_type()==OT::Constant || owns(arg->name()))) continue;
            const auto path=arg && arg->object_type()==OT::HierPath ? lst(arg,"Path_elems") : std::vector<Node*>{};
            if (!path.empty() && path[0] && owns(path[0]->name())) continue;
            const auto* object=ref1(call,"Prefix");
            if (path.size()>1 && path[0] && path[1] && object && path[0]->name()==object->name() && owns(path[1]->name())) continue;
            unsupported(call,"RAND_ARGUMENT: randomize() takes the names of the object's own variables");
            return std::string("0ULL");
        }

        // A single explicit integral target overrides the stored modes
        // for this call only. Keep hard constraints on frozen siblings.
        const auto supplied=lst(call,"Tf_call_args");
        if (supplied.size()==1 && supplied[0] && supplied[0]->object_type()==OT::RefObj &&
            random_domains_.contains(type) && !type->base && !has_cycles(type)) {
            auto* target=scalar_target(type,type,supplied[0]->name());
            const auto& d=random_domains_.at(type);
            bool simple=target && !d.ordered && !d.address && !type->is_interface && !type->find_method("pre_randomize") && !type->find_method("post_randomize") &&
                !type->find_method("randomize") && !d.handles && d.arrays.empty() && d.wide.empty() &&
                d.order.empty() && d.order_bounds.empty() && d.unsigned_terms.empty() && !d.distributed;
            for (auto& entry:classes_)
                if (entry.get()!=type && class_assignable(entry.get(),type)) simple=false;
            for (auto* f:type->fields)
                if (f->vkind==3 || f->node->object_type()==OT::EnumVar) simple=false;
            for (auto* block:lst(type->node,"Constraints")) {
                auto tags=lst(block,"Attributes");
                if (tags.size()!=1 || !tags[0]->name().starts_with("vfe.hard_intervals.")) simple=false;
            }
            if (simple) {
                auto body=interval_draw(type,d,target,true);
                if (body.empty()) return reject();
                const auto name="_activate_"+std::to_string(inline_serial_++);
                unmasked_inline_.insert(type); inline_draws_[type]+="    int "+name+"() {\n"+body+"    }\n";
                methods.emplace(call,name);
                return receiver+name+"()";
            }
        }

        // Check possible dynamic types before selecting a straight-line
        // implementation. A hidden declaration cannot reuse static storage.
        auto independent=[&](Cls* owner, Sig* field) {
            for (auto& item:classes_) {
                auto* c=item.get();
                if (!class_assignable(c,owner)) continue;
                if ((field && c->find_field(field->sv_name)!=field) ||
                    c->find_method("randomize") || c->find_method("pre_randomize") ||
                    c->find_method("post_randomize")) return false;
                for (auto* base=c;base;base=base->base) {
                    if (!lst(base->node,"Constraints").empty()) return false;
                    for (auto* f:base->fields)
                        if (f->vkind==3 && f->node->get_field_int("VpiRandType")!=1) return false;
                    for (auto* a:lst(base->node,"Variables"))
                        if (a->object_type()==OT::ArrayVar && a->get_field_int("VpiRandType")!=1) return false;
                }
            }
            return true;
        };
        // Partial activation must not bypass the permutation or consume
        // a sibling's entry. Prove independence across all dynamic types.
        for (const auto& entry:classes_) {
            if (!class_assignable(entry.get(),type) || !has_cycles(entry.get())) continue;
            const auto args=lst(call,"Tf_call_args");
            if (args.size()!=1 || !args[0] || args[0]->object_type()!=OT::RefObj) return reject();
            auto* selected=type->find_field(args[0]->name());
            if (!selected || selected->static_prop || selected->vkind || !selected->node ||
                !independent(type,selected) || !integral_leaf(selected->node) ||
                selected->node->get_field_bool("VpiConstantVariable") ||
                selected->node->object_type()==OT::EnumVar || !selected->w || selected->w>32) return reject();
            if (selected->node->get_field_int("VpiRandType")!=3) break;
            Domains one;
            one.invocation=call;
            one.scalars.emplace(selected,integral_domain(selected->w,false));
            auto body=interval_draw(type,std::move(one),selected);
            if (body.empty()) return reject();
            const auto name="_activate_"+std::to_string(inline_serial_++);
            unmasked_inline_.insert(type); inline_draws_[type]+="    int "+name+"() {\n"+body+"    }\n";
            methods.emplace(call,name);
            return receiver+name+"()";
        }
        struct Target { Sig* field; std::string owner, slot; };
        std::vector<Target> scalars;
        std::string child, bindings;
        Cls* child_type=nullptr;
        auto* prefix=ref1(call,"Prefix");
        for (auto* arg:lst(call,"Tf_call_args")) {
            if (!arg) return reject();
            auto path=arg->object_type()==OT::HierPath ? path_elems(arg) : std::vector<Node*>{arg};
            if (path.empty()) return reject();
            // Accept an explicit receiver only with the same bound declaration.
            // A matching spelling in a different scope is insufficient.
            if (path.size()>1 && prefix && prefix->object_type()==OT::RefObj &&
                ref1(prefix,"Actual_group") && ref1(path.front(),"Actual_group")==ref1(prefix,"Actual_group") &&
                !type->find_field(path.front()->name())) path.erase(path.begin());
            Cls* c=type;
            std::string owner="this";
            for (size_t i=0;i<path.size();++i) {
                auto* part=path[i];
                if (!part || part->object_type()!=OT::RefObj) return reject();
                auto* f=c->find_field(part->name());
                if (!f || !f->node || f->static_prop || !independent(c,f)) return reject();
                const auto slot=owner+"->"+f->cpp;
                if (f->vkind==3) {
                    if (!f->cls || f->cls->is_interface) return reject();
                    c=f->cls;
                    owner=checked_instance(call,slot);
                    if (!cur_cls_) owner="_g_top->"+owner;
                    if (i+1==path.size()) {
                        if (!child.empty() || !independent(c,nullptr) || !prepare_random(c,call)) return reject();
                        child=owner;
                        child_type=c;
                    }
                } else {
                    if (i+1!=path.size() || !integral_leaf(f->node) || !f->w || f->w>32 ||
                        f->node->get_field_bool("VpiConstantVariable")) return reject();
                    if (std::none_of(scalars.begin(),scalars.end(),[&](const Target& t){return t.slot==slot;}))
                        scalars.push_back({f,owner,slot});
                }
            }
        }
        // Bind every destination before writing. Alias checks compare actual
        // storage, including a property also reached by a whole-child draw.
        std::string writes;
        if (!child.empty()) bindings+="      const auto& _child="+child+";\n";
        for (size_t i=0;i<scalars.size();++i) {
            const auto& t=scalars[i];
            const auto slot="_slot"+std::to_string(i);
            bindings+="      auto& "+slot+"="+t.slot+";\n";
            std::string guard;
            for (size_t j=0;j<i;++j)
                if (scalars[j].field==t.field) guard+="&"+slot+"!=&_slot"+std::to_string(j)+" && ";
            if (child_type && child_type->find_field(t.field->sv_name)==t.field &&
                t.field->node->get_field_int("VpiRandType")==2) {
                const auto address=t.owner=="this" ? t.owner : t.owner+".get()";
                guard+="(static_cast<const void*>("+address+")!=static_cast<const void*>(_child.get()) || !"+
                    "_child->_rand_enabled_"+t.field->cpp+") && ";
            }
            writes+="      "+(guard.empty() ? "" : "if ("+guard.substr(0,guard.size()-4)+") ")+slot+
                "=static_cast<"+stype(t.field->w)+">(_rng() & "+lit(maskv(t.field->w))+");\n";
        }
        const auto name="_activate_"+std::to_string(inline_serial_++);
        if (!child.empty()) bindings+="      if (!_child->_draw_fields()) return 0;\n";
        unmasked_inline_.insert(type); inline_draws_[type]+="    int "+name+"() {\n"+bindings+writes+"      return 1;\n    }\n";
        methods.emplace(call,name);
        return receiver+name+"()";
    }

    // A null activation validates current storage. It does not borrow the
    // ordinary sampler, whose initializers may advance cyclic or RNG state.
    // Emit virtual checks so a base handle sees all derived predicates.
    std::unordered_map<Cls*,std::string> state_checks_;
    std::string check_state_call(Node* call, Cls* type, const std::string& receiver) {
        auto reject=[&](Node* site) {
            unsupported(site,"RAND_STATE_CHECK: expected matching integral member comparisons without nested draws");
            return std::string("0ULL");
        };
        if (!compat() || opts_.four_state || opts_.threads!=1 || !type || type->is_interface || ref1(call,"With")) return reject(call);
        for (auto& entry:classes_) {
            auto* dynamic=entry.get();
            if (!class_assignable(dynamic,type) || state_checks_.contains(dynamic)) continue;
            std::string body="    virtual int _check_state() {\n      m_pre_randomize();\n";
            for (auto* c=dynamic;c;c=c->base) {
                const auto tags=lst(c->node,"Attributes");
                if (std::none_of(tags.begin(),tags.end(),[](Node* tag) {
                    return tag && tag->name()=="vfe.random_fields" && tag->get_field_string("VpiValue")=="1";
                })) return reject(call);
                for (auto* field:lst(c->node,"Variables")) {
                    if (field->get_field_int("VpiRandType")==1 || integral_leaf(field) ||
                        field->object_type()==OT::LongIntVar) continue;
                    // IEEE 1800-2017 18.5.9 and 18.11.1. Only active rand
                    // handles bring a child into the solve. A check-only call
                    // has none, even if a child currently violates its own
                    // constraints. Do not dereference it or call its hooks.
                    if (field->object_type()==OT::ClassVar && field->get_field_int("VpiRandType")==2) {
                        auto* handle=c->find_field(field->name());
                        if (!handle || handle->node!=field || handle->vkind!=3 || !handle->cls ||
                            handle->static_prop || dynamic->find_field(field->name())!=handle) return reject(field);
                        continue;
                    }
                    // randomize(null) leaves containers as state. Require real
                    // storage, but never enter the sequence solver, resize a
                    // field or advance its RNG. The predicate walk below still
                    // rejects any unhandled constraint, including array terms.
                    if (field->object_type()!=OT::ArrayVar || field->get_field_int("VpiRandType")!=2 ||
                        !field->get_field_bool("VpiIsRandomized")) return reject(field);
                    auto* a=c->find_arr_field(field->name());
                    const auto elements=lst(field,"Variables");
                    if (!a || a!=dynamic->find_arr_field(field->name()) || a->static_prop ||
                        a->bounded_queue || a->elem_cls || a->elem_is_str || a->elem_is_real ||
                        a->key_cls || !a->axes.empty() || !a->fixed_axes.empty() ||
                        elements.size()!=1 || elements.front()->object_type()!=OT::IntVar ||
                        a->ew!=32 || (!a->wildcard_key && !random_sequence(field,a))) return reject(field);
                }
                for (auto* block:lst(c->node,"Constraints")) {
                    const auto attrs=lst(block,"Attributes");
                    if (attrs.size()!=1 || (attrs.front()->name()!="vfe.member_bounds.1" &&
                        attrs.front()->name()!="vfe.field_order.1") || !block->get_field_bool("VpiIsConstraintEnabled") ||
                        lst(block,"Constraint_items").empty()) return reject(block);
                    for (auto* term:lst(block,"Constraint_items")) {
                        if (!term || term->object_type()!=OT::Operation) return reject(block);
                        auto args=lst(term,"Operands");
                        if (args.size()!=2 || !args[0] || !args[1] || args[0]->object_type()!=OT::RefObj ||
                            args[1]->object_type()!=OT::RefObj) return reject(term);
                        auto* a=c->find_field(args[0]->name());
                        auto* b=c->find_field(args[1]->name());
                        if (!a || !b || a->static_prop || b->static_prop || a->vkind || b->vkind ||
                            a->w!=b->w || a->sgn!=b->sgn || !a->w ||
                            dynamic->find_field(a->sv_name)!=a || dynamic->find_field(b->sv_name)!=b) return reject(term);
                        auto op=term->get_field_int("VpiOpType");
                        std::string sign,method;
                        switch (op) {
                            case V::VpiGtOp: sign=">"; method="gt"; break;
                            case V::VpiLtOp: sign="<"; method="lt"; break;
                            case V::VpiGeOp: sign=">="; method="ge"; break;
                            case V::VpiLeOp: sign="<="; method="le"; break;
                            default: return reject(term);
                        }
                        auto read=[](Sig* f) {
                            return f->sgn ? "vsim_sext("+f->cpp+","+std::to_string(f->w)+")" : f->cpp;
                        };
                        auto condition=a->w>64 ? a->cpp+(a->sgn ? ".s" : ".u")+method+"("+b->cpp+")" :
                            read(a)+sign+read(b);
                        body+="      if (!("+condition+")) return 0;\n";
                    }
                }
            }
            state_checks_[dynamic]=body+"      m_post_randomize();\n      return 1;\n    }\n";
        }
        return receiver+"_check_state()";
    }

    std::string random_call(Node* call, Cls* cls, const std::string& receiver) {
        const size_t errors=res_.errors.size(), repeats=repeated_errors_;
        auto code=draw_call(call,cls,receiver);
        if (res_.errors.size()!=errors || repeats!=repeated_errors_ || undrawn_.contains(cls)) note_refusal(cls);
        return code;
    }

    std::string draw_call(Node* call, Cls* cls, const std::string& receiver) {
        auto args = lst(call, "Tf_call_args");
        const auto name = call->name();
        if (name=="randomize" && args.size()==1 && args.front() && args.front()->object_type()==OT::SysFuncCall &&
            args.front()->name()=="vfe.check_only.1" && lst(args.front(),"Tf_call_args").empty()) {
            if (general_class(cls)) return prepare_random(cls,call) ? general_call(call,cls,receiver,ref1(call,"With"),{},true) : "0ULL";
            return check_state_call(call,cls,receiver);
        }
        // Changing a cyclic domain or restoring just the engine without
        // its outstanding permutation would invalidate the next draw.
        if ((name=="randomize" && (args.size()>1 || ref1(call,"With"))) ||
            name=="srandom" || name=="get_randstate" || name=="set_randstate") {
            for (auto& entry:classes_) if (class_assignable(entry.get(),cls) && has_cycles(entry.get()) && !general_class(entry.get())) {
                unsupported(call,"RAND_CYCLE_STATE: unsupported activation, inline constraint or RNG state operation");
                return "0ULL";
            }
        }
        if (cls==process_type_) {
            if (name!="get_randstate" && name!="set_randstate" && name!="srandom") {
                unsupported(call,"unsupported process method");
                return "0ULL";
            }
        } else if (!prepare_random(cls, call)) return "0ULL";
        if (name=="randomize" && general_class(cls)) {
            if (auto* block=ref1(call,"With"); block || !args.empty()) return general_call(call,cls,receiver,block,args,false);
            return receiver + "_randomize()";
        }
        if (!args.empty() && name=="randomize" && !ref1(call,"With"))
            return activation_call(call,cls,receiver);
        if (args.size()==1 && name=="randomize" && ref1(call,"With"))
            return explicit_field_call(call,cls,receiver,ref1(call,"With"),args.front());
        if (args.empty() && name == "randomize") {
            if (auto* block = ref1(call, "With")) return inline_random_call(call, cls, receiver, block);
            return receiver + "_randomize()";
        }
        // Setter tasks cannot be used to fabricate a numeric result.
        const bool task = call->object_type() == OT::MethodTaskCall || call->object_type() == OT::TaskCall;
        if (!task && (name == "srandom" || name == "set_randstate" || name == "rand_mode")) {
            unsupported(call, "random state setter used as a value");
            return "0ULL";
        }
        if (args.empty() && name == "get_randstate") return receiver + "_save_random()";
        if (args.size() == 1 && name == "set_randstate" &&
            (is_str_expr(args[0]) || (args[0]->object_type() == OT::Constant &&
             args[0]->get_field_string("VpiValue").starts_with("STRING:"))))
            return receiver + "_restore_random(" + gen_str_expr(args[0]) + ")";
        if (args.size() == 1 && (name == "srandom" || name == "rand_mode")) {
            auto seed = gen(args[0], 32, self(args[0]).s);
            if (name == "rand_mode") return receiver + "_set_all_random(((" + seed + ") & 1ULL) != 0)";
            const std::string rng_acc = (cls == process_type_ && compat()) ? "_rng_ref()" : "_rng";
            return receiver + rng_acc + ".seed(static_cast<uint32_t>(" + seed + "))";
        }
        unsupported(call, "unsupported object randomization arguments to " + name);
        return "0ULL";
    }

    // Only materialize a mode table for classes which actually use
    // constraint_mode. Each bit names a declaration in source order.
    // Cap combinations so ordinary randomization cannot blow up code size.
    std::unordered_map<Cls*,Node*> mode_users_;

    // named_mode validates the four-block bound before mode generation.
    // Unmarked legacy graphs have instance-local activation.
    static unsigned shared_rules(Cls* c) {
        unsigned result=0, bit=1;
        for (auto* block:lst(c->node,"Constraints")) {
            if (block->get_field_int("VpiAllocScheme")==3 && !block->get_field_bool("VpiAutomatic"))
                result|=bit;
            bit<<=1;
        }
        return result;
    }

    // An object's dynamic type extends the base mask at the high end.
    // Base handles therefore observe the same slots as derived methods.
    static unsigned rule_count(Cls* type) {
        unsigned n=0;
        for (auto* c=type;c;c=c->base) n+=lst(c->node,"Constraints").size();
        return n;
    }
    std::unordered_set<Cls*> family_modes_;
    std::unordered_set<Cls*> unmasked_inline_;
    bool family_mode(Cls* type, Node* site) {
        auto* root=type;
        while (root->base) root=root->base;
        if (family_modes_.contains(root)) return true;
        for (auto& entry:classes_) {
            auto* c=entry.get();
            if (!class_assignable(c,root)) continue;
            if (rule_count(c)>4 || shared_rules(c) || has_cycles(c) || c->is_interface ||
                !c->arr_fields.empty() || scalar_relation(c)!=ScalarRelation::none || needs_graph(c) ||
                uses_pins(c) || c->find_method("randomize")) return false;
            for (auto* block:lst(c->node,"Constraints")) {
                auto tags=lst(block,"Attributes");
                if (tags.size()!=1 || (tags[0]->name()!="vfe.hard_intervals.1" &&
                    tags[0]->name()!="vfe.hard_intervals.4" && tags[0]->name()!="vfe.equality_choice.1")) return false;
            }
        }
        if (!prepare_random(root,site)) return false;
        for (auto& entry:classes_)
            if (class_assignable(entry.get(),root)) family_modes_.insert(entry.get());
        return true;
    }
    bool has_choice(Cls* c) {
        for (;c;c=c->base) for (auto* block:lst(c->node,"Constraints"))
            for (auto* tag:lst(block,"Attributes")) if (tag->name()=="vfe.equality_choice.1") return true;
        return false;
    }

    std::string masked_draw(Cls* c,Node* site,Node* extra=nullptr,Cls* scope=nullptr,
                            const InlineInputs* inputs=nullptr) {
        const auto count=1u<<rule_count(c);
        std::string draw="      switch (_family_rules & "+std::to_string(count-1)+"u) {\n";
        for (unsigned mask=0;mask<count;++mask) {
            Domains d;
            d.invocation=site;
            if (!collect_domains(c,d,mask)) return {};
            if (extra && !collect_block(extra,scope,c,d,inputs)) {
                unsupported(site,"RAND_CONSTRAINT_MODE: unsupported inline restriction");
                return {};
            }
            draw+="      case "+std::to_string(mask)+": {\n"+interval_draw(c,d)+"      }\n";
        }
        return draw+"      }\n      return false;\n";
    }

    std::optional<std::string> named_mode(Node* site,Node* prefix,bool trailing,
                                          Node* argument=nullptr) {
        if (!prefix) return std::nullopt;
        Cls* owner=nullptr;
        std::string receiver,name;
        auto parts=path_elems(prefix);
        if (trailing && !parts.empty()) parts.pop_back();
        if (prefix->object_type()==OT::RefObj || parts.size()==1) {
            if (!cur_cls_ || (cur_fn_ && cur_fn_->is_static)) return std::nullopt;
            auto ref=resolve_ref(parts.size()==1 ? parts[0] : prefix);
            if (ref.arr || ref.sig) return std::nullopt;
            owner=cur_cls_;
            name=parts.size()==1 ? parts[0]->name() : prefix->name();
            receiver="this->";
        } else if (parts.size()==2 && parts[0]->object_type()==OT::RefObj &&
                   parts[1]->object_type()==OT::RefObj) {
            owner=infer_cls(parts[0]);
            if (!owner) return std::nullopt;
            receiver=checked_instance(site,gen_cls_expr(parts[0]))+"->";
            name=parts[1]->name();
        } else if (parts.size()>2 && parts.back()->object_type()==OT::RefObj) {
            auto access=resolve_cls_hier(prefix,trailing ? 2 : 1);
            if (!access.ok || !access.field_sig || access.field_sig->vkind!=3 || access.is_slice)
                return std::nullopt;
            owner=access.field_sig->cls;
            receiver=checked_instance(site,access.expr)+"->";
            name=parts.back()->name();
        } else return std::nullopt;
        if (!owner || owner->find_field(name) || owner->find_arr_field(name)) return std::nullopt;
        if (general_class(owner)) {
            if (!prepare_random(owner,site)) return std::nullopt;
            return general_mode(owner,receiver,name,argument);
        }
        if (family_modes_.contains(owner) || owner->base || has_choice(owner) ||
            std::any_of(classes_.begin(),classes_.end(),[&](const auto& item){return item->base==owner;})) {
            if (scalar_relation(owner)==ScalarRelation::none) {
                if (!family_mode(owner,site)) return std::nullopt;
                for (auto* c=owner;c;c=c->base) {
                    unsigned slot=rule_count(c->base);
                    for (auto* rule:lst(c->node,"Constraints")) {
                        const auto bit=std::to_string(1u<<slot++)+"u";
                        if (rule->name()!=name) continue;
                        if (!argument) return "static_cast<uint64_t>(("+receiver+"_family_rules & "+bit+")!=0)";
                        return receiver+"_set_family_rule("+bit+",(("+gen(argument,32,false)+") & 1ULL)!=0)";
                    }
                }
                return std::nullopt;
            }
        }
        const bool shift=scalar_relation(owner)==ScalarRelation::shift;
        if (owner->base && !shift) return std::nullopt;
        for (const auto& entry:classes_)
            if (entry.get()!=owner && class_assignable(entry.get(),owner)) return std::nullopt;
        auto blocks=lst(owner->node,"Constraints");
        if (blocks.empty() || blocks.size()>4) return std::nullopt;
        unsigned bit=0;
        for (size_t i=0;i<blocks.size();++i) {
            auto labels=lst(blocks[i],"Attributes");
            if (labels.size()!=1 || (labels[0]->name()!="vfe.hard_intervals.1" &&
                labels[0]->name()!="vfe.hard_intervals.2" && labels[0]->name()!="vfe.hard_intervals.4" &&
                labels[0]->name()!="vfe.hard_intervals.5" && labels[0]->name()!="vfe.shift_limit.1")) return std::nullopt;
            if (blocks[i]->name()==name) bit=1u<<i;
        }
        if (!bit || !prepare_random(owner,site)) return std::nullopt;
        if (!shift) mode_users_.try_emplace(owner,site);
        // Static access, like a static property, needs no live handle.
        if (shared_rules(owner)&bit) {
            auto slot=std::string(cur_cls_ ? "_g_top->" : "")+"_shared_rules_"+owner->cpp;
            const auto mask=std::to_string(bit)+"u";
            if (!argument) return "static_cast<uint64_t>(("+slot+" & "+mask+")!=0)";
            return "((("+gen(argument,32,false)+") & 1ULL) ? ("+slot+" |= "+mask+") : ("+
                    slot+" &= ~"+mask+"))";
        }
        if (!argument) return "static_cast<uint64_t>(("+receiver+"_rules() & "+
                               std::to_string(bit)+"u)!=0)";
        return receiver+"_set_rule("+std::to_string(bit)+"u, (("+gen(argument,32,false)+") & 1ULL)!=0)";
    }

    // Reuse interval normalization and independent verification for
    // every legal mask. Never take a path that drops an inline predicate.
    std::string mode_draw(Cls* c,Node* site,std::string& code) {
        const auto size=lst(c->node,"Constraints").size();
        unsigned fields=0;
        std::string reset;
        for (auto* f:c->fields) if (f->node->get_field_int("VpiRandType")!=1) {
            ++fields;
            if (f->node->get_field_int("VpiRandType")==3) reset+="        _cycle_"+f->cpp+".clear();\n";
        }
        auto it=random_domains_.find(c);
        if (it==random_domains_.end() || inline_draws_.contains(c) || graph_draws_.contains(c) ||
            !it->second.arrays.empty() || !it->second.wide.empty() ||
            (!reset.empty() && (size!=1 || fields!=1)) ||
            std::any_of(c->fields.begin(),c->fields.end(),[](auto* f){ return f->vkind==3; })) {
            unsupported(site,"RAND_CONSTRAINT_MODE: requires independent scalar draws without activation lists");
            return {};
        }
        const auto count=1u<<size;
        const unsigned shared=shared_rules(c);
        if (shared && !reset.empty()) {
            unsupported(site,"RAND_CONSTRAINT_MODE: shared activation needs cross-object randc invalidation");
            return {};
        }
        const std::string storage="_g_top->_shared_rules_"+c->cpp;
        code+="    unsigned _active_rules = "+std::to_string((count-1)^shared)+"u;\n"
              "    unsigned _rules() const { return _active_rules"+(shared ? " | "+storage : "")+"; }\n"
              "    void _set_rule(unsigned bit, bool enabled) {\n";
        code+="      if (((_active_rules & bit)!=0)!=enabled) {\n"
              "        _active_rules ^= bit;\n"+reset+"      }\n    }\n";
        std::string draw="      switch (_rules()) {\n";
        for (unsigned mask=0;mask<count;++mask) {
            Domains d;
            d.invocation=site;
            if (!collect_domains(c,d,mask)) return {};
            draw+="      case "+std::to_string(mask)+": {\n"+interval_draw(c,d)+"      }\n";
        }
        return draw+"      }\n      return false;\n";
    }

    // Emit only for referenced class families. One generator belongs to
    // the root subobject, including when accessed through a base handle.
    std::string random_members(Cls* c) {
        const size_t errors=res_.errors.size(), repeats=repeated_errors_;
        auto code=draw_members(c);
        if (res_.errors.size()!=errors || repeats!=repeated_errors_) note_refusal(c);
        return code;
    }

    std::string draw_members(Cls* c) {
        auto state=state_checks_.contains(c) ? state_checks_.at(c) : std::string{};
        if (!random_classes_.contains(c)) {
            // A child may only be reached from joint draws. Its per-field
            // activity flags are still sampled by the parent.
            std::string flags;
            if (graph_children_.contains(c))
                for (auto* f:c->fields) if (f->node->get_field_int("VpiRandType")==2)
                    flags+="    bool _rand_enabled_"+f->cpp+" = true;\n";
            return state+flags;
        }
        std::string code;
        // Save and restore use the standard engine stream format within
        // one toolchain. Parse into a temporary before replacing live state.
        // Object construction advances the owning process. A process
        // itself must draw from the model seed source to avoid recursion.
        if (!c->base && process_type_ && c!=process_type_)
            code="    std::mt19937_64 _rng{vsim_rt::sv_rand()};";
        else if (!c->base) code="    std::mt19937_64 _rng{_g_top->_object_seeds()};";
        const std::string rng_acc = (c == process_type_ && compat()) ? "_rng_ref()" : "_rng";
        if (!c->base) code +=
            "    std::string _save_random() const {\n"
            "      std::ostringstream out;\n"
            "      out.imbue(std::locale::classic());\n"
            "      out << " + rng_acc + ";\n"
            "      return out.str();\n"
            "    }\n"
            "    void _restore_random(const std::string& state) {\n"
            "      std::istringstream in(state);\n"
            "      in.imbue(std::locale::classic());\n"
            "      std::mt19937_64 next;\n"
            // MSVC's engine extraction throws on malformed text instead of
            // setting failbit, which would end the simulation without a message.
            "      bool parsed = false;\n"
            "      try { parsed = static_cast<bool>(in >> next); } catch (const std::invalid_argument&) {}\n"
            "      if (!parsed || in.peek() != std::char_traits<char>::eof()) {\n"
            "        vsim_log::message(vsim_log::Level::error, \"VSIM_INVALID_RANDOM_STATE\\n\");\n"
            "        _g_top->_record_task(true, true);\n"
            "      }\n"
            "      " + rng_acc + " = next;\n"
            "    }\n"
            "    virtual int _randomize() {\n"
            "      _pre_tree();\n"
            "      if (!_draw_fields()) return 0;\n"
            "      _post_tree();\n"
            "      return 1;\n"
            "    }\n";
        // Visit the actual object once, even through a base reference.
        // Complete all pre hooks before solving. Post hooks run only after
        // the whole chain commits, with children visible to their parents.
        std::string visit,enter,leave;
        for (auto* scope=c; scope; scope=scope->base)
            for (auto* f:scope->fields) if (independent_edges_.contains(f)) {
                visit="      if (_rand_enabled_"+f->cpp+" && "+f->cpp+") "+f->cpp+"->";
                if (family_edges_.contains(f)) {
                    // Static types can repeat in a finite list. Check
                    // identity before recursive traversal, without
                    // imposing allocation or state on ordinary edges.
                    code+="    bool _visiting=false;\n";
                    enter="      if (_visiting) {\n"
                          "        vsim_log::message(vsim_log::Level::error, \"VSIM_UNSUPPORTED RAND_CHILD_CYCLE "+cstr(f->node->file)+":"+std::to_string(f->node->line_no)+" "+f->cpp+"\\n\");\n"
                          "        _g_top->_record_task(true,true);\n      }\n      _visiting=true;\n";
                    leave="      _visiting=false;\n";
                }
            }
        if (!general_rules_.contains(c) || undrawn_.contains(c)) {
            code += "    virtual void _pre_tree() {\n"+enter+"      m_pre_randomize();\n";
            if (!visit.empty()) code += visit+"_pre_tree();\n";
            code += leave+"    }\n    virtual void _post_tree() {\n";
            if (!visit.empty()) code += visit+"_post_tree();\n";
            code += "      m_post_randomize();\n    }\n";
        }
        if (auto it = inline_draws_.find(c); it != inline_draws_.end()) code += it->second;
        std::string draw, mode;
        if (c->base) {
            draw = "      " + c->base->cpp + "::_draw_fields();\n";
            mode = "      " + c->base->cpp + "::_set_all_random(on);\n";
        }
        if (general_rules_.contains(c) && !undrawn_.contains(c)) {
            code += general_members(c, mode);
            return state + code + "    virtual bool _draw_fields() {\n" + general_draw() + "    }\n" +
                   "    virtual void _set_all_random(bool on) {\n" + mode + "    }\n";
        }
        if (undrawn_.contains(c)) {
            const auto flag = [&](Node* field, const std::string& name) {
                if (const auto kind = field ? field->get_field_int("VpiRandType") : 0; kind != 2 && kind != 3) return;
                code += "    bool _rand_enabled_" + name + " = true;\n";
                mode += "      _rand_enabled_" + name + " = on;\n";
            };
            for (auto* f : c->fields) if (!f->static_prop) flag(f->node, f->cpp);
            for (auto* v : lst(c->node, "Variables"))
                if (auto* a = v->object_type() == OT::ArrayVar ? c->find_arr_field(v->name()) : nullptr;
                    a && !a->static_prop) flag(v, a->cpp);
            return state + code + "    virtual bool _draw_fields() {\n" + undrawn_stop(c) + "    }\n" +
                   "    virtual void _set_all_random(bool on) {\n" + mode + "    }\n";
        }
        for (auto* f : c->fields) {
            const bool cyclic=f->node->get_field_int("VpiRandType")==3;
            if (!cyclic && f->node->get_field_int("VpiRandType") != 2) continue;
            const auto enabled = "_rand_enabled_" + f->cpp;
            // Inside generated methods, unqualified names must alias the
            // very same model slots that qualified external reads use.
            if (f->static_prop) {
                code+="    "+stype(f->w)+"& "+f->cpp+" = _g_top->"+f->cpp+";\n"
                      "    bool& "+enabled+" = _g_top->"+enabled+";\n";
            } else code += "    bool " + enabled + " = true;\n";
            if (cyclic) code+="    std::vector<int64_t> _cycle_"+f->cpp+";\n"
                             "    int64_t _cycle_floor_"+f->cpp+"=-1;\n";
            mode += "      " + enabled + " = on;\n";
            if (f->vkind==3) continue; // handled by interval_draw after verification
            if (f->vkind==1) {
                // Sample binary64 encodings uniformly, excluding NaNs and
                // infinities. This is not uniform over numerical intervals.
                draw+="      if ("+enabled+") {\n"
                      "        uint64_t bits;\n"
                      "        do { bits=_rng(); } while ((bits & 0x7ff0000000000000ULL)==0x7ff0000000000000ULL);\n"
                      "        "+f->cpp+"=bits;\n      }\n";
                continue;
            }
            draw += "      if (" + enabled + ") " + f->cpp + " = static_cast<" + stype(f->w) +
                    ">(_rng() & " + lit(maskv(f->w)) + ");\n";
        }
        for (auto* a : c->arr_fields) {
            auto it = random_domains_.find(c);
            if (!graph_sequences_.contains(a) && (it == random_domains_.end() ||
                (a!=it->second.handles && std::find(it->second.peer_handles.begin(),it->second.peer_handles.end(),a)==it->second.peer_handles.end() && !it->second.arrays.contains(a) && !it->second.wide.contains(a)))) continue;
            code += "    bool _rand_enabled_" + a->cpp + " = true;\n";
            mode += "      _rand_enabled_" + a->cpp + " = on;\n";
        }
        if (auto it=shifts_.find(c);it!=shifts_.end()) code+=shift_members(it->second);
        if (family_modes_.contains(c)) {
            if (unmasked_inline_.contains(c))
                unsupported(c->node,"RAND_CONSTRAINT_MODE: unmasked inline selection");
            if (!c->base) code+=
                "    unsigned _family_rules=15u;\n"
                "    unsigned _rules() const { return _family_rules; }\n"
                "    void _set_rule(unsigned bit,bool enabled) { _set_family_rule(bit,enabled); }\n"
                "    void _set_family_rule(unsigned bits,bool enabled) {\n"
                "      if (enabled) _family_rules|=bits; else _family_rules&=~bits;\n"
                "    }\n";
            draw=masked_draw(c,c->node);
        } else if (auto site=mode_users_.find(c);site!=mode_users_.end())
            draw=mode_draw(c,site->second,code);
        else if (auto bits=scalar_draws_.find(c);bits!=scalar_draws_.end())
            draw=bits->second;
        else if (auto graph=graph_draws_.find(c);graph!=graph_draws_.end())
            draw=graph->second;
        else if (auto it = random_domains_.find(c); it != random_domains_.end())
            draw = interval_draw(c, it->second);
        else
            draw += "      return true;\n";
        return state+code + "    virtual bool _draw_fields() {\n" + draw + "    }\n" +
               "    virtual void _set_all_random(bool on) {\n" + mode + "    }\n";
    }
