// Bind the receiver and the calling instance separately. They may share a
// base declaration, or have unrelated declarations with identical spellings.
    bool scoped_equality(Node* block,Cls* type,Cls* dynamic,Domains& d,std::string& preamble) {
        auto* caller=cur_cls_;
        if (!caller || !cur_fn_ || cur_fn_->is_static || dynamic->find_method("pre_randomize") ||
            d.ordered || d.address || d.distributed || d.handles || !d.order.empty() || !d.order_bounds.empty() ||
            !block->get_field_bool("VpiIsConstraintEnabled")) return false;
        auto items=lst(block,"Constraint_items");
        if (items.size()!=1) return false;
        Node* each=nullptr;
        if (items.front()->object_type()==OT::ConstrForeach) {
            each=items.front();
            items=lst(each,"Constraint_exprs");
        }
        if (items.size()!=1 || items[0]->object_type()!=OT::Operation ||
            items[0]->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
        auto args=lst(items[0],"Operands");
        if (args.size()!=2) return false;

        struct Value {
            std::string bits;
            Sig* pin=nullptr;
            Node* label=nullptr;
            Sig* field=nullptr;
        };
        // Compatibility projection is limited to a pure getter returning
        // exactly one property. Do not inline a virtual override, arbitrary
        // method body, or calculation that can change state during solving.
        auto pure=[](Fn* f)->Node* {
            if (!f || f->is_static || f->is_task || f->is_ctor || f->ret_akind || f->ret_str) return nullptr;
            auto* b=ref1(f->node,"Stmt");
            if (!b || !lst(b,"Variables").empty()) return nullptr;
            auto rows=lst(b,"Stmts");
            if (rows.size()!=1 || rows[0]->object_type()!=OT::ReturnStmt) return nullptr;
            return ref1(rows[0],"VpiCondition");
        };
        auto resolve=[&](auto&& self,Node* n,Value& out,bool lhs,unsigned depth)->bool {
            if (!n || depth>16) return false;
            if (auto literal=interval_bound(n)) {
                out.bits=std::to_string(*literal)+"ULL";
                return !lhs;
            }
            if (n->object_type()!=OT::HierPath) return false;
            auto path=lst(n,"Path_elems");
            if (path.size()<2 || path.size()>3 || path[0]->object_type()!=OT::RefObj) return false;
            bool local=path[0]->name()=="local";
            if (!local && path[0]->name()!="this") return false;
            auto* owner=local ? caller : type;
            if (ref1(path[0],"Actual_group")!=owner->node) return false;
            auto* first=path[1];
            std::string prefix=local ? "_caller->" : "this->";
            Sig* field=nullptr;
            if (first->object_type()==OT::MethodFuncCall) {
                auto* f=owner->find_method(first->name());
                auto* result=pure(f);
                auto actuals=lst(first,"Tf_call_args");
                if (!result || ref1(first,"Function")!=f->node || actuals.size()!=f->params.size()) return false;
                for (auto& sub:classes_) if (class_assignable(sub.get(),owner) &&
                    sub->find_method(first->name())!=f) return false;
                if (actuals.empty()) {
                    if (result->object_type()!=OT::RefObj) return false;
                    field=owner->find_field(result->name());
                    if (!field || field->node!=ref1(result,"Actual_group") ||
                        (field->vkind==3 ? f->ret_cls!=field->cls : f->rw!=field->w)) return false;
                } else {
                    if (actuals.size()!=1 || lhs || path.size()!=2 || f->rw!=32 ||
                        f->params[0]->w!=32 || f->param_dirs[0]!=1 || result->object_type()!=OT::Operation ||
                        (result->get_field_int("VpiOpType")!=V::VpiAddOp &&
                         result->get_field_int("VpiOpType")!=V::VpiSubOp)) return false;
                    auto terms=lst(result,"Operands");
                    if (terms.size()!=2 || ref1(terms[0],"Actual_group")!=f->params[0]->node ||
                        !interval_bound(terms[1])) return false;
                    Value arg;
                    if (!self(self,actuals[0],arg,false,depth+1) || arg.label || arg.pin) return false;
                    out.bits=prefix+f->cpp+"("+arg.bits+")";
                    return true;
                }
            } else {
                if (first->object_type()!=OT::RefObj) return false;
                auto* decl=ref1(first,"Actual_group");
                if (!decl || decl->name()!=first->name()) return false;
                if (decl->object_type()==OT::EnumConst) {
                    if (lhs || path.size()!=2) return false;
                    out.label=decl;
                    return true;
                }
                field=owner->find_field(first->name());
                if (!field || field->node!=decl) return false;
            }
            if (field->static_prop || !field->node) return false;
            if (path.size()==3) {
                // A non-rand handle does not activate its pointee. Compare
                // existing fields, even when those fields themselves are rand.
                if (field->vkind!=3 || !field->cls || field->node->get_field_int("VpiRandType")!=1 ||
                    path[2]->object_type()!=OT::RefObj || ref1(path[2],"Actual_group")) return false;
                prefix=checked_instance(d.invocation,prefix+field->cpp)+"->";
                field=field->cls->find_field(path[2]->name());
                if (!field || field->static_prop) return false;
            } else if (!local && field->node->get_field_int("VpiRandType")==2) {
                if (!lhs || dynamic->find_field(field->sv_name)!=field) return false;
                out.pin=field;
            }
            if (field->vkind || field->w!=32 || !field->node) return false;
            out.bits=prefix+field->cpp;
            out.field=field;
            return true;
        };
        Value left,right;
        if (!resolve(resolve,args[0],left,true,0) || !left.field) return false;
        if (each) {
            auto* array=ref1(each,"Variable");
            if (!array || array->object_type()!=OT::HierPath || !left.pin || enum_type(left.pin)) return false;
            auto path=lst(array,"Path_elems"),indices=lst(each,"VpiLoopVars");
            if (path.size()!=2 || path[0]->name()!="this" || ref1(path[0],"Actual_group")!=type->node ||
                indices.size()!=1 || args[1]->object_type()!=OT::RefObj ||
                ref1(args[1],"Actual_group")!=indices[0]) return false;
            auto* a=type->find_arr_field(path[1]->name());
            auto* decl=ref1(path[1],"Actual_group");
            if (!a || a->static_prop || a->akind!=2 || !decl || !arr_by_node_.contains(decl) ||
                arr_by_node_.at(decl)!=a || dynamic->find_arr_field(path[1]->name())!=a ||
                decl->get_field_int("VpiRandType")!=1) return false;
            // All equalities apply at once. No indices means no pin, one
            // means index zero, and two distinct indices contradict.
            preamble+="      if ("+a->cpp+".empty()) return _draw_fields();\n"
                      "      if ("+a->cpp+".size()!=1) return false;\n";
            right.bits="0ULL";
        } else if (!resolve(resolve,args[1],right,false,0)) return false;
        if (right.label) {
            auto* ts=enum_type(left.field);
            if (!ts) return false;
            auto labels=lst(ts,"Enum_consts");
            if (std::find(labels.begin(),labels.end(),right.label)==labels.end()) return false;
            auto value=enum_number(right.label,left.field);
            if (!value) return false;
            right.bits=lit(static_cast<uint32_t>(*value));
        }
        if (right.field && enum_type(left.field)!=enum_type(right.field)) return false;
        preamble+="      const uint32_t _rhs=static_cast<uint32_t>("+right.bits+");\n";
        if (left.pin) {
            auto* f=left.pin;
            d.scalars.try_emplace(f,integral_domain(f->w,f->sgn));
            d.captures[f].push_back(f->sgn ? "vsim_sext(_rhs,32)" : "static_cast<int64_t>(_rhs)");
        } else preamble+="      if (static_cast<uint32_t>("+left.bits+")!=_rhs) return false;\n";
        return true;
    }
