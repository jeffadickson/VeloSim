// Included in Gen. Scope randomization has no receiver hooks or object
// constraints. It uses the same interval algebra but the scope RNG stream.
    static bool is_scope_draw(Node* n) {
        return n && (n->name()=="vfe.std.randomize.1" || n->name()=="vfe.std.randomize.2" ||
                     n->name()=="vfe.object.selection.1");
    }

    // Membership scans accept fixed storage too. A whole-array draw has
    // different lifetime requirements and still uses plain_sequence.
    static bool membership_source(const Arr* a) {
        return plain_sequence(a) || (a && a->akind==0 && a->axes.empty() &&
            !a->elem_cls && !a->elem_is_str && !a->elem_is_real && a->ew && a->ew<=32);
    }

    bool bound_draw_path(Node* path) {
        if (!path) return false;
        auto* root=path;
        if (path->object_type()==OT::HierPath) {
            auto parts=lst(path,"Path_elems");
            if (parts.size()<2) return false;
            for (auto* p:parts) if (!p || p->object_type()!=OT::RefObj || p->name().empty()) return false;
            root=parts.front();
        }
        auto* decl=ref1(root,"Actual_group");
        if (!decl || root->object_type()!=OT::RefObj || root->name()!=decl->name()) return false;
        auto ref=resolve_ref(root);
        return (ref.sig && ref.sig->node==decl) ||
            (ref.arr && arr_by_node_.contains(decl) && arr_by_node_.at(decl)==ref.arr);
    }

    static bool plain_sequence(const Arr* a) {
        return a && (a->akind==1 || a->akind==2) && a->axes.empty() &&
               !a->elem_cls && !a->elem_is_str && !a->elem_is_real && a->ew && a->ew<=32;
    }

    // Ordinary inside uses a read-only scan, independent of the sampler's
    // candidate list. Evaluate the left operand once, even for an empty set.
    std::string sequence_membership(Node* op, Node* lhs, Node* rhs) {
        auto* seq=resolve_arr_expr(rhs);
        if (!lhs || !membership_source(seq) || opts_.four_state || lst(op,"Operands").size()!=2 ||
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

    // An explicit handle argument can designate a subobject whose fields
    // are all state variables. In this restricted case solving consists of
    // checking the existing value. Require complete metadata, a closed
    // family, and no user callbacks before treating the call as read-only.
    bool state_only_class(Cls* type) {
        if (!type || type->is_interface || type->base || type->find_method("randomize") ||
            type->find_method("pre_randomize") || type->find_method("post_randomize") ||
            !lst(type->node,"Constraints").empty()) return false;
        for (const auto& c:classes_)
            if (c.get()!=type && class_assignable(c.get(),type)) return false;
        for (auto* v:lst(type->node,"Variables"))
            if (v->get_field_int("VpiRandType")!=1) return false;
        for (auto* attr:lst(type->node,"Attributes"))
            if (attr->name()=="vfe.random_fields" && attr->get_field_string("VpiValue")=="1") return true;
        return false;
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
        const bool frozen=call->name()=="vfe.object.selection.1";
        const bool selected=frozen || call->name()=="vfe.std.randomize.2";
        auto indices=lst(call,"Tf_call_args");
        if (!bound_draw_path(prefix) || (!selected && (!indices.empty() || prefix->object_type()!=OT::RefObj)))
            return reject("unbound target");
        const bool member=prefix->object_type()==OT::HierPath;
        auto field=member ? resolve_cls_hier(prefix) : ClsAccess{};
        auto target=member ? Ref{} : resolve_ref(prefix);
        auto* s=member ? field.field_sig : target.sig;
        auto* a=member ? field.field_arr : target.arr;
        if (member && (!field.ok || field.expr.empty())) return reject("unresolved target member");
        auto* decl=s ? s->node : ref1(prefix,"Actual_group");
        const bool element=!indices.empty();
        if (frozen) {
            auto parts=lst(prefix,"Path_elems");
            auto* owner=parts.size()==3 ? infer_cls(parts[0]) : nullptr;
            auto* handle=owner ? owner->find_field(parts[1]->name()) : nullptr;
            if (!element || !a || a->static_prop || !state_only_class(owner) ||
                !handle || handle->static_prop || !state_only_class(handle->cls) ||
                handle->cls->find_arr_field(parts[2]->name())!=a)
                return reject("selected object requires a state-only class and subobject");
            for (auto* ix:indices) if (!ix || ix->object_type()!=OT::Constant)
                return reject("object selection requires constant indices");
        }
        if (s) {
            if (a || element || !decl || decl->get_field_bool("VpiConstantVariable") ||
                s->vkind || s->is_net || s->forced || s->dir || !s->w || s->w>32)
                return reject("expected writable integral variable");
        } else if (!a || a->constant_storage || a->nba || a->bounded_queue ||
                   (!element && (!plain_sequence(a) || selected)) ||
                   (element && (a->akind==3 || a->elem_cls || a->elem_is_str || a->elem_is_real ||
                                !a->ew || a->ew>32 || indices.size()!=(a->fixed_axes.empty()?std::max<size_t>(1,a->axes.size()):a->fixed_axes.size()))))
            return reject("expected writable integral sequence with matching index rank");
        const auto width=field.is_slice ? field.slice_w : s ? s->w : a->ew;
        const bool sign=field.is_slice ? field.slice_sgn : s ? s->sgn : a->esgn;
        if (!width || width>32) return reject("unsupported selected width");
        // Bind storage before drawing. Test signed offsets by unsigned
        // subtraction so a negative or overflowing index cannot wrap in range.
        std::string prepare;
        if (element) {
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            if (!frozen) note_write(a->id);
            prepare="      auto& _base="+arr_expr_cpp(prefix)+";\n";
            std::string base="_base";
            if (!a->fixed_axes.empty()) {
                for (auto* ix:indices)
                    if (!ix || (ix->object_type()!=OT::RefObj && ix->object_type()!=OT::Constant))
                        return reject("expected pure fixed array index");
                prepare+="      const auto _flat="+fixed_offset(a,indices,call)+"; if (_flat<0) return 0ULL;\n";
                base+="[_flat]";
            } else for (size_t i=0;i<indices.size();++i) {
                auto* ix=indices[i];
                if (!ix || (ix->object_type()!=OT::RefObj && ix->object_type()!=OT::Constant) ||
                    self(ix).w>64 || is_real_expr(ix) || is_str_expr(ix) || resolve_arr_expr(ix))
                    return reject("expected integral index");
                auto index=as_i64(ix);
                if (i && a->axes[i].kind==V::VpiStaticArray) {
                    const auto first=lit(static_cast<uint64_t>(a->axes[i].first));
                    index=a->axes[i].descending ? first+"-uint64_t("+index+")" : "uint64_t("+index+")-"+first;
                } else if (!i && a->akind==0) index="uint64_t("+index+")-"+lit(static_cast<uint64_t>(a->lo));
                auto pos="_pos"+std::to_string(i);
                prepare+="      const uint64_t "+pos+"=uint64_t("+index+"); if ("+pos+">="+base+".size()) return 0ULL;\n";
                base+="["+pos+"]";
            }
            prepare+="      auto& _destination="+base+";\n";
        } else if (member) {
            note_write(s->id);
            prepare="      auto& _destination="+field.expr+";\n";
        }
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
        if (selected && (!block || lst(block,"Constraint_items").size()!=1))
            return reject("expected one selected membership predicate");
        if (block && (block->object_type()!=OT::Constraint || !block->get_field_bool("VpiIsConstraintEnabled")))
            return reject("invalid constraint block");
        if (block) for (auto* op : lst(block,"Constraint_items")) {
            auto args=lst(op,"Operands");
            if (op->object_type()!=OT::Operation || args.size()<2) return reject("invalid predicate");
            auto* selector=args[0];
            if (selected && (selector!=prefix || args.size()!=2 || op->get_field_int("VpiOpType")!=V::VpiInsideOp))
                return reject("predicate does not share the selected target");
            if (a && !element) {
                auto parts=lst(selector,"Tf_call_args");
                if (selector->object_type()!=OT::SysFuncCall || selector->name()!="vfe.array.each" ||
                    parts.size()!=1) return reject("expected foreach element");
                selector=parts.front();
            }
            if (!selected && (selector->object_type()!=OT::RefObj || ref1(selector,"Actual_group")!=decl))
                return reject("predicate does not bind target");
            const auto code=op->get_field_int("VpiOpType");
            if (code!=V::VpiInsideOp) {
                if (args.size()!=2 || !sized_comparison(args[1],code,width,"_candidate",domain,checks))
                    return reject("invalid typed comparison");
            } else if (args.size()==2 && (args[1]->object_type()==OT::RefObj || args[1]->object_type()==OT::HierPath)) {
                auto* values=resolve_arr_expr(args[1]);
                if ((a && !element) || !source.empty() || !membership_source(values) || values->ew!=width ||
                    !bound_draw_path(args[1]))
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
            if (!a || element) return "0ULL";
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            return "static_cast<uint64_t>("+acc_arr(a)+".empty())";
        }
        if (frozen) {
            if (!source.empty()) return reject("object selection requires literal membership");
            const auto bits="(uint64_t(_destination)&"+lit(maskv(width))+")";
            const auto value=sign ? "vsim_sext("+bits+","+std::to_string(width)+")" : "int64_t("+bits+")";
            return "[&]() -> uint64_t {\n"+prepare+"      const int64_t _existing="+value+
                "; return uint64_t("+contains_value(allowed,"_existing")+"); }()";
        }
        any_container_=true;
        const auto mask=lit(maskv(width));
        std::string body="[&]() -> uint64_t { auto& _rng=vsim_rt::sv_rng();\n";
        body+=prepare;
        if (a && !element) {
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
        if (field.is_slice) {
            const auto region=lit(maskv(width)<<field.slice_lo);
            body+="      _destination=(_destination & ~"+region+") | ("+value+" << "+std::to_string(field.slice_lo)+");\n";
        } else if (element || member) body+="      _destination="+value+";\n";
        else if (a) body+="      _slot="+value+"; } "+acc_arr(a)+"=std::move(_pending);\n";
        else emit_store(parse_lv(prefix),value,false,false,body,3);
        return body+"      return 1ULL; }()";
    }
