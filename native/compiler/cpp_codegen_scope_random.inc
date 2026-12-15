// Included in Gen. Scope randomization has no receiver hooks or object
// constraints. It uses the same interval algebra but the scope RNG stream.
    static bool plain_sequence(const Arr* a) {
        return a && (a->akind==1 || a->akind==2) && a->axes.empty() &&
               !a->elem_cls && !a->elem_is_str && !a->elem_is_real && a->ew && a->ew<=32;
    }

    // Ordinary inside uses a read-only scan, independent of the sampler's
    // candidate list. Evaluate the left operand once, even for an empty set.
    std::string sequence_membership(Node* op, Node* lhs, Node* rhs) {
        auto* seq=resolve_arr_expr(rhs);
        if (!lhs || !plain_sequence(seq) || opts_.four_state || lst(op,"Operands").size()!=2 ||
            resolve_arr_expr(lhs) || self(lhs).w!=seq->ew || is_real_expr(lhs) || is_str_expr(lhs)) {
            unsupported(op,"INSIDE_SEQUENCE: expected equal-width integral scalar and sequence");
            return "0ULL";
        }
        if (cur_rw_) cur_rw_->reads.insert(seq->id);
        const auto mask=lit(maskv(seq->ew));
        return "[&]() -> uint64_t { const uint64_t _key = ("+gen(lhs,seq->ew,false)+") & "+mask+
               "; for (auto _item : "+arr_expr_cpp(rhs)+") if ((static_cast<uint64_t>(_item) & "+mask+
               ") == _key) return 1ULL; return 0ULL; }()";
    }

    // Validate every selector and bound before emitting any storage change.
    // An empty scalar domain fails. A foreach over zero elements is vacuous.
    std::string scope_random_call(Node* call) {
        auto reject=[&](const std::string& reason) {
            unsupported(call,"RAND_SCOPE: "+reason);
            return std::string("0ULL");
        };
        if (!compat() || opts_.four_state || opts_.threads!=1)
            return reject("requires single-thread two-state compatibility mode");
        auto* prefix=ref1(call,"Prefix");
        auto* decl=prefix ? ref1(prefix,"Actual_group") : nullptr;
        if (!decl || prefix->object_type()!=OT::RefObj || prefix->name()!=decl->name() ||
            !lst(call,"Tf_call_args").empty()) return reject("unbound target");
        const auto target=resolve_ref(prefix);
        auto* s=target.sig;
        auto* a=target.arr;
        if (s) {
            if (a || s->node!=decl || s->vkind || s->is_net || s->forced || s->dir || !s->w || s->w>32)
                return reject("expected writable integral variable");
        } else if (!plain_sequence(a) || a->nba || a->bounded_queue || !arr_by_node_.contains(decl) ||
                   arr_by_node_.at(decl)!=a) return reject("expected unbounded integral queue or dynamic array");
        const auto width=s ? s->w : a->ew;
        const bool sign=s ? s->sgn : a->esgn;
        auto domain=integral_domain(width,sign);
        Domains checks;
        std::string source;
        if (s && decl->object_type()==OT::EnumVar) {
            auto* type=enum_type(s);
            if (!type) return reject("missing enum type");
            RandSet labels;
            std::set<int64_t> seen;
            for (auto* label : lst(type,"Enum_consts")) {
                auto value=enum_number(label,s);
                if (!value || !seen.insert(*value).second) return reject("invalid enum value");
                labels.emplace_back(*value,*value);
            }
            if (labels.empty()) return reject("empty enum");
            domain.memberships.push_back(std::move(labels));
        }
        auto* block=ref1(call,"With");
        if (block && (block->object_type()!=OT::Constraint || !block->get_field_bool("VpiIsConstraintEnabled")))
            return reject("invalid constraint block");
        if (block) for (auto* op : lst(block,"Constraint_items")) {
            auto args=lst(op,"Operands");
            if (op->object_type()!=OT::Operation || args.size()<2) return reject("invalid predicate");
            auto* selector=args[0];
            if (a) {
                auto parts=lst(selector,"Tf_call_args");
                if (selector->object_type()!=OT::SysFuncCall || selector->name()!="vfe.array.each" ||
                    parts.size()!=1) return reject("expected foreach element");
                selector=parts.front();
            }
            if (selector->object_type()!=OT::RefObj || ref1(selector,"Actual_group")!=decl)
                return reject("predicate does not bind target");
            const auto code=op->get_field_int("VpiOpType");
            if (code!=V::VpiInsideOp) {
                if (args.size()!=2 || !sized_comparison(args[1],code,width,"_candidate",domain,checks))
                    return reject("invalid typed comparison");
            } else if (args.size()==2 && args[1]->object_type()==OT::RefObj) {
                auto* values=resolve_arr_expr(args[1]);
                if (a || !source.empty() || !plain_sequence(values) || values->ew!=width ||
                    !arr_by_node_.contains(ref1(args[1],"Actual_group")) ||
                    arr_by_node_.at(ref1(args[1],"Actual_group"))!=values)
                    return reject("expected one equal-width sequence as a set");
                source=arr_expr_cpp(args[1]);
                if (cur_rw_) cur_rw_->reads.insert(values->id);
            } else {
                RandSet ranges;
                for (size_t i=1; i<args.size(); ++i) {
                    if (args[i]->object_type()!=OT::Range) return reject("expected literal range");
                    auto lo=interval_bound(ref1(args[i],"Left_expr"));
                    auto hi=interval_bound(ref1(args[i],"Right_expr"));
                    if (!lo || !hi || *hi<*lo) return reject("invalid range");
                    ranges.emplace_back(*lo,*hi);
                }
                domain.memberships.push_back(std::move(ranges));
            }
        }
        auto allowed=allowed_intervals(domain);
        if (allowed.empty()) {
            if (!a) return "0ULL";
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            return "static_cast<uint64_t>("+acc_arr(a)+".empty())";
        }
        any_container_=true;
        const auto mask=lit(maskv(width));
        std::string body="[&]() -> uint64_t { auto& _rng=vsim_rt::sv_rng();\n";
        if (a) {
            // Keep cardinality and replace the entire sequence only after
            // every independently generated element satisfies its predicates.
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            note_write(a->id);
            body+="      auto _pending = "+acc_arr(a)+"; for (auto& _slot : _pending) {\n";
        }
        if (!source.empty()) {
            // Repeated entries in an inside set carry no additional mass.
            const auto bits="(static_cast<uint64_t>(_item) & "+mask+")";
            const auto value=sign ? "vsim_sext("+bits+", "+std::to_string(width)+")" :
                                    "static_cast<int64_t>("+bits+")";
            body+="      std::vector<int64_t> _set; for (auto _item : "+source+") {\n"
                  "        const int64_t _v="+value+"; if ("+contains_value(allowed,"_v")+") _set.push_back(_v); }\n"
                  "      if (_set.empty()) return 0ULL; vsim_seq_unique(_set);\n"
                  "      const int64_t _candidate=_set[std::uniform_int_distribution<size_t>(0,_set.size()-1)(_rng)];\n"
                  "      bool _found=false; for (auto _item : "+source+") if ("+value+"==_candidate) { _found=true; break; }\n"
                  "      if (!_found) return 0ULL;\n";
        } else body+="      const int64_t _candidate="+sequence_draw(allowed)+";\n";
        body+=predicates(domain,"_candidate")+checks.literal_checks;
        const auto value="(static_cast<uint64_t>(_candidate) & "+mask+")";
        if (a) body+="      _slot="+value+"; } "+acc_arr(a)+"=std::move(_pending);\n";
        else emit_store(parse_lv(prefix),value,false,false,body,3);
        return body+"      return 1ULL; }()";
    }
