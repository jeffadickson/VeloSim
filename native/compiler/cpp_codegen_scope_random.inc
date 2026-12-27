// Included in Gen. Scope randomization has no receiver hooks or object
// constraints. It uses the same interval algebra but the scope RNG stream.
#include "cpp_codegen_fixed_scope.inc"
    static bool is_scope_draw(Node* n) {
        return n && (n->name()=="vfe.std.empty.1" || n->name()=="vfe.std.general.1" || n->name()=="vfe.std.fixed.1" || n->name()=="vfe.std.free.1" || n->name()=="vfe.std.joint.2" ||
                     n->name()=="vfe.std.guarded.1" || n->name()=="vfe.std.joint.1" || n->name()=="vfe.std.randomize.1" || n->name()=="vfe.std.randomize.2" ||
                     n->name()=="vfe.object.selection.1");
    }

    // Membership scans accept fixed storage too. A whole-array draw has
    // different lifetime requirements and still uses plain_sequence.
    static bool membership_source(const Arr* a) {
        return plain_sequence(a) || (a && a->akind==0 && a->axes.empty() &&
            !a->elem_cls && !a->elem_is_str && !a->elem_is_real && a->ew && a->ew<=32);
    }

    static bool scanned_sequence(const Arr* a) {
        return a && (membership_source(a) || (a->elem_is_str && a->axes.empty() && (a->akind == 1 || a->akind == 2)));
    }

    // A list inside a structure, such as s.list or s.table[1].
    std::optional<MixedRecAccess> record_list(Node* n) {
        if (auto member = record_array_member(n)) return member;
        if (n && n->object_type() == OT::HierPath && !resolve_arr_expr(n))
            if (auto member = resolve_mixed_rec_access(n); member.ok && member.seq_akind != 0) return member;
        return {};
    }

    // Whether an operand is an array, so that a comparison with it asks for membership.
    bool array_operand(Node* n) {
        std::vector<Node*> indices;
        return n && (resolve_arr_expr(n) || resolve_fixed_subarray(n) || row_slice(n) || queue_slice(n) || nested_rows(n, indices) || record_list(n));
    }

    // An array or a row in the set of an inside expression, and the C++ value whose elements are compared.
    std::pair<Arr*, std::string> member_values(Node* item) {
        if (const auto row = row_copy(item)) return {row->shape, row->value};
        if (Arr* const queue = queue_slice(item)) {
            if (cur_rw_) cur_rw_->reads.insert(queue->id);
            return {queue, read_slice(item, queue)};
        }
        // The elements of all rows, and those of an array inside a structure.
        const auto leaves = [&](Arr shape, const std::string& source) -> std::pair<Arr*, std::string> {
            shape.axes.clear();
            shape.fixed_axes.clear();
            shape.fixed_bounds.clear();
            shape.row = nullptr;
            shape.akind = 2;
            const std::string type = arr_elem_cpp_type(&shape);
            return {row_shapes_.emplace_back(std::make_unique<Arr>(std::move(shape))).get(),
                    "[&]{ std::vector<" + type + "> _all; const auto _add = [&](const auto& _more, const auto& _part) -> void { if constexpr (std::is_convertible_v<decltype(_part), " +
                    type + ">) _all.push_back(_part); else for (const auto& _next : _part) _more(_more, _next); }; _add(_add, " + source + "); return _all; }()"};
        };
        std::vector<Node*> indices;
        if (Arr* rows = nested_rows(item, indices); rows && !rows->elem_cls && !rows->elem_mixed_rec && !rows->elem_is_event && rows->elem_vif_def.empty()) {
            if (cur_rw_) cur_rw_->reads.insert(rows->id);
            std::string source = indices.empty() ? arr_expr_cpp(item) : acc_arr(rows);
            for (size_t k = 0; k < indices.size(); ++k) source = "vsim_at(" + source + ", " + axis_offset_at(rows, k, indices[k]) + ")";
            return leaves(*rows, source);
        }
        if (const auto member = record_list(item)) {
            const MixedRecMember& field = member->seq_mf;
            if (field.cls || field.nested_rec || std::ranges::find(field.row_kinds, 3) != field.row_kinds.end()) {
                unsupported(item, "INSIDE_SEQUENCE: expected an array of numbers or strings");
                return {};
            }
            if (member->root_sig && !member->root_sig->local && cur_rw_) cur_rw_->reads.insert(member->root_sig->id);
            Arr shape;
            shape.elem_is_str = field.is_str;
            shape.elem_is_real = field.is_real;
            shape.elem_is_shortreal = field.is_shortreal;
            shape.ew = field.w;
            shape.esgn = field.sgn;
            return leaves(std::move(shape), member->expr);
        }
        Arr* const a = resolve_arr_expr(item);
        if (!a) return {};
        if (a->row && a->akind < 3) {
            const Arr* leaf = a->row;
            while (leaf->row && leaf->akind < 3) leaf = leaf->row;
            if (leaf->akind < 3 && leaf->axes.empty() && !leaf->elem_cls && !leaf->elem_mixed_rec && !leaf->elem_is_event && leaf->elem_vif_def.empty()) {
                if (cur_rw_) cur_rw_->reads.insert(a->id);
                return leaves(*leaf, arr_expr_cpp(item));
            }
        }
        if (a->akind > 2 || !a->axes.empty() || a->row || a->elem_cls || a->elem_mixed_rec || !a->elem_vif_def.empty()) {
            unsupported(item, "INSIDE_SEQUENCE: expected an array of numbers or strings");
            return {};
        }
        if (cur_rw_) cur_rw_->reads.insert(a->id);
        return {a, arr_expr_cpp(item)};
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
        const bool text=seq && seq->elem_is_str && seq->axes.empty() &&
            (seq->akind==1 || seq->akind==2);
        // A quoted literal is a string in this context, but retains
        // packed-bit semantics against an integral sequence.
        const bool literal=text && lhs && lhs->object_type()==OT::Constant &&
            lhs->get_field_string("VpiValue").starts_with("STRING:");
        if (!lhs || (!text && !membership_source(seq)) || opts_.four_state || lst(op,"Operands").size()!=2 ||
            resolve_arr_expr(lhs) || is_real_expr(lhs) || text!=(literal || is_str_expr(lhs))) {
            unsupported(op,"INSIDE_SEQUENCE: expected compatible integral or string operands");
            return "0ULL";
        }
        if (cur_rw_) cur_rw_->reads.insert(seq->id);
        const auto source=arr_expr_cpp(rhs);
        if (text) {
            return "[&]() -> uint64_t { const std::string _key = "+gen_str_expr(lhs)+
                   "; for (const auto& _item : "+source+") if (_item == _key) return 1ULL; return 0ULL; }()";
        }
        // Compare in a common domain. Narrowing a 32-bit subject to a
        // single-bit element here would falsely match 3 against {0,1}.
        const auto needle=self(lhs);
        if (!needle.w || needle.w>64) {
            unsupported(op,"INSIDE_SEQUENCE: subject exceeds 64 bits");
            return "0ULL";
        }
        const auto width=std::max(needle.w,seq->ew);
        const bool sign=needle.s && seq->esgn;
        const auto mask=lit(maskv(width));
        const auto item=fit(and_mask("static_cast<uint64_t>(_item)",seq->ew),seq->ew,sign,width);
        return "[&]() -> uint64_t { const uint64_t _key = ("+gen(lhs,width,sign)+") & "+mask+
               "; for (const auto& _item : "+source+") if (("+item+" & "+mask+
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

    // A read-only guard implies a scalar conjunction. The inactive arm
    // draws from the whole type domain. Dynamic limits are evaluated only
    // on the active arm and never by rejection sampling.
    std::string guarded_draw_call(Node* call) {
        auto reject=[&](const std::string& why) {
            unsupported(call,"RAND_GUARD: "+why);
            return std::string("0ULL");
        };
        auto* prefix=ref1(call,"Prefix");
        auto* block=ref1(call,"With");
        auto args=lst(call,"Tf_call_args");
        if (!compat() || opts_.four_state || opts_.threads!=1 ||
            !bound_draw_path(prefix) || prefix->object_type()!=OT::RefObj ||
            args.size()!=1 || !args.front() || !block || block->object_type()!=OT::Constraint ||
            !block->get_field_bool("VpiIsConstraintEnabled") || lst(block,"Constraint_items").empty())
            return reject("expected one enabled conditional block in single-thread two-state compatibility");
        auto integral=[](Sig* s) {
            return s && s->node && s->w==32 && s->sgn && !s->vkind && !s->is_net &&
                (s->node->object_type()==OT::IntVar || s->node->object_type()==OT::IntegerVar);
        };
        auto* dst=resolve_ref(prefix).sig;
        if (!integral(dst) || dst->forced || dst->nba || dst->dir || dst->node->get_field_bool("VpiConstantVariable"))
            return reject("expected mutable signed int");
        // A static property belongs to its declaring class even when the
        // path begins with a queue selection. Only accept pure subscripts.
        auto input=[&](Node* n)->std::string {
            if (!n) return {};
            if (auto c=interval_bound(n)) return std::to_string(*c)+"LL";
            Sig* s=nullptr;
            if (n->object_type()==OT::RefObj && bound_draw_path(n)) s=resolve_ref(n).sig;
            if (n->object_type()==OT::HierPath) {
                auto path=lst(n,"Path_elems");
                if (path.size()<2) return {};
                for (size_t i=0;i<path.size();++i) {
                    auto* part=path[i];
                    if (!part) return {};
                    if (part->object_type()==OT::RefObj) continue;
                    if (i || part->object_type()!=OT::BitSelect || !bound_draw_path(ref1(part,"Actual_group"))) return {};
                    auto* index=ref1(part,"VpiIndex");
                    if (!index || (index->object_type()!=OT::RefObj && index->object_type()!=OT::Constant)) return {};
                }
                auto field=resolve_cls_hier(n);
                if (!field.ok || field.is_slice || !field.field_sig || !field.field_sig->static_prop) return {};
                s=field.field_sig;
            }
            if (!integral(s) || s==dst) return {};
            return "vsim_sext("+rd(s)+",32)";
        };
        auto relation=[](int op)->std::string {
            switch (op) {
                case V::VpiLtOp:return "<";
                case V::VpiLeOp:return "<=";
                case V::VpiGtOp:return ">";
                case V::VpiGeOp:return ">=";
                case V::VpiEqOp:return "==";
                case V::VpiNeqOp:return "!=";
                default:return {};
            }
        };
        auto* guard=args.front();
        auto sides=lst(guard,"Operands");
        auto cmp=relation(guard->get_field_int("VpiOpType"));
        if (guard->object_type()!=OT::Operation || sides.size()!=2 || cmp.empty()) return reject("expected relational guard");
        auto lhs=input(sides[0]),rhs=input(sides[1]);
        if (lhs.empty() || rhs.empty()) return reject("expected independent signed guard inputs");

        std::string bounds,checks;
        std::set<int64_t> holes;
        int count=0;
        auto add=[&](auto&& recurse,Node* term)->bool {
            if (!term || term->object_type()!=OT::Operation) return false;
            auto ab=lst(term,"Operands");
            if (ab.size()!=2 || !ab[0] || !ab[1]) return false;
            const auto op=term->get_field_int("VpiOpType");
            if (op==V::VpiLogAndOp) return recurse(recurse,ab[0]) && recurse(recurse,ab[1]);
            auto test=relation(op);
            if (test.empty() || ab[0]->object_type()!=OT::RefObj || ref1(ab[0],"Actual_group")!=dst->node) return false;
            auto value=input(ab[1]);
            if (op==V::VpiNeqOp) {
                auto c=interval_bound(ab[1]);
                if (!c) return false;
                holes.insert(*c);
            }
            if (ab[1]->object_type()==OT::Operation && ab[1]->get_field_int("VpiOpType")==V::VpiSubOp) {
                auto sub=lst(ab[1],"Operands");
                if (sub.size()!=2 || !interval_bound(sub[1])) return false;
                auto base=input(sub[0]);
                if (base.empty()) return false;
                // Truncate before signing so INT_MIN - 1 wraps as in SV.
                value="vsim_sext(static_cast<uint32_t>("+base+"-"+input(sub[1])+"),32)";
            }
            if (value.empty()) return false;
            auto b="_limit"+std::to_string(++count);
            bounds+="        const int64_t "+b+"="+value+";\n";
            if (test==">" || test==">=" || test=="==")
                bounds+="        _lo=std::max(_lo,"+b+(test==">"?"+1":"")+");\n";
            if (test=="<" || test=="<=" || test=="==")
                bounds+="        _hi=std::min(_hi,"+b+(test=="<"?"-1":"")+");\n";
            checks+="        if (!(_value"+test+b+")) return 0ULL;\n";
            return true;
        };
        for (auto* term:lst(block,"Constraint_items"))
            if (!add(add,term)) return reject("expected target comparison, signed range or literal exclusion");
        // Compress excluded points into ranks, then undo in ascending
        // order. Duplicate exclusions and holes outside the range cost zero.
        std::string expand;
        for (auto h:holes) {
            auto x=std::to_string(h)+"LL";
            bounds+="        if (_lo<="+x+" && "+x+"<=_hi) ++_excluded;\n";
            expand+="        if (_lo<="+x+" && _value>="+x+") ++_value;\n";
        }
        note_write(dst->id);
        return "[&]() -> uint64_t {\n      int64_t _value;\n      if ("+lhs+cmp+rhs+") {\n"
            "        int64_t _lo=-2147483648LL, _hi=2147483647LL, _excluded=0;\n"+bounds+
            "        if (_hi-_lo<_excluded) return 0ULL;\n"
            "        _value=std::uniform_int_distribution<int64_t>(_lo,_hi-_excluded)(vsim_rt::sv_rng());\n"+
            expand+checks+"      } else _value=std::uniform_int_distribution<int64_t>(-2147483648LL,2147483647LL)(vsim_rt::sv_rng());\n"
            "      "+rd_raw(dst)+"=static_cast<uint32_t>(_value); return 1ULL; }()";
    }

    // Solve conjunctions x-y <= c over signed int storage. Index zero is
    // a fixed origin. This path is deliberately bounded so all per-draw
    // state lives on the stack and no solver is linked into other models.
    std::string joint_draw_call(Node* call) {
        auto reject=[&](const std::string& why) {
            unsupported(call,"RAND_JOINT: "+why);
            return std::string("0ULL");
        };
        if (!compat() || opts_.four_state || opts_.threads!=1) return reject("requires single-thread two-state compatibility");
        auto* block=ref1(call,"With");
        if (!block || block->object_type()!=OT::Constraint || !block->get_field_bool("VpiIsConstraintEnabled") ||
            lst(block,"Constraint_items").empty()) return reject("empty relational constraint");
        std::vector<Node*> nodes{ref1(call,"Prefix")};
        for (auto* arg:lst(call,"Tf_call_args")) nodes.push_back(arg);
        if (nodes.size()>8) return reject("more than eight targets");

        // Match both the resolved root declaration and every path component.
        // Two different roots can designate one runtime object. Equal storage
        // addresses add equality constraints before drawing any candidates.
        using Path=std::pair<Node*,std::vector<std::string>>;
        const bool extended=call->name()=="vfe.std.joint.2";
        // A fixed subscript is part of the storage identity. Do not fold
        // runtime indices into the same key as constant selects.
        auto slot=[&](Node* n)->std::optional<int64_t> {
            if (!extended || !n || n->object_type()!=OT::BitSelect) return {};
            auto* a=scope_storage(n);
            auto* ix=ref1(n,"VpiIndex");
            if (!a || !ix || ix->object_type()!=OT::Constant || ix->get_field_int("VpiSize")!=32) return {};
            auto v=ix->get_field_string("VpiValue");
            if (!v.starts_with("UINT:")) return {};
            int32_t index=0;
            auto end=v.data()+v.size();
            auto r=std::from_chars(v.data()+5,end,index);
            if (r.ec!=std::errc{} || r.ptr!=end || index<a->lo || uint64_t(index)-uint64_t(a->lo)>=uint64_t(a->depth))
                return {};
            return index-a->lo;
        };
        auto path=[&](Node* n)->Path {
            if (auto i=slot(n)) return {ref1(n,"Actual_group"),{"["+std::to_string(*i)+"]"}};
            if (!bound_draw_path(n)) return {};
            Path p;
            if (n->object_type()==OT::RefObj) p.first=ref1(n,"Actual_group");
            else {
                auto parts=lst(n,"Path_elems");
                p.first=ref1(parts.front(),"Actual_group");
                for (size_t i=1;i<parts.size();++i) p.second.push_back(parts[i]->name());
            }
            return p;
        };
        auto integral=[](Sig* s) {
            return s && s->node && s->w==32 && s->sgn && !s->vkind && !s->is_net &&
                (s->node->object_type()==OT::IntVar || s->node->object_type()==OT::IntegerVar);
        };
        std::vector<Path> paths;
        // Keep a tuple entirely signed-int or entirely unsigned <=31.
        // In either case the signed difference graph contains every value.
        std::vector<unsigned> widths;
        bool packed=false;
        std::string bind,edges,checks,publish;
        for (auto* n:nodes) {
            auto key=path(n);
            if (!key.first || std::find(paths.begin(),paths.end(),key)!=paths.end()) return reject("duplicate or unresolved target");
            paths.push_back(key);
            const bool member=n->object_type()==OT::HierPath;
            auto field=member?resolve_cls_hier(n):ClsAccess{};
            std::string destination;
            unsigned width;
            bool sign;
            if (auto index=slot(n)) {
                auto* a=scope_storage(n);
                if (a->constant_storage || a->nba) return reject("immutable array");
                note_write(a->id);
                destination=acc_arr(a)+"["+std::to_string(*index)+"]";
                width=a->ew;
                sign=a->esgn;
            } else {
                auto* s=member?field.field_sig:resolve_ref(n).sig;
                if ((!integral(s) && !(s && s->node && !s->sgn && !s->is_net && !s->vkind &&
                        s->node->object_type()!=OT::EnumVar)) || s->forced || s->dir || s->nba ||
                    s->node->get_field_bool("VpiConstantVariable") ||
                    (member && (!field.ok || field.is_slice || field.expr.empty())))
                    return reject("expected mutable integral target");
                note_write(s->id);
                destination=member?field.expr:rd_raw(s);
                width=s->w;
                sign=s->sgn;
            }
            if (widths.empty()) packed=!sign;
            if (packed==sign || (sign ? width!=32 : (!width || width>31))) return reject("mixed sign or width");
            widths.push_back(width);
            auto i=std::to_string(paths.size());
            bind+="      auto& _dst"+i+"="+destination+";\n";
            if (packed) edges+="      _edge(0,"+i+",0); _edge("+i+",0,"+std::to_string(maskv(width))+"LL);\n";
            for (size_t j=1;j<paths.size();++j) {
                auto b=std::to_string(j);
                edges+="      if (static_cast<const void*>(&_dst"+b+")==&_dst"+i+") { _edge("+b+","+i+",0); _edge("+i+","+b+",0); }\n";
            }
            publish+="      _dst"+i+"=static_cast<"+stype(width)+">(_v["+i+"]);\n";
        }
        struct Term {
            size_t id=0;
            int64_t offset=0;
            std::string capture;
            std::string delta() const {return capture.empty()?std::to_string(offset)+"LL":capture;}
            std::string value() const {return "(_v["+std::to_string(id)+"]+"+delta()+")";}
        };
        size_t captures=0;
        auto operand=[&](Node* e,Term& t)->bool {
            if (!e) return false;
            if (!packed) {
                if (auto c=interval_bound(e)) {t.offset=*c;return true;}
                if (auto index=slot(e); index && std::find(paths.begin(),paths.end(),path(e))==paths.end()) {
                    auto* a=scope_storage(e);
                    if (!a->esgn || a->ew!=32) return false;
                    if (cur_rw_) cur_rw_->reads.insert(a->id);
                    t.capture="_input"+std::to_string(++captures);
                    bind+="      const int64_t "+t.capture+"=vsim_sext("+acc_arr(a)+"["+std::to_string(*index)+"],32);\n";
                    return true;
                }
            } else if (e->object_type()==OT::Constant) {
                if (auto c=interval_bound(e)) {t.offset=*c;return true;}
                auto w=e->get_field_int("VpiSize");
                if (w<=0 || w>31) return false;
                if (auto c=scope_decimal(e,unsigned(w))) {t.offset=static_cast<int64_t>(*c);return true;}
                return false;
            }
            if (packed && e->object_type()==OT::Operation) {
                // An unsigned widening size cast is value preserving.
                auto args=lst(e,"Operands");
                if (e->get_field_int("VpiOpType")!=V::VpiCastOp || args.size()!=1 || ref1(e,"Typespec")) return false;
                auto found=std::find(paths.begin(),paths.end(),path(args.front()));
                if (found==paths.end() || e->get_field_int("VpiSize")<widths[found-paths.begin()]) return false;
                t.id=size_t(found-paths.begin())+1;
                return true;
            }
            const bool sum=e->object_type()==OT::Operation;
            if (sum) {
                auto args=lst(e,"Operands");
                if (args.size()!=2 || e->get_field_int("VpiOpType")!=V::VpiAddOp) return false;
                auto c=interval_bound(args[1]);
                if (!c) return false;
                t.offset=*c;
                e=args[0];
            }
            auto key=path(e);
            if (!key.first) return false;
            auto found=std::find(paths.begin(),paths.end(),key);
            if (found!=paths.end()) {t.id=size_t(found-paths.begin())+1;return true;}
            if (packed || sum || e->object_type()!=OT::RefObj) return false;
            auto* s=resolve_ref(e).sig;
            if (!integral(s)) return false;
            t.capture="_input"+std::to_string(++captures);
            bind+="      const int64_t "+t.capture+"=vsim_sext("+rd(s)+",32);\n";
            return true;
        };
        std::vector<int64_t> upper(paths.size()+1,INT32_MAX),extra(paths.size()+1,0);
        auto bound=[&](const Term& l,const Term& r,bool strict) {
            if (l.id && !l.offset && !r.id && r.capture.empty())
                upper[l.id]=std::min(upper[l.id],r.offset-int64_t(strict));
            edges+="      _edge("+std::to_string(l.id)+","+std::to_string(r.id)+","+
                r.delta()+"-"+l.delta()+(strict?"-1LL":"")+");\n";
        };
        for (auto* op:lst(block,"Constraint_items")) {
            auto args=lst(op,"Operands");
            Term l,r;
            if (!op || op->object_type()!=OT::Operation || args.size()!=2 ||
                !operand(args[0],l) || !operand(args[1],r) || (!l.id && !r.id))
                return reject("unsupported signed operand or predicate without a target");
            extra[l.id]=std::max(extra[l.id],l.offset);
            extra[r.id]=std::max(extra[r.id],r.offset);
            std::string cmp;
            switch (op->get_field_int("VpiOpType")) {
                case V::VpiLtOp: bound(l,r,true);cmp="<";break;
                case V::VpiLeOp: bound(l,r,false);cmp="<=";break;
                case V::VpiGtOp: bound(r,l,true);cmp=">";break;
                case V::VpiGeOp: bound(r,l,false);cmp=">=";break;
                case V::VpiEqOp: bound(l,r,false);bound(r,l,false);cmp="==";break;
                default:return reject("unsupported relation");
            }
            checks+="      if (!("+l.value()+cmp+r.value()+")) return 0ULL;\n";
        }
        // Mathematical difference bounds agree with SV addition only when
        // the original signed operation is known not to wrap.
        for (size_t i=1;i<upper.size();++i)
            if (upper[i]+extra[i]>INT32_MAX) return reject("addition may overflow signed int");
        const auto size=std::to_string(paths.size()+1);
        return "[&]() -> uint64_t {\n"+bind+"      constexpr size_t _n="+size+";\n"+R"joint(
      int64_t _d[_n][_n], _v[_n]{};
      for (size_t i=0;i<_n;++i) for (size_t j=0;j<_n;++j)
        _d[i][j]=i==j?0:(i==0?2147483648LL:(j==0?2147483647LL:4294967295LL));
      auto _edge=[&](size_t i,size_t j,int64_t c){if (c<_d[i][j]) _d[i][j]=c;};
)joint"+edges+R"joint(
      // Close all difference bounds before each projection. A negative
      // diagonal means no model. Fixing a value inside a closed projection
      // leaves a feasible difference system for the remaining variables.
      for (size_t x=1;x<_n;++x) {
        for (size_t k=0;k<_n;++k) {
          for (size_t i=0;i<_n;++i) for (size_t j=0;j<_n;++j)
            _edge(i,j,_d[i][k]+_d[k][j]);
          for (size_t i=0;i<_n;++i) if (_d[i][i]<0) return 0ULL;
        }
        _v[x]=std::uniform_int_distribution<int64_t>(-_d[0][x],_d[x][0])(vsim_rt::sv_rng());
        _edge(x,0,_v[x]);
        _edge(0,x,-_v[x]);
      }
)joint"+checks+publish+"      return 1ULL; }()";
    }

    // The plans come first, because they are fast and small. The solver draws what none of them takes.
    std::string scope_random_call(Node* call) {
        if (call->name()=="vfe.std.general.1") return scope_general_call(call);
        const size_t errors=res_.errors.size(), repeats=repeated_errors_;
        auto planned=scope_plan_call(call);
        if (res_.errors.size()==errors && repeated_errors_==repeats) return planned;
        auto* block=ref1(call,"With");
        auto* first=ref1(call,"Prefix");
        const auto name=[](Node* n) { return n && n->object_type()==OT::RefObj; };
        const bool guarded=call->name()=="vfe.std.guarded.1"; // Its argument is the guard, which the general form has too.
        if (!(guarded || call->name()=="vfe.std.joint.1" || call->name()=="vfe.std.joint.2" || call->name()=="vfe.std.free.1" ||
              call->name()=="vfe.std.randomize.1") || opts_.four_state || opts_.threads!=1 || !name(first) || (block && !spare(block))) return planned;
        if (!guarded) for (auto* next:lst(call,"Tf_call_args")) if (!name(next)) return planned;
        while (res_.errors.size()>errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        repeated_errors_=repeats;
        return scope_general_call(call);
    }

    // Validate every selector and bound before emitting any storage change.
    // An empty scalar domain fails. A foreach over zero elements is vacuous.
    std::string scope_plan_call(Node* call) {
        if (call->name()=="vfe.std.guarded.1") return guarded_draw_call(call);
        if (call->name()=="vfe.std.free.1") return free_scope_call(call);
        if (call->name()=="vfe.std.fixed.1") return fixed_scope_call(call);
        if (call->name()=="vfe.std.joint.1" || call->name()=="vfe.std.joint.2") return joint_draw_call(call);
        auto reject=[&](const std::string& reason) {
            unsupported(call,"RAND_SCOPE: "+reason);
            return std::string("0ULL");
        };
        if (!compat() || opts_.four_state || opts_.threads!=1)
            return reject("requires single-thread two-state compatibility mode");
        auto* prefix=ref1(call,"Prefix");
        if (call->name()=="vfe.std.empty.1") {
            // Empty, unconstrained scope randomization has a single
            // feasible assignment (the empty tuple). No draws or writes.
            if (prefix || ref1(call,"With") || !lst(call,"Tf_call_args").empty())
                return reject("unexpected operand on empty scope draw");
            return "1ULL";
        }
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
