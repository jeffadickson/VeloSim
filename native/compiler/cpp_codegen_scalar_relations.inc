// Included inside the generator. Choose one lowering family per class.
// The selected consumer must still validate every companion block.
    enum class ScalarRelation { none, bits, guarded, power, chain };
    static ScalarRelation scalar_relation(Cls* type) {
        for (auto* rule:lst(type->node,"Constraints"))
            for (auto* tag:lst(rule,"Attributes")) {
                if (tag->name()=="vfe.solve_chain.1") return ScalarRelation::chain;
                if (tag->name()=="vfe.bit_predicate.1") return ScalarRelation::bits;
                if (tag->name()=="vfe.guarded_pin.1") return ScalarRelation::guarded;
                if (tag->name()=="vfe.bounded_power.1") return ScalarRelation::power;
            }
        return ScalarRelation::none;
    }

    // Check object identity as well as spelling. An unrelated declaration
    // with the same short name must not be admitted into the draw.
    static Sig* relation_field(Cls* type,Node* n,bool random=false) {
        if (!n || n->object_type()!=OT::RefObj) return nullptr;
        auto* f=type->find_field(n->name());
        if (!f || !f->node || ref1(n,"Actual_group")!=f->node || f->static_prop || f->vkind ||
            !integral_leaf(f->node) || !f->w || f->w>32) return nullptr;
        if (random && (f->node->get_field_int("VpiRandType")!=2 ||
            !f->node->get_field_bool("VpiIsRandomized") || f->node->get_field_bool("VpiConstantVariable"))) return nullptr;
        return f;
    }

    // Partition by at most two scalar selector bits. Each partition
    // contributes zero, one or 2^width legal target values. A uniform
    // rank over that union avoids bias toward a sparse pinned branch.
    std::string guarded_draw(Cls* type,Node* call) {
        auto reject=[&](Node* site,const std::string& reason) {
            unsupported(site,"RAND_GUARDED_PIN: "+reason);
            return std::string{};
        };
        auto blocks=lst(type->node,"Constraints");
        if (type->base || blocks.size()!=1 || !type->arr_fields.empty() ||
            type->fields.size()!=lst(type->node,"Variables").size())
            return reject(call,"expected one rule on a scalar class");
        for (auto& cls:classes_)
            if (cls.get()!=type && class_assignable(cls.get(),type)) return reject(call,"polymorphic class");
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        auto* block=blocks.front();
        auto items=lst(block,"Constraint_items");
        if (!marked || !block->get_field_bool("VpiIsConstraintEnabled") || lst(block,"Attributes").size()!=1 ||
            items.size()<2 || items.size()>3) return reject(block,"incomplete guarded rule");
        auto* eq=items.back();
        auto terms=lst(eq,"Operands");
        if (!eq || eq->object_type()!=OT::Operation || eq->get_field_int("VpiOpType")!=V::VpiEqOp ||
            terms.size()!=2) return reject(block,"missing terminal equality");
        auto* target=relation_field(type,terms[0],true);
        auto pin=interval_bound(terms[1]);
        if (!target || !pin ||
            static_cast<uint64_t>(*pin)>maskv(target->w-target->sgn)) return reject(eq,"invalid target or literal");
        std::vector<Sig*> selectors;
        std::string when="true",fits="true",publish;
        for (size_t i=0;i+1<items.size();++i) {
            auto* guard=items[i];
            auto args=lst(guard,"Operands");
            if (!guard || guard->object_type()!=OT::Operation || args.size()!=2 || !args[0] ||
                !args[1] || args[1]->object_type()!=OT::Constant) return reject(block,"invalid guard");
            auto op=guard->get_field_int("VpiOpType");
            auto k=parse_const(args[1]);
            if ((op!=V::VpiEqOp && op!=V::VpiNeqOp) || !k.ok || k.w!=32 || k.v() ||
                (!k.b4.empty() && k.b4[0])) return reject(guard,"expected zero comparison");
            auto* input=args[0];
            std::string value;
            if (input->object_type()==OT::MethodFuncCall && input->name()=="size" &&
                lst(input,"Tf_call_args").empty() && !ref1(input,"With")) {
                auto* ref=ref1(input,"Prefix");
                auto* decl=ref1(ref,"Actual_group");
                auto it=arr_by_node_.find(decl);
                if (!ref || ref->object_type()!=OT::RefObj || !decl || !decl->parent ||
                    decl->name()!=ref->name() || decl->parent->object_type()!=OT::ModuleInst ||
                    it==arr_by_node_.end() || it->second->akind!=2 || !it->second->axes.empty())
                    return reject(input,"expected module queue");
                value="_g_top->"+it->second->cpp+".size()";
            } else {
                auto* f=relation_field(type,input);
                if (!f || f==target) return reject(input,"unbound or circular guard");
                if (f->node->get_field_int("VpiRandType")==1) value=f->cpp;
                else {
                    if (f->w!=1 || f->node->get_field_int("VpiRandType")!=2) return reject(input,"non-bit selector");
                    auto found=std::find(selectors.begin(),selectors.end(),f);
                    auto bit=std::to_string(found-selectors.begin());
                    value="((_sel >> "+bit+") & 1u)";
                    if (found==selectors.end()) {
                        selectors.push_back(f);
                        fits+=" && (_rand_enabled_"+f->cpp+" || "+value+"=="+f->cpp+")";
                        publish+="        "+f->cpp+" = "+value+";\n";
                    }
                }
            }
            when+=" && ("+value+(op==V::VpiEqOp ? "==0)" : "!=0)");
        }
        for (auto* f:type->fields) {
            if (f->node->get_field_int("VpiRandType")==1) continue;
            if (!f->node->get_field_bool("VpiIsRandomized") || f->node->get_field_bool("VpiConstantVariable") ||
                (f!=target && std::find(selectors.begin(),selectors.end(),f)==selectors.end()))
                return reject(f->node,"unaccounted random field");
        }
        const auto var=target->cpp, enabled="_rand_enabled_"+var;
        const auto size=std::to_string(1u<<selectors.size())+"u";
        const auto literal=lit(static_cast<uint64_t>(*pin));
        return "      const auto _pinned=[&](unsigned _sel) { return "+when+"; };\n"
               "      const auto _count=[&](unsigned _sel)->uint64_t {\n"
               "        if (!("+fits+")) return 0;\n"
               "        if (_pinned(_sel)) return "+enabled+" || "+var+"=="+literal+";\n"
               "        return "+enabled+" ? "+lit(1ULL<<target->w)+" : 1ULL;\n      };\n"
               "      uint64_t _total=0;\n"
               "      for (unsigned _sel=0;_sel<"+size+";++_sel) _total+=_count(_sel);\n"
               "      if (!_total) return false;\n"
               "      auto _rank=std::uniform_int_distribution<uint64_t>(0,_total-1)(_rng);\n"
               "      for (unsigned _sel=0;_sel<"+size+";++_sel) {\n"
               "        auto _mass=_count(_sel);\n"
               "        if (_rank>=_mass) { _rank-=_mass; continue; }\n"
               "        const auto _value=!"+enabled+" ? "+var+" : _pinned(_sel) ? "+literal+" : _rank;\n"
               "        if (!("+fits+") || (_pinned(_sel) && _value!="+literal+")) return false;\n"+
               publish+"        "+var+"=static_cast<"+stype(target->w)+">(_value);\n"
               "        return true;\n      }\n      return false;\n";
    }

    // Give earlier solve variables the high bits of a finite rank. A
    // prefix contributes exactly one ticket if any completion is legal.
    // Counting completions instead would sample joint tuples, changing
    // the marginal distribution requested by solve ... before.
    std::string chain_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at,const std::string& why) {
            unsupported(at,"RAND_SOLVE_CHAIN: "+why);
            return std::string{};
        };
        if (type->base || !type->arr_fields.empty() ||
            type->fields.size()!=lst(type->node,"Variables").size())
            return reject(call,"expected scalar class");
        for (auto& cls:classes_)
            if (cls.get()!=type && class_assignable(cls.get(),type)) return reject(call,"polymorphic class");
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        if (!marked) return reject(call,"missing field metadata");
        unsigned width=0;
        std::map<Sig*,std::set<Sig*>> predecessors;
        for (auto* f:type->fields) {
            if (!f->node || f->node->object_type()!=OT::BitVar || f->sgn || !f->w || f->vkind ||
                f->static_prop || f->node->get_field_int("VpiRandType")!=2 ||
                !f->node->get_field_bool("VpiIsRandomized") || f->node->get_field_bool("VpiConstantVariable") ||
                f->w>16-width || enum_type(f)) return reject(call,"expected at most 16 unsigned rand bit positions");
            predecessors[f];
            width+=f->w;
        }
        std::vector<Node*> terms;
        bool ordered=false;
        for (auto* block:lst(type->node,"Constraints")) {
            auto tags=lst(block,"Attributes");
            if (tags.size()!=1 || tags[0]->name()!="vfe.solve_chain.1" ||
                !block->get_field_bool("VpiIsConstraintEnabled") || lst(block,"Constraint_items").empty())
                return reject(block,"invalid companion block");
            for (auto* term:lst(block,"Constraint_items")) {
                if (!term) return reject(block,"missing term");
                if (term->object_type()!=OT::ConstraintOrdering) { terms.push_back(term); continue; }
                auto a=lst(term,"Solve_befores"),b=lst(term,"Solve_afters");
                if (a.size()!=1 || b.size()!=1) return reject(term,"expected single scalar edge");
                auto* x=relation_field(type,a[0],true);
                auto* y=relation_field(type,b[0],true);
                if (!predecessors.contains(x) || !predecessors.contains(y) || x==y)
                    return reject(term,"invalid ordering reference");
                predecessors[y].insert(x);
                ordered=true;
            }
        }
        if (!ordered) return reject(call,"missing solve edge");
        std::map<Sig*,std::string> slices;
        std::string stages,commit,filter="true";
        unsigned shift=width;
        while (!predecessors.empty()) {
            Sig* next=nullptr;
            for (auto& [field,prior]:predecessors) if (prior.empty()) {
                if (next) return reject(call,"partial order needs joint stages");
                next=field;
            }
            if (!next) return reject(call,"cyclic solve order");
            predecessors.erase(next);
            for (auto& entry:predecessors) entry.second.erase(next);
            shift-=next->w;
            const auto slice="((_rank >> "+std::to_string(shift)+") & "+lit(maskv(next->w))+")";
            slices[next]=slice;
            stages+=(stages.empty() ? "" : ",")+std::to_string(1u<<shift)+"u";
            filter+=" && (_rand_enabled_"+next->cpp+" || "+next->cpp+"=="+slice+")";
            commit+="      "+next->cpp+"=static_cast<"+stype(next->w)+">("+slice+");\n";
        }
        // Compare only nonnegative integral constants and unsigned bit
        // fields. The grammar deliberately excludes arithmetic and calls.
        unsigned budget=256;
        std::function<std::string(Node*,unsigned)> emit=[&](Node* n,unsigned depth)->std::string {
            if (!n || depth>32 || !budget) return {};
            --budget;
            if (auto* f=relation_field(type,n,true)) {
                auto it=slices.find(f);
                return it==slices.end() ? std::string{} : it->second;
            }
            if (n->object_type()==OT::Constant) {
                auto k=parse_const(n);
                if (!k.ok || !k.w || k.w>32 || k.fill || (!k.b4.empty() && k.b4[0]) ||
                    (k.sgn && (k.v() & (1ULL<<(k.w-1))))) return {};
                return lit(k.v());
            }
            if (n->object_type()==OT::ConstrIf || n->object_type()==OT::ConstrIfElse) {
                auto yes=lst(n,"Constraint_exprs"),no=lst(n,"Else_constraint_exprs");
                if (yes.size()!=1 || no.size()!=(n->object_type()==OT::ConstrIf ? 0u : 1u)) return {};
                auto test=emit(ref1(n,"Condition"),depth+1);
                auto a=emit(yes[0],depth+1),b=no.empty() ? "true" : emit(no[0],depth+1);
                if (test.empty() || a.empty() || b.empty()) return {};
                return "("+test+" ? "+a+" : "+b+")";
            }
            if (n->object_type()!=OT::Operation) return {};
            auto pair=lst(n,"Operands");
            if (pair.size()!=2 || !pair[1]) return {};
            auto a=emit(pair[0],depth+1);
            if (a.empty()) return {};
            auto op=n->get_field_int("VpiOpType");
            if (op==V::VpiInsideOp && pair[1]->object_type()==OT::Range) {
                auto l=emit(ref1(pair[1],"Left_expr"),depth+1);
                auto h=emit(ref1(pair[1],"Right_expr"),depth+1);
                if (l.empty() || h.empty() || !relation_field(type,pair[0],true)) return {};
                return "("+a+">="+l+" && "+a+"<="+h+")";
            }
            auto b=emit(pair[1],depth+1);
            if (b.empty()) return {};
            std::string sign;
            switch (op) {
                case V::VpiEqOp: sign="=="; break;
                case V::VpiLtOp: sign="<"; break;
                case V::VpiLeOp: sign="<="; break;
                case V::VpiGtOp: sign=">"; break;
                case V::VpiGeOp: sign=">="; break;
                case V::VpiLogAndOp: sign="&&"; break;
                case V::VpiLogOrOp: sign="||"; break;
                default: return {};
            }
            return "("+a+sign+b+")";
        };
        for (auto* term:terms) {
            auto pred=emit(term,0);
            if (pred.empty()) return reject(term,"invalid unsigned predicate or expression limit");
            filter+=" && ("+pred+")";
        }
        // Each remaining suffix forms a contiguous block. Skip it after
        // the first witness, then draw the next variable conditionally.
        return "      const auto _legal=[&](unsigned _rank){ return "+filter+"; };\n"
               "      unsigned _rank=0, _span="+std::to_string(1u<<width)+"u;\n"
               "      for (unsigned _step:{"+stages+"}) {\n"
               "        unsigned _pick=0,_count=0;\n"
               "        for (unsigned _base=_rank;_base<_rank+_span;_base+=_step) {\n"
               "          for (unsigned _i=_base;_i<_base+_step;++_i) if (_legal(_i)) {\n"
               "            if (std::uniform_int_distribution<unsigned>(1,++_count)(_rng)==1) _pick=_base;\n"
               "            break;\n"
               "          }\n"
               "        }\n"
               "        if (!_count) return false;\n"
               "        _rank=_pick; _span=_step;\n"
               "      }\n"
               "      if (!_legal(_rank)) return false;\n"+commit+
               "      return true;\n";
    }

    // A bounded integer exponent has exactly one output for each input.
    // Reuse the model's sized power implementation. Only a disabled
    // result needs an inverse search over the finite input domain.
    std::string power_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at,const std::string& why) {
            unsupported(at,"RAND_BOUNDED_POWER: "+why);
            return std::string{};
        };
        auto blocks=lst(type->node,"Constraints");
        if (type->base || blocks.size()!=1 || !type->arr_fields.empty() ||
            type->fields.size()!=2 || lst(type->node,"Variables").size()!=2)
            return reject(call,"expected a scalar pair and one rule");
        for (auto& cls:classes_)
            if (cls.get()!=type && class_assignable(cls.get(),type)) return reject(call,"polymorphic class");
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        auto* block=blocks.front();
        auto items=lst(block,"Constraint_items");
        if (!marked || !block->get_field_bool("VpiIsConstraintEnabled") ||
            lst(block,"Attributes").size()!=1 || items.size()!=2) return reject(block,"incomplete relation");
        auto matches=[](Node* n,int op,size_t size) {
            return n && n->object_type()==OT::Operation && n->get_field_int("VpiOpType")==op &&
                   lst(n,"Operands").size()==size;
        };
        if (!matches(items[0],V::VpiInsideOp,2) || !matches(items[1],V::VpiEqOp,2))
            return reject(block,"missing range or equality");
        auto range=lst(items[0],"Operands"), eq=lst(items[1],"Operands");
        if (!range[1] || range[1]->object_type()!=OT::Range ||
            !matches(eq[1],V::VpiCastOp,1) || ref1(eq[1],"Typespec")) return reject(block,"expected size cast");
        auto* power=lst(eq[1],"Operands").front();
        if (!matches(power,V::VpiPowerOp,2)) return reject(block,"missing power operation");
        auto args=lst(power,"Operands");
        auto* x=relation_field(type,range[0],true);
        auto* y=relation_field(type,eq[0],true);
        if (!x || !y || x==y || x!=relation_field(type,args[1],true) || y->sgn || eq[1]->get_field_int("VpiSize")!=y->w)
            return reject(block,"expected distinct rand exponent and unsigned width-matched result");
        auto base=interval_bound(args[0]), lo=interval_bound(ref1(range[1],"Left_expr"),true),
             hi=interval_bound(ref1(range[1],"Right_expr"),true);
        auto d=integral_domain(x->w,x->sgn);
        if (!base || *base<=0 || !lo || !hi || *lo<d.lo || *hi>d.hi || *lo>*hi || *hi-*lo>=65536)
            return reject(block,"expected positive radix and up to 65536 representable exponents");
        const auto low=std::to_string(*lo)+"LL", high=std::to_string(*hi)+"LL";
        auto current="static_cast<int64_t>("+x->cpp+")";
        if (x->sgn) current="("+current+" - (("+x->cpp+" & "+lit(1ULL<<(x->w-1))+
                             ") ? "+std::to_string(1ULL<<x->w)+"LL : 0LL))";
        return "      const auto _power=[](int64_t n) { return vsim_pow<32,32>("+lit(*base)+
               ",static_cast<uint32_t>(n),true,true) & "+lit(maskv(y->w))+"; };\n"
               "      int64_t _n="+current+";\n"
               "      if (_rand_enabled_"+x->cpp+") {\n"
               "        if (_rand_enabled_"+y->cpp+") _n=std::uniform_int_distribution<int64_t>("+low+","+high+")(_rng);\n"
               "        else {\n"
               "          unsigned seen=0;\n"
               "          for (int64_t i="+low+";i<="+high+";++i)\n"
               "            if (_power(i)=="+y->cpp+" && std::uniform_int_distribution<unsigned>(1,++seen)(_rng)==1) _n=i;\n"
               "          if (!seen) return false;\n"
               "        }\n      }\n"
               "      if (_n<"+low+" || _n>"+high+") return false;\n"
               "      const auto _result=_power(_n);\n"
               "      if (!_rand_enabled_"+y->cpp+" && "+y->cpp+"!=_result) return false;\n"
               "      if (_rand_enabled_"+x->cpp+") "+x->cpp+"=static_cast<"+stype(x->w)+">(static_cast<uint64_t>(_n) & "+lit(maskv(x->w))+");\n"
               "      if (_rand_enabled_"+y->cpp+") "+y->cpp+"=static_cast<"+stype(y->w)+">(_result);\n"
               "      return true;\n";
    }
