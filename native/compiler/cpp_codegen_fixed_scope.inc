// Scope tuple operations consume C# packed declarations. A whole-array
// foreach binds its own iterator. A selected draw uses the caller's index.
    static std::optional<uint64_t> scope_decimal(Node* c,unsigned width) {
        if (!c || c->object_type()!=OT::Constant || !width ||
            c->get_field_int("VpiSize")!=width) return {};
        auto text=c->get_field_string("VpiValue");
        auto spelling=c->get_field_string("VpiDecompile");
        if (!text.starts_with("DEC:") || spelling.find_first_of("sS")!=std::string::npos) return {};
        uint64_t n=0;
        auto end=text.data()+text.size();
        auto parsed=std::from_chars(text.data()+4,end,n);
        if (parsed.ec!=std::errc{} || parsed.ptr!=end || (width<64 && n>maskv(width))) return {};
        return n;
    }

    Arr* scope_storage(Node* ref) {
        if (!ref || (ref->object_type()!=OT::RefObj && ref->object_type()!=OT::BitSelect)) return nullptr;
        auto* decl=ref1(ref,"Actual_group");
        auto* a=resolve_ref(ref).arr;
        if (!a || !decl || decl->name()!=ref->name() || !arr_by_node_.contains(decl) ||
            arr_by_node_.at(decl)!=a || a->akind!=0 || !a->axes.empty() || a->fixed_axes.size()>1 ||
            a->elem_cls || a->elem_is_str || a->elem_is_real || !a->ew || a->depth<=0) return nullptr;
        return a;
    }

    std::string fixed_scope_call(Node* call) {
        auto reject=[&](std::string why) {
            unsupported(call,"RAND_FIXED: "+why);
            return std::string("0ULL");
        };
        auto* target=ref1(call,"Prefix");
        auto* a=scope_storage(target);
        auto* block=ref1(call,"With");
        if (!compat() || opts_.four_state || opts_.threads!=1 || !a || a->constant_storage || a->nba ||
            !lst(call,"Tf_call_args").empty() || !block || block->object_type()!=OT::Constraint ||
            !block->get_field_bool("VpiIsConstraintEnabled"))
            return reject("expected a mutable one-dimensional fixed integral array in two-state mode");
        auto terms=lst(block,"Constraint_items");
        const bool all=target->object_type()==OT::RefObj;
        Node* iterator=nullptr;
        std::string select;
        if (all) {
            if (terms.size()!=1 || terms[0]->object_type()!=OT::ConstrForeach ||
                scope_storage(ref1(terms[0],"Variable"))!=a) return reject("mismatched foreach array");
            auto vars=lst(terms[0],"VpiLoopVars");
            if (vars.size()!=1 || vars[0]->object_type()!=OT::IntVar) return reject("expected a single iterator");
            iterator=vars[0];
            terms=lst(terms[0],"Constraint_exprs");
        } else {
            auto* ix=ref1(target,"VpiIndex");
            if (!ix || ix->object_type()!=OT::RefObj || !bound_draw_path(ix) ||
                !resolve_ref(ix).sig || resolve_ref(ix).sig->vkind || self(ix).w>64)
                return reject("expected a bound integral index");
            iterator=ref1(ix,"Actual_group");
            select="      const uint64_t _at=uint64_t("+gen(ix,64,self(ix).s)+")-"+
                   lit(static_cast<uint64_t>(a->lo))+"; if (_at>=_base.size()) return 0ULL;\n";
        }
        // The comparison is unsigned when the sized decimal operand is
        // unsigned. A wide target requires a proven upper bound in 64 bits.
        uint64_t lo=0,hi=a->ew>=64 ? UINT64_MAX : maskv(a->ew);
        bool bounded=a->ew<=64;
        if (terms.empty()) return reject("missing element bounds");
        for (auto* op:terms) {
            auto args=lst(op,"Operands");
            if (op->object_type()!=OT::Operation || args.size()!=2 || scope_storage(args[0])!=a ||
                args[0]->object_type()!=OT::BitSelect) return reject("expected element relation");
            auto* ix=ref1(args[0],"VpiIndex");
            if (!ix || ix->object_type()!=OT::RefObj || ref1(ix,"Actual_group")!=iterator ||
                ix->name()!=iterator->name()) return reject("predicate uses a different index");
            auto value=scope_decimal(args[1],a->ew);
            if (!value) return reject("expected same-width unsigned decimal bound");
            switch (op->get_field_int("VpiOpType")) {
                case V::VpiLtOp:
                    if (*value==0) {lo=1;hi=0;}
                    else hi=std::min(hi,*value-1);
                    bounded=true;break;
                case V::VpiLeOp: hi=std::min(hi,*value);bounded=true;break;
                case V::VpiGeOp: lo=std::max(lo,*value);break;
                case V::VpiEqOp: lo=std::max(lo,*value);hi=std::min(hi,*value);bounded=true;break;
                default:return reject("unsupported bound operator");
            }
        }
        if (!bounded) return reject("wide projection needs an upper bound representable in 64 bits");
        if (lo>hi) return "0ULL";
        note_write(a->id);
        auto type=stype(a->ew);
        std::string draw="std::uniform_int_distribution<uint64_t>("+lit(lo)+","+lit(hi)+")(vsim_rt::sv_rng())";
        auto value=a->ew>64 ? type+"::from_u64("+draw+")" : "static_cast<"+type+">("+draw+")";
        return "[&]() -> uint64_t { auto& _base="+acc_arr(a)+";\n"+select+
            (all ? "      for (auto& _item:_base) _item=" : "      _base[_at]=")+value+";\n      return 1ULL; }()";
    }

    // Resolve all destinations before advancing the stream or publishing.
    // Class constraints and hooks do not apply to std::randomize.
    std::string free_scope_call(Node* call) {
        auto reject=[&]() {
            unsupported(call,"RAND_FREE: expected distinct writable scalars or integral-valued associative arrays up to 64 bits in two-state mode");
            return std::string("0ULL");
        };
        if (!compat() || opts_.four_state || opts_.threads!=1 || ref1(call,"With")) return reject();
        std::vector<Node*> args{ref1(call,"Prefix")};
        for (auto* v:lst(call,"Tf_call_args")) args.push_back(v);
        std::string bind,sample,publish;
        if (args.size()>8) return reject();
        for (size_t i=0;i<args.size();++i) {
            auto* ref=args[i];
            if (!bound_draw_path(ref)) return reject();
            bool member=ref->object_type()==OT::HierPath;
            auto field=member ? resolve_cls_hier(ref) : ClsAccess{};
            // A whole associative draw visits only existing entries. Bind
            // every destination and check aliases before consuming entropy.
            auto* map=member ? field.field_arr : resolve_ref(ref).arr;
            if (map) {
                if (map->akind!=3 || !map->axes.empty() || map->constant_storage || map->nba ||
                    map->elem_cls || map->elem_is_str || map->elem_is_real || !map->ew || map->ew>64 ||
                    !map->ets || map->ets->object_type()==OT::EnumTypespec ||
                    (member && (!field.ok || field.expr.empty() || field.is_slice))) return reject();
                note_write(map->id);
                auto id=std::to_string(i);
                bind+="      auto& _dst"+id+"="+(member ? field.expr : acc_arr(map))+";\n";
                for (size_t j=0;j<i;++j)
                    bind+="      if (static_cast<const void*>(&_dst"+id+")==&_dst"+std::to_string(j)+") return 0ULL;\n";
                sample+="      auto _v"+id+"=_dst"+id+";\n"
                    "      for (auto& _entry:_v"+id+") _entry.second=static_cast<"+stype(map->ew)+
                    ">(std::uniform_int_distribution<uint64_t>(0,"+lit(maskv(map->ew))+")(vsim_rt::sv_rng()));\n";
                publish+="      _dst"+id+"=std::move(_v"+id+");\n";
                continue;
            }
            auto* s=member ? field.field_sig : resolve_ref(ref).sig;
            if (!s || !s->node || !s->w || s->w>64 || s->vkind || s->is_net || s->forced || s->dir ||
                s->nba || s->node->get_field_bool("VpiConstantVariable") || s->node->object_type()==OT::EnumVar ||
                (member && (!field.ok || field.expr.empty() || field.is_slice))) return reject();
            note_write(s->id);
            auto id=std::to_string(i);
            bind+="      auto& _dst"+id+"="+(member ? field.expr : rd_raw(s))+";\n";
            for (size_t j=0;j<i;++j)
                bind+="      if (static_cast<const void*>(&_dst"+id+")==&_dst"+std::to_string(j)+") return 0ULL;\n";
            sample+="      const auto _v"+id+"=std::uniform_int_distribution<uint64_t>(0,"+lit(maskv(s->w))+")(vsim_rt::sv_rng());\n";
            publish+="      _dst"+id+"=static_cast<"+stype(s->w)+">(_v"+id+");\n";
        }
        return "[&]() -> uint64_t {\n"+bind+sample+publish+"      return 1ULL; }()";
    }
