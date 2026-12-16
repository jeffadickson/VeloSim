// Unsigned state bounds are evaluated in the receiver, captures in the
// caller. Normalize to signed 64-bit endpoints so >UINT32_MAX and <0
// denote empty intervals and cannot wrap around to a feasible range.
    bool unsigned_capture(Node* block,InlineInputs& inputs) {
        for (auto* term:lst(block,"Constraint_items")) {
            auto pair=lst(term,"Operands");
            if (pair.size()!=2) return false;
            auto* rhs=pair[1];
            if (interval_bound(rhs) || (rhs->object_type()==OT::RefObj && !ref1(rhs,"Actual_group"))) continue;
            if (rhs->object_type()==OT::RefObj) {
                auto* formal=ref1(rhs,"Actual_group");
                if (!cur_fn_ || formal->object_type()!=OT::IoDecl || formal->parent!=cur_fn_->node ||
                    formal->get_field_int("VpiDirection")!=V::VpiInput || !bound_draw_path(rhs)) return false;
            } else if (rhs->object_type()==OT::FuncCall) {
                auto* fn=resolve_fn(rhs);
                if (!fn || fn->owner_cls || !fn->params.empty() || !lst(rhs,"Tf_call_args").empty()) return false;
                auto* body=ref1(fn->node,"Stmt");
                if (!body || lst(body,"Stmts").size()!=1) return false;
                auto* ret=lst(body,"Stmts")[0];
                if (ret->object_type()!=OT::ReturnStmt || !interval_bound(ref1(ret,"VpiCondition"))) return false;
            } else if (rhs->object_type()!=OT::HierPath) return false;
            if (self(rhs).w!=32 || is_real_expr(rhs) || is_str_expr(rhs) || resolve_arr_expr(rhs)) return false;
            auto name="_state"+std::to_string(inputs.names.size());
            if (!inputs.names.empty()) { inputs.parameters+=", "; inputs.arguments+=", "; }
            if (!inputs.names.emplace(rhs,name).second) return false;
            inputs.parameters+="uint32_t "+name;
            inputs.arguments+="static_cast<uint32_t>("+gen(rhs,32,false)+")";
        }
        return true;
    }

    bool unsigned_terms(Node* block,Cls* scope,Cls* dynamic,Domains& d,const InlineInputs* inputs) {
        auto terms=lst(block,"Constraint_items");
        if (!block->get_field_bool("VpiIsConstraintEnabled") || terms.empty()) return false;
        for (auto* op:terms) {
            if (op->object_type()!=OT::Operation) return false;
            auto pair=lst(op,"Operands");
            auto code=op->get_field_int("VpiOpType");
            if (pair.size()!=2) return false;
            Node *lhs=pair[0], *rhs=pair[1];
            if (code==V::VpiEqOp) {
                if (interval_bound(rhs)!=0 || lhs->object_type()!=OT::Operation ||
                    lhs->get_field_int("VpiOpType")!=V::VpiModOp) return false;
                auto mod=lst(lhs,"Operands");
                if (mod.size()!=2) return false;
                lhs=mod[1];rhs=mod[0];code=V::VpiModOp;
            } else if (code!=V::VpiLtOp && code!=V::VpiLeOp && code!=V::VpiGtOp && code!=V::VpiGeOp) return false;
            if (lhs->object_type()!=OT::RefObj || ref1(lhs,"Actual_group")) return false;
            auto* f=scalar_target(scope,dynamic,lhs->name());
            if (!f || f->w!=32 || f->sgn || f->node->object_type()!=OT::IntVar || f->static_prop) return false;
            std::string source;
            if (auto v=interval_bound(rhs)) source=std::to_string(*v);
            else if (inputs && inputs->names.contains(rhs)) {
                if (dynamic->find_method("pre_randomize") ||
                    (rhs->object_type()==OT::RefObj && receiver_declares(dynamic,rhs->name()))) return false;
                source=inputs->names.at(rhs);
            } else {
                if (rhs->object_type()!=OT::RefObj || ref1(rhs,"Actual_group")) return false;
                auto* state=scope->find_field(rhs->name());
                if (!state || state!=dynamic->find_field(rhs->name()) || state->vkind || state->static_prop ||
                    state->w!=32 || !state->node || state->node->object_type()!=OT::IntVar ||
                    state->node->get_field_int("VpiRandType")!=1) return false;
                source="this->"+state->cpp;
            }
            d.scalars.try_emplace(f,integral_domain(32,false));
            d.unsigned_terms[f].emplace_back(int(code),"int64_t(uint32_t("+source+"))");
        }
        return true;
    }

    bool unsigned_sample(Sig* f,const Domains& d,std::string& sample,std::string& verify,std::string& commit) {
        auto values=allowed_intervals(d.scalars.at(f));
        if (values.size()!=1 || d.distributed || !d.solve_order.empty() || !d.arrays.empty() || d.address ||
            d.ordered || !d.order.empty() || !d.order_bounds.empty()) return false;
        const auto name=f->cpp, next="_next_"+name, enabled="_rand_enabled_"+name;
        const auto lo="_lo_"+name,hi="_hi_"+name;
        sample+="      int64_t "+lo+"="+std::to_string(values[0].first)+"LL, "+hi+"="+
                std::to_string(values[0].second)+"LL;\n";
        std::string dividend;
        for (const auto& [code,v]:d.unsigned_terms.at(f)) {
            if (code==V::VpiModOp) {
                if (!dividend.empty()) return false;
                dividend=v;
                sample+="      "+lo+"=std::max<int64_t>(1,"+lo+");\n";
                verify+="      if ("+next+"==0 || "+v+"%"+next+"!=0) return false;\n";
                continue;
            }
            bool lower=code==V::VpiGtOp || code==V::VpiGeOp;
            auto limit=lower ? lo : hi;
            sample+="      "+limit+"=std::"+(lower ? "max" : "min")+"<int64_t>("+limit+","+v+
                (code==V::VpiGtOp ? "+1" : code==V::VpiLtOp ? "-1" : "")+");\n";
            verify+="      if (!("+next+(code==V::VpiGtOp ? ">" : code==V::VpiGeOp ? ">=" :
                    code==V::VpiLtOp ? "<" : "<=")+v+")) return false;\n";
        }
        if (auto it=d.captures.find(f);it!=d.captures.end())
            for (const auto& pin:it->second)
                sample+="      "+lo+"=std::max<int64_t>("+lo+","+pin+"); "+
                    hi+"=std::min<int64_t>("+hi+","+pin+");\n";
        sample+="      if ("+lo+">"+hi+") return false;\n"
                "      int64_t "+next+"="+name+";\n"
                "      if ("+enabled+") {\n";
        // Enumerate divisor pairs of a nonzero 32-bit dividend once.
        // All nonzero values divide zero, so that case stays an interval.
        if (!dividend.empty())
            sample+="        if ("+dividend+"!=0) {\n"
                    "          const int64_t _n="+dividend+"; std::vector<int64_t> _choices;\n"
                    "          for (int64_t i=1;i*i<=_n && i<="+hi+";++i) if (_n%i==0) {\n"
                    "            if (i>="+lo+") _choices.push_back(i);\n"
                    "            auto j=_n/i; if (j!=i && j>="+lo+" && j<="+hi+") _choices.push_back(j);\n"
                    "          }\n          if (_choices.empty()) return false;\n"
                    "          "+next+"=_choices[std::uniform_int_distribution<size_t>(0,_choices.size()-1)(_rng)];\n"
                    "        } else ";
        sample+="        "+next+"=std::uniform_int_distribution<int64_t>("+lo+","+hi+")(_rng);\n      }\n";
        verify+="      if ("+next+"<"+lo+" || "+next+">"+hi+") return false;\n";
        commit+="      if ("+enabled+") "+name+"=static_cast<uint32_t>("+next+");\n";
        return true;
    }
