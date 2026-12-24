// Included inside the generator. Choose one lowering family per class.
// The selected consumer must still validate every companion block.
    enum class ScalarRelation { none, words, bits, guarded, power, chain, members, queues, shift, reduction, structure, bundle };
    static ScalarRelation scalar_relation(Cls* type) {
        for (auto* f:type->fields)
            for (auto* tag:lst(f->node,"Attributes"))
                if (tag->name()=="vfe.scalar_layout.1") return ScalarRelation::members;
                else if (tag->name()=="vfe.struct_value.1") return ScalarRelation::structure;
        for (auto* rule:lst(type->node,"Constraints"))
            for (auto* tag:lst(rule,"Attributes")) {
                if (tag->name()=="vfe.word_predicates.1") return ScalarRelation::words;
                if (tag->name()=="vfe.dist.bundle.1") return ScalarRelation::bundle;
                if (tag->name()=="vfe.reduction_pin.1") return ScalarRelation::reduction;
                if (tag->name()=="vfe.shift_limit.1") return ScalarRelation::shift;
                if (tag->name()=="vfe.queue_bounds.1") return ScalarRelation::queues;
                if (tag->name()=="vfe.solve_chain.1") return ScalarRelation::chain;
                if (tag->name()=="vfe.bit_predicate.1") return ScalarRelation::bits;
                if (tag->name()=="vfe.guarded_pin.1") return ScalarRelation::guarded;
                if (tag->name()=="vfe.bounded_power.1") return ScalarRelation::power;
            }
        return ScalarRelation::none;
    }

    // Factor pure hard predicates by declaration identity. Only necessary
    // bounds may prune a component. Evaluate its original expressions before
    // staging the next component, then recheck the entire assignment.
    std::string word_draw(Cls* type,Node* call) {
        auto reject=[&](Node* where,const std::string& why) {
            unsupported(where,"RAND_WORD: "+why);
            return std::string{};
        };
        if (type->base || !type->arr_fields.empty() || type->fields.empty() ||
            type->fields.size()!=lst(type->node,"Variables").size() || type->fields.size()>128)
            return reject(call,"expected a flat integral class");
        for (auto& c:classes_)
            if (c.get()!=type && class_assignable(c.get(),type)) return reject(call,"derived class");
        struct Domain {
            int64_t lo=0,hi=0;
            uint64_t mask=0,value=0;
            unsigned group=0;
        };
        std::map<Sig*,Domain> support;
        std::string locals,commit;
        for (auto* f:type->fields) {
            auto* v=f->node;
            if (f->vkind || f->static_prop || !v || !f->w || f->w>32 ||
                (v->object_type()!=OT::BitVar && v->object_type()!=OT::IntVar) ||
                (v->get_field_int("VpiRandType")!=1 && v->get_field_int("VpiRandType")!=2))
                return reject(v,"expected instance bit or int fields");
            if (v->get_field_int("VpiRandType")==1) continue;
            if (!v->get_field_bool("VpiIsRandomized")) return reject(v,"missing rand qualifier");
            auto& d=support[f];
            d.group=static_cast<unsigned>(support.size());
            d.lo=f->sgn ? -(1LL<<(f->w-1)) : 0;
            d.hi=f->sgn ? (1LL<<(f->w-1))-1 : maskv(f->w);
            locals+="      auto "+f->cpp+"=this->"+f->cpp+";\n";
            commit+="      this->"+f->cpp+"="+f->cpp+";\n";
        }
        if (support.empty()) return reject(call,"no randomized fields");
        auto field=[&](Node* node)->Sig* {
            if (!node || (node->object_type()!=OT::RefObj && node->object_type()!=OT::PartSelect)) return nullptr;
            auto* f=type->find_field(node->name());
            return f && ref1(node,"Actual_group")==f->node ? f:nullptr;
        };
        auto number=[&](Node* node)->std::optional<int64_t> {
            if (!node) return {};
            bool neg=node->object_type()==OT::Operation && node->get_field_int("VpiOpType")==V::VpiMinusOp;
            if (neg && lst(node,"Operands").size()==1) node=lst(node,"Operands")[0];
            if (!node || node->object_type()!=OT::Constant) return {};
            auto k=parse_const(node);
            if (!k.ok || k.fill || !k.w || k.w>32 || (!k.b4.empty() && k.b4[0])) return {};
            int64_t value=k.v();
            if (k.sgn && (value & (1LL<<(k.w-1)))) value-=1LL<<k.w;
            if (neg && (!k.sgn || value==-(1LL<<(k.w-1)))) return {};
            return neg ? -value:value;
        };
        auto code=[](Node* n) {return n && n->object_type()==OT::Operation ? n->get_field_int("VpiOpType") : int64_t{-1};};
        using Vars=std::set<Sig*>;
        unsigned budget=8192;
        std::function<bool(Node*,Vars&,unsigned)> valid=[&](Node* n,Vars& vars,unsigned depth) {
            if (!n || depth>28 || !budget) return false;
            --budget;
            if (auto* f=field(n)) {
                if (support.contains(f)) vars.insert(f);
                if (n->object_type()==OT::RefObj) return true;
                auto l=number(ref1(n,"Left_range")),r=number(ref1(n,"Right_range"));
                return l && r && *r>=0 && *l>=*r && *l<f->w;
            }
            if (n->object_type()==OT::Constant) {
                auto k=parse_const(n);
                return k.ok && k.w && k.w<=64 && !k.fill && (k.b4.empty() || !k.b4[0]);
            }
            if (n->object_type()!=OT::Operation) return false;
            const auto ops=lst(n,"Operands");
            size_t arity=2;
            switch (code(n)) {
                case V::VpiCastOp:
                    if (n->get_field_int("VpiSize")<1 || n->get_field_int("VpiSize")>64) return false;
                    [[fallthrough]];
                case V::VpiBitNegOp: case V::VpiNotOp: case V::VpiMinusOp: arity=1; break;
                case V::VpiConcatOp: if (ops.empty()) return false; arity=ops.size(); break;
                case V::VpiConditionOp: arity=3; break;
                case V::VpiPowerOp: if (ops.size()!=2 || !number(ops[1])) return false; break;
                case V::VpiModOp: case V::VpiDivOp:
                    if (ops.size()!=2 || number(ops[1]).value_or(0)==0) return false;
                    break;
                case V::VpiAddOp: case V::VpiSubOp: case V::VpiMultOp:
                case V::VpiEqOp: case V::VpiNeqOp: case V::VpiLtOp: case V::VpiLeOp: case V::VpiGtOp: case V::VpiGeOp:
                case V::VpiBitAndOp: case V::VpiBitOrOp: case V::VpiBitXorOp: case V::VpiLogAndOp: case V::VpiLogOrOp:
                case V::VpiLShiftOp: case V::VpiRShiftOp: case V::VpiArithRShiftOp: case V::VpiArithLShiftOp: break;
                default: return false;
            }
            if (ops.size()!=arity) return false;
            for (auto* child:ops) if (!valid(child,vars,depth+1)) return false;
            return true;
        };
        using Guards=std::vector<std::pair<Node*,bool>>;
        struct Term {Node* expr; Guards path; Vars guards,all;};
        std::vector<Term> terms;
        std::function<bool(Node*,Guards,Vars)> visit=[&](Node* n,Guards path,Vars guards) {
            if (!n || path.size()>12 || !budget) return false;
            if (n->object_type()==OT::ConstrIf || n->object_type()==OT::ConstrIfElse) {
                auto* condition=ref1(n,"Condition");
                if (!valid(condition,guards,0)) return false;
                path.emplace_back(condition,true);
                auto yes=lst(n,"Constraint_exprs"),no=lst(n,"Else_constraint_exprs");
                if (yes.empty() || (n->object_type()==OT::ConstrIfElse)!=!no.empty()) return false;
                for (auto* item:yes) if (!visit(item,path,guards)) return false;
                path.back().second=false;
                for (auto* item:no) if (!visit(item,path,guards)) return false;
                return true;
            }
            auto vars=guards;
            if (!valid(n,vars,0)) return false;
            if (!vars.empty()) {
                auto label=support.at(*vars.begin()).group;
                for (auto* f:vars) {
                    auto old=support.at(f).group;
                    if (old!=label) for (auto& [_,d]:support) if (d.group==old) d.group=label;
                }
            }
            terms.push_back({n,path,guards,vars});
            return true;
        };
        for (auto* rule:lst(type->node,"Constraints")) {
            auto tags=lst(rule,"Attributes");
            if (tags.size()!=1 || tags[0]->name()!="vfe.word_predicates.1" ||
                rule->get_field_int("VpiAllocScheme")!=2 || !rule->get_field_bool("VpiIsConstraintEnabled") ||
                lst(rule,"Constraint_items").empty()) return reject(rule,"unsupported companion");
            for (auto* n:lst(rule,"Constraint_items"))
                if (!visit(n,{},{})) return reject(n,"invalid or impure predicate");
        }
        // In a 32-bit unsigned nonzero test, an AND factor cannot
        // vanish. A disjunction of zero-filling shifts with the same
        // distance vanishes once that distance reaches the word width.
        std::function<Sig*(Node*)> distance=[&](Node* op)->Sig* {
            auto kind=code(op);
            if (kind<0) return nullptr;
            auto args=lst(op,"Operands");
            if (args.size()!=2) return nullptr;
            if (kind==V::VpiBitOrOp) {
                auto* left=distance(args[0]);
                return left && left==distance(args[1]) ? left:nullptr;
            }
            if (kind!=V::VpiLShiftOp && kind!=V::VpiRShiftOp && kind!=V::VpiArithRShiftOp) return nullptr;
            auto* a=field(args[0]);auto* b=field(args[1]);
            return a && b && support.contains(b) && !a->sgn && !b->sgn && a->w==32 &&
                args[0]->object_type()==OT::RefObj && args[1]->object_type()==OT::RefObj ? b:nullptr;
        };
        for (const auto& t:terms) {
            if (!t.path.empty() || code(t.expr)<0) continue;
            auto op=code(t.expr);
            auto args=lst(t.expr,"Operands");
            if (args.size()!=2) continue;
            auto val=number(args[1]);
            if (!val) continue;
            if (op==V::VpiGtOp && *val==0 && code(args[0])==V::VpiBitAndOp) {
                auto factors=lst(args[0],"Operands");
                // Restrict the other operand to word-sized XOR. A wider
                // operand can widen the shifts through expression context.
                for (size_t i=0;i<2;i++) if (auto* dist=distance(factors[i])) {
                    auto* other=factors[1-i];
                    if (code(other)!=V::VpiBitXorOp) continue;
                    auto pair=lst(other,"Operands");
                    if (field(pair[0]) && field(pair[1]))
                        support.at(dist).hi=std::min<int64_t>(31,support.at(dist).hi);
                }
            }
            auto* f=field(args[0]);
            if (!f || !support.contains(f)) continue;
            auto& d=support.at(f);
            if (op==V::VpiEqOp) {
                const bool part=args[0]->object_type()==OT::PartSelect;
                auto first=part ? *number(ref1(args[0],"Right_range")):0;
                auto last=part ? *number(ref1(args[0],"Left_range")):f->w-1;
                auto mask=maskv(last-first+1)<<first;
                auto bits=(uint64_t(*val)<<first)&mask;
                if ((d.value^bits)&d.mask&mask) return "      return false;\n";
                d.value|=bits;
                d.mask|=mask;
            } else if (args[0]->object_type()==OT::RefObj && args[1]->object_type()==OT::Constant &&
                       (f->sgn ? parse_const(args[1]).sgn : *val>=0)) {
                if (op==V::VpiGtOp) d.lo=std::max<int64_t>(d.lo,*val+1);
                if (op==V::VpiLtOp) d.hi=std::min<int64_t>(d.hi,*val-1);
            } else if (args[0]->object_type()==OT::RefObj && f->sgn &&
                       code(args[1])==V::VpiMinusOp && parse_const(lst(args[1],"Operands")[0]).sgn) {
                if (op==V::VpiGtOp) d.lo=std::max<int64_t>(d.lo,*val+1);
                if (op==V::VpiLtOp) d.hi=std::min<int64_t>(d.hi,*val-1);
            }
        }
        auto* saved=cur_cls_;
        auto* scope=cur_scope_;
        auto* fn=cur_fn_;
        cur_cls_=type;
        cur_scope_=type->node;
        cur_fn_=nullptr;
        auto expr=[&](Node* n) {auto s=self(n);return "(("+gen(n,s.w,s.s)+") != 0)";};
        std::map<unsigned,std::string> checks,draws,fixes;
        std::string audit;
        for (auto& t:terms) {
            std::string active="true";
            for (auto [cond,yes]:t.path) active+=" && "+std::string(yes?"":"!")+expr(cond);
            const auto group=t.all.empty() ? 0:support.at(*t.all.begin()).group;
            const auto legal=" && (!("+active+") || "+expr(t.expr)+")";
            checks[group]+=legal;
            audit+=legal;
            // A clause depending exclusively on frozen fields is a proof
            // of failure on its own, even in a much larger component.
            if (!t.all.empty()) {
                std::string fixed="true";
                for (auto* member:type->fields) if (t.all.contains(member))
                    fixed+=" && !_rand_enabled_"+member->cpp;
                locals+="      if ("+fixed+" && !(true"+legal+")) return false;\n";
            }
            // A conditional pin is safe to project when its guard has
            // no free bits. A random guard would change relative weights.
            if (t.path.empty() || code(t.expr)!=V::VpiEqOp ||
                !std::all_of(t.guards.begin(),t.guards.end(),[&](auto* f){return support.at(f).mask==maskv(f->w);})) continue;
            auto args=lst(t.expr,"Operands");
            auto* f=field(args[0]);auto value=number(args[1]);
            if (value && f && support.contains(f) && args[0]->object_type()==OT::RefObj &&
                !support.at(f).mask)
                fixes[group]+="          if (_rand_enabled_"+f->cpp+" && ("+active+")) "+f->cpp+"="+lit(uint64_t(*value)&maskv(f->w))+";\n";
        }
        cur_fn_=fn; cur_scope_=scope; cur_cls_=saved;
        for (auto* f:type->fields) if (support.contains(f)) {
            auto d=support.at(f);
            if (d.lo>d.hi) return "      return false;\n";
            auto mask=maskv(f->w);
            std::string value=lit(d.value);
            if (d.mask!=mask) {
                // A masked interval is sampled from the entire masked cube,
                // then checked against the original comparisons.
                auto random=d.mask ? "_rng()" : "std::uniform_int_distribution<int64_t>("+
                    std::to_string(d.lo)+"LL,"+std::to_string(d.hi)+"LL)(_rng)";
                value+=" | (uint64_t("+random+") & "+lit(mask^d.mask)+")";
            }
            draws[d.group]+="          if (_rand_enabled_"+f->cpp+") "+f->cpp+"="+value+";\n";
        }
        if (checks.contains(0)) locals+="      if (!(true"+checks[0]+")) return false;\n";
        for (auto& [group,sample]:draws) {
            // Exhaust small independent components in mixed radix. Repeated
            // frozen values have identical multiplicity at every legal rank.
            // Reservoir selection avoids materializing a solution vector.
            uint64_t count=1;
            std::string save,restore,chosen,decode,movable;
            for (auto* f:type->fields) if (support.contains(f) && support.at(f).group==group) {
                auto d=support.at(f);
                auto width=d.mask==maskv(f->w) ? 1ULL : uint64_t(d.hi-d.lo+1);
                if (width>1) movable+=" || _rand_enabled_"+f->cpp;
                if (count>4096 || (d.mask && d.mask!=maskv(f->w)) || width>4096/count) {
                    count=4097;
                    continue;
                }
                const auto name=f->cpp;
                const auto tmp="_chosen_"+name;
                chosen+="        auto "+tmp+"="+name+";\n";
                save+="            "+tmp+"="+name+";\n";
                restore+="        "+name+"="+tmp+";\n";
                auto value=d.mask ? lit(d.value) : "uint64_t("+std::to_string(d.lo)+"LL+int64_t((_index/"+
                    std::to_string(count)+"ULL)%"+std::to_string(width)+"ULL)) & "+lit(maskv(f->w));
                decode+="          if (_rand_enabled_"+name+") "+name+"="+value+";\n";
                count*=width;
            }
            if (count<=4096) {
                locals+="      {\n        unsigned _seen=0;\n"+chosen+
                        "        for (unsigned _index=0;_index<"+std::to_string(count)+";++_index) {\n"+
                        decode+fixes[group]+"          if (true"+checks[group]+
                        " && std::uniform_int_distribution<unsigned>(1,++_seen)(_rng)==1) {\n"+save+
                        "          }\n        }\n        if (!_seen) return false;\n"+restore+"      }\n";
                continue;
            }
            locals+="      {\n        for (unsigned _trial=0;;++_trial) {\n"+sample+fixes[group]+
              "          if (true"+checks[group]+") break;\n"
              "          if (!(false"+movable+")) return false;\n"
              "          if (_trial>=65535) { std::fprintf(stderr,\"VSIM_UNSUPPORTED %s:%u RAND_WORD_SEARCH: budget exhausted\\n\",\""+
              cstr(call->file)+"\","+std::to_string(call->line_no)+"u); _g_top->_record_task(true,true); return false; }\n"
              "        }\n      }\n";
        }
        return locals+"      if (!(true"+audit+")) return false;\n"+commit+"      return true;\n";
    }

    // Validate each table as an independent domain. Array-valued
    // operands read current state and contribute one ticket per element.
    std::string bundle_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at) {
            unsupported(at,"RAND_DIST_TABLE: expected independent signed int tables and state collections");
            return std::string{};
        };
        if (type->base || type->fields.size()+type->arr_fields.size()!=lst(type->node,"Variables").size())
            return reject(call);
        for (auto& entry:classes_)
            if (entry.get()!=type && class_assignable(entry.get(),type)) return reject(call);
        for (auto* v:lst(type->node,"Variables"))
            if (v->object_type()==OT::ArrayVar && v->get_field_int("VpiRandType")!=1)
                return reject(v);
        struct Table {
            Arr* source=nullptr;
            std::vector<std::array<int64_t,4>> bins;
            int64_t upper=INT32_MAX;
            Node* rule=nullptr;
        };
        std::unordered_map<Sig*,Table> tables;
        for (auto* b:lst(type->node,"Constraints")) {
            auto tags=lst(b,"Attributes");
            auto rows=lst(b,"Constraint_items");
            if (tags.size()!=1 || tags[0]->name()!="vfe.dist.bundle.1" || rows.empty() ||
                !b->get_field_bool("VpiIsConstraintEnabled") || b->get_field_int("VpiAllocScheme")!=2) return reject(b);
            for (auto* row:rows) {
                const bool bound=row->object_type()==OT::Operation;
                auto args=lst(row,bound?"Operands":"Tf_call_args");
                if (args.empty() || args[0]->object_type()!=OT::RefObj) return reject(row);
                auto* f=scalar_target(type,type,args[0]->name());
                if (!f || f->static_prop || !f->sgn || f->w!=32 || f->node->object_type()!=OT::IntVar ||
                    ref1(args[0],"Actual_group")!=f->node) return reject(row);
                auto& t=tables[f];
                if (bound) {
                    if (args.size()!=2 || row->get_field_int("VpiOpType")!=V::VpiLtOp) return reject(row);
                    auto limit=interval_bound(args[1]);
                    if (!limit) return reject(row);
                    t.upper=std::min(t.upper,*limit-1);
                    continue;
                }
                if (row->object_type()!=OT::SysFuncCall || (t.rule && t.rule!=b) || t.source) return reject(row);
                t.rule=b;
                if (row->name()=="vfe.dist.members") {
                    if (args.size()!=2 || !t.bins.empty() || args[1]->object_type()!=OT::RefObj) return reject(row);
                    auto* a=type->find_arr_field(args[1]->name());
                    auto* decl=ref1(args[1],"Actual_group");
                    if (!a || !decl || a->elem_cls || a->elem_is_str || a->elem_is_real || decl->parent!=type->node || decl->name()!=args[1]->name() ||
                        decl->object_type()!=OT::ArrayVar || a->static_prop || !a->esgn || a->ew!=32 ||
                        (a->akind!=0 && a->akind!=2) || !a->axes.empty() || !a->fixed_axes.empty()) return reject(row);
                    t.source=a;
                    continue;
                }
                bool shared=row->name()=="vfe.dist.range";
                if (args.size()!=4 || (!shared && row->name()!="vfe.dist.each")) return reject(row);
                auto lo=interval_bound(args[1],true),hi=interval_bound(args[2],true),mass=interval_bound(args[3]);
                if (!lo || !hi || !mass || *lo>*hi || *hi>INT32_MAX || *lo<INT32_MIN || *mass<0) return reject(row);
                for (auto p:t.bins) if (*lo<=p[1] && p[0]<=*hi) return reject(row);
                t.bins.push_back({*lo,*hi,*mass,shared});
            }
        }
        std::string check,sample,commit;
        for (auto* f:type->fields) {
            if (f->node->get_field_int("VpiRandType")==1) continue;
            if (!tables.contains(f) || !tables[f].rule) return reject(f->node);
            auto& t=tables.at(f);
            auto x=f->cpp,temp="_next_"+x,enabled="_rand_enabled_"+x;
            check+="      auto "+temp+"="+x+";\n";
            if (t.source) {
                if (t.upper!=INT32_MAX) return reject(t.rule);
                auto a=t.source->cpp;
                check+="      if ("+a+".empty() || (!"+enabled+" && std::find("+a+".begin(),"+a+".end(),"+x+")=="+a+".end())) return false;\n";
                sample+="      if ("+enabled+") "+temp+"="+a+"[std::uniform_int_distribution<size_t>(0,"+a+".size()-1)(_rng)];\n";
            } else {
                std::string bins,accept;
                for (auto [lo,hi,w,shared]:t.bins) {
                    if (!w || lo>t.upper) continue;
                    if (shared && hi>t.upper) return reject(t.rule);
                    auto l=std::to_string(lo)+"LL",h=std::to_string(std::min(hi,t.upper))+"LL";
                    bins+=(bins.empty()?"":std::string(","))+"{"+l+","+h+","+std::to_string(w)+"LL,"+(shared?"true":"false")+"}";
                    accept+=(accept.empty()?"":std::string(" || "))+"(_v>="+l+" && _v<="+h+")";
                }
                if (bins.empty()) return reject(t.rule);
                check+="      if (!"+enabled+") { auto _v=vsim_sext("+x+",32); if (!("+accept+")) return false; }\n";
                sample+="      if ("+enabled+") { int64_t _v=0;\n"
                        "        if (vsim_rt::draw_dist(_rng,{"+bins+"},_v)!=vsim_rt::DistStatus::selected) return false;\n"
                        "        "+temp+"=uint32_t(_v); }\n";
            }
            commit+="      if ("+enabled+") "+x+"="+temp+";\n";
        }
        return check+sample+commit+"      return true;\n";
    }

    // A single packed source determines all reduction outputs. Frozen
    // outputs constrain the source popcount, even if the source is frozen.
    std::string reduction_draw(Cls* type,Node* call) {
        auto reject=[&](const char* why)->std::string {
            unsupported(call,std::string("RAND_REDUCTION: ")+why);
            return {};
        };
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        if (!marked || type->base || !type->arr_fields.empty() ||
            type->fields.size()!=lst(type->node,"Variables").size())
            return reject("expected complete scalar class");
        auto field=[&](Node* n)->Sig* {
            if (!n || n->object_type()!=OT::RefObj) return nullptr;
            auto* f=type->find_field(n->name());
            if (!f || !f->node || f->node->object_type()!=OT::BitVar || ref1(n,"Actual_group")!=f->node ||
                !f->w || f->sgn || f->vkind || f->static_prop || f->node->get_field_bool("VpiSigned") ||
                !f->node->get_field_bool("VpiAutomatic") || !f->node->get_field_bool("VpiIsRandomized") ||
                f->node->get_field_int("VpiRandType")!=2 || f->node->get_field_bool("VpiConstantVariable"))
                return nullptr;
            return f;
        };
        Sig* source=nullptr;
        std::unordered_set<Sig*> outputs;
        std::string pins,commit;
        for (auto* rule:lst(type->node,"Constraints")) {
            auto tags=lst(rule,"Attributes"),items=lst(rule,"Constraint_items");
            if (tags.size()!=1 || tags[0]->name()!="vfe.reduction_pin.1" ||
                !rule->get_field_bool("VpiIsConstraintEnabled") || rule->get_field_int("VpiAllocScheme")!=2 ||
                items.size()!=1 || items[0]->object_type()!=OT::Operation ||
                items[0]->get_field_int("VpiOpType")!=V::VpiEqOp)
                return reject("expected enabled instance reduction equalities");
            auto eq=lst(items[0],"Operands");
            if (eq.size()!=2 || eq[1]->object_type()!=OT::Operation || lst(eq[1],"Operands").size()!=1)
                return reject("expected unary reduction");
            auto* out=field(eq[0]);
            auto* in=field(lst(eq[1],"Operands")[0]);
            if (!in || !out || in==out || out->w!=1 || (source && source!=in) || !outputs.insert(out).second)
                return reject("expected distinct one-bit outputs and one common unsigned rand bit source");
            source=in;
            std::string pin,result;
            switch (eq[1]->get_field_int("VpiOpType")) {
            case V::VpiUnaryAndOp: pin="_all"; result="_ones==_width"; break;
            case V::VpiUnaryOrOp:  pin="_any"; result="_ones!=0"; break;
            case V::VpiUnaryXorOp: pin="_odd"; result="_ones&1"; break;
            default: return reject("unsupported reduction operator");
            }
            pins+="      if (!_rand_enabled_"+out->cpp+") {\n"
                  "        if ("+pin+">=0 && "+pin+"!="+out->cpp+") return false;\n"
                  "        "+pin+"="+out->cpp+";\n      }\n";
            commit+="      if (_rand_enabled_"+out->cpp+") "+out->cpp+"=("+result+");\n";
        }
        if (!source || outputs.size()+1!=type->fields.size()) return reject("additional fields");
        const auto x=source->cpp;
        const bool wide=source->w>64;
        const std::string ones=wide ? "_v.popcnt()" : "std::popcount(uint64_t(_v))";
        const auto fill=wide ? std::string("for (auto& _word:_v.w) _word=_bits(); _v.norm();") :
                               "_v=_bits() & "+lit(maskv(source->w))+";";
        // Count feasible weights first. For a free source every parity class
        // is uniform after toggling bit zero. Only the two endpoints can be
        // excluded thereafter, so acceptance is at least 1/2 if feasible.
        return "      constexpr unsigned _width="+std::to_string(source->w)+";\n"
               "      int _all=-1,_any=-1,_odd=-1;\n"+pins+
               "      auto _accept=[&](unsigned n) {\n"
               "        return (_all<0 || _all==(n==_width)) && (_any<0 || _any==(n!=0)) &&\n"
               "               (_odd<0 || unsigned(_odd)==(n&1));\n      };\n"
               "      auto _v="+x+";\n"
               "      if (_rand_enabled_"+x+") {\n"
               "        unsigned _n=0;\n"
               "        while (_n<=_width && !_accept(_n)) ++_n;\n"
               "        if (_n>_width) return false;\n"
               "        auto _bits=[&]() -> uint64_t { return _all==1 ? ~0ULL : _any==0 ? 0ULL : _rng(); };\n"
               "        do {\n"
               "          "+fill+"\n"
               "          if (_odd>=0 && ("+ones+" & 1)!=unsigned(_odd)) "+
                          (wide ? "_v.w[0]" : "_v")+"^=1;\n"
               "        } while (!_accept("+ones+"));\n      }\n"
               "      const unsigned _ones="+ones+";\n"
               "      if (!_accept(_ones)) return false;\n"
               "      if (_rand_enabled_"+x+") "+x+"=_v;\n"+commit+"      return true;\n";
    }

    // A validated shift limit describes all values in [0, 2^size).
    // The guard is false at size >=64. Never evaluate a C++ shift by 64.
    struct ShiftFields { Sig* value; Sig* count; };
    std::unordered_map<Cls*,ShiftFields> shifts_;
    bool prepare_shift(Cls* type,Node* call) {
        if (shifts_.contains(type)) return true;
        auto reject=[&](const char* why) {
            unsupported(call,std::string("RAND_SHIFT_LIMIT: ")+why);
            return false;
        };
        bool marked=false;
        for (auto* a:lst(type->node,"Attributes"))
            if (a->name()=="vfe.random_fields" && a->get_field_string("VpiValue")=="1") marked=true;
        auto rules=lst(type->node,"Constraints");
        if (!marked || rules.size()!=1 || type->fields.size()!=2 ||
            type->fields.size()+type->arr_fields.size()!=lst(type->node,"Variables").size() ||
            lst(rules[0],"Attributes").size()!=1 || !rules[0]->get_field_bool("VpiIsConstraintEnabled") ||
            rules[0]->get_field_int("VpiAllocScheme")!=2)
            return reject("expected one instance rule, unsigned value and state count");
        for (auto* f:lst(type->node,"Variables"))
            if (f->object_type()==OT::ArrayVar && f->get_field_int("VpiRandType")!=1)
                return reject("additional random array");
        auto items=lst(rules[0],"Constraint_items");
        if (items.size()!=1 || items[0]->object_type()!=OT::ConstrIf ||
            !lst(items[0],"Else_constraint_exprs").empty()) return reject("expected guarded bound");
        auto binary=[](Node* n,int op) {
            return n && n->object_type()==OT::Operation && n->get_field_int("VpiOpType")==op &&
                   lst(n,"Operands").size()==2;
        };
        auto literal=[&](Node* n,unsigned width,uint64_t value) {
            if (!n || n->object_type()!=OT::Constant) return false;
            auto k=parse_const(n);
            return k.ok && k.w==width && k.v()==value && !k.fill && (k.b4.empty() || !k.b4[0]);
        };
        auto field=[&](Node* node,bool extend)->Sig* {
            if (extend && binary(node,V::VpiConcatOp)) {
                auto pair=lst(node,"Operands");
                if (!literal(pair[0],32,0)) return nullptr;
                node=pair[1];
            }
            if (!node || node->object_type()!=OT::RefObj) return nullptr;
            auto* f=type->find_field(node->name());
            if (!f || !f->node || ref1(node,"Actual_group")!=f->node || f->vkind || f->static_prop ||
                !integral_leaf(f->node) || !f->w || f->w>64 || f->sgn || f->node->get_field_bool("VpiSigned") ||
                !f->node->get_field_bool("VpiAutomatic")) return nullptr;
            return f;
        };
        auto* guard=ref1(items[0],"Condition");
        auto rows=lst(items[0],"Constraint_exprs");
        if (!binary(guard,V::VpiGtOp) || rows.size()!=1 || !binary(rows[0],V::VpiLtOp))
            return reject("expected strict guard and bound");
        auto test=lst(guard,"Operands"),limit=lst(rows[0],"Operands");
        if ((!literal(test[0],32,64) && !literal(test[0],64,64)) || !binary(limit[1],V::VpiLShiftOp))
            return reject("expected a 64-bit shift domain");
        auto shift=lst(limit[1],"Operands");
        auto* count=field(test[1],true);
        auto* value=field(limit[0],true);
        if (!count || count!=field(shift[1],false) || count->w!=32 || count->node->get_field_int("VpiRandType")!=1 ||
            !literal(shift[0],64,1) || !value || value->node->get_field_int("VpiRandType")!=2 ||
            !value->node->get_field_bool("VpiIsRandomized") || value->node->get_field_bool("VpiConstantVariable"))
            return reject("expected unsigned target through 64 bits and a common unsigned state count");
        shifts_[type]={value,count};
        return true;
    }

    // All enabled handles must refer to validated leaf types without
    // callbacks. Stage candidates by object identity before publishing.
    // Alias hits consume no extra random bits. Use the caller's stream.
    bool prepare_shift_tree(Cls* type,Node* call,bool leaf) {
        if (ref1(call,"With") || (call->name()=="randomize" && !lst(call,"Tf_call_args").empty())) {
            unsupported(call,"RAND_SHIFT_LIMIT: inline or partial activation");
            return false;
        }
        if (scalar_draws_.contains(type)) return true;
        auto plain=[&](Cls* c) {
            if (c->is_interface || c->find_method("randomize") || c->find_method("pre_randomize") ||
                c->find_method("post_randomize")) return false;
            for (auto* base=c->base;base;base=base->base)
                if (!lst(base->node,"Variables").empty() || !lst(base->node,"Constraints").empty()) return false;
            for (auto& other:classes_)
                if (other.get()!=c && class_assignable(other.get(),c)) return false;
            return true;
        };
        if (!plain(type)) {
            unsupported(call,"RAND_SHIFT_LIMIT: polymorphism, callback or inherited state");
            return false;
        }
        std::string draw;
        if (leaf) {
            if (!prepare_shift(type,call)) return false;
            auto name=shifts_.at(type).value->cpp;
            draw="      uint64_t _candidate;\n"
                 "      if (!_choose_shift(_rng,_candidate)) return false;\n"
                 "      "+name+"=static_cast<decltype("+name+")>(_candidate);\n";
        } else {
            auto* child=type->fields.front()->cls;
            if (!child || child==type || !lst(type->node,"Constraints").empty() ||
                type->fields.size()!=lst(type->node,"Variables").size()) {
                unsupported(call,"RAND_SHIFT_LIMIT: expected independent handles");
                return false;
            }
            if (!prepare_shift_tree(child,call,true)) return false;
            auto name=shifts_.at(child).value->cpp;
            draw="      std::map<"+child->cpp+"*,uint64_t> _pending;\n";
            for (auto* f:type->fields) {
                if (f->cls!=child || f->vkind!=3 || f->static_prop || f->node->get_field_int("VpiRandType")!=2) {
                    unsupported(call,"RAND_SHIFT_LIMIT: expected a homogeneous group of random handles");
                    return false;
                }
                draw+="      if (_rand_enabled_"+f->cpp+" && "+f->cpp+") {\n"
                      "        auto [_slot,_fresh]=_pending.emplace("+f->cpp+".get(),0);\n"
                      "        if (_fresh && !"+f->cpp+"->_choose_shift(_rng,_slot->second)) return false;\n"
                      "      }\n";
            }
            draw+="      for (auto [_item,_v]:_pending) _item->"+name+"=static_cast<decltype(_item->"+name+")>(_v);\n";
        }
        scalar_draws_[type]=draw+"      return true;\n";
        for (auto* c=type;c;c=c->base) random_classes_.insert(c);
        return true;
    }

    static std::string shift_members(ShiftFields pair) {
        auto name=pair.value->cpp;
        auto width=std::to_string(pair.value->w);
        return "    bool _shift_enabled=true;\n"
               "    unsigned _rules() const { return _shift_enabled; }\n"
               "    void _set_rule(unsigned,bool on) { _shift_enabled=on; }\n"
               "    bool _choose_shift(std::mt19937_64& _source,uint64_t& _candidate) const {\n"
               "      const auto _size=static_cast<uint64_t>("+pair.count->cpp+");\n"
               "      const auto _mask=(_shift_enabled && _size<"+width+"u) ? (1ULL<<_size)-1 : "+lit(maskv(pair.value->w))+";\n"
               "      _candidate=_rand_enabled_"+name+" ? (_source() & _mask) : static_cast<uint64_t>("+name+");\n"
               "      return !_shift_enabled || _size>=64 || _candidate<(1ULL<<_size);\n"
               "    }\n";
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

    // Read-only queues restrict a signed scalar through a conjunction
    // over live indices. A bit guard partitions the legal joint domain
    // into at most two intervals, with empty loops contributing true.
    std::string queue_bounds_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at,const std::string& why) {
            unsupported(at,"RAND_QUEUE_BOUNDS: "+why);
            return std::string{};
        };
        auto blocks=lst(type->node,"Constraints");
        if (type->base || blocks.size()!=1 || type->arr_fields.empty() ||
            lst(type->node,"Variables").size()!=type->fields.size()+type->arr_fields.size())
            return reject(call,"expected a concrete class with one rule");
        for (auto& c:classes_)
            if (c.get()!=type && class_assignable(c.get(),type)) return reject(call,"polymorphic class");
        Sig *value=nullptr,*bit=nullptr;
        for (auto* f:type->fields) {
            if (f->static_prop || f->vkind || !f->node->get_field_bool("VpiIsRandomized") ||
                f->node->get_field_int("VpiRandType")!=2 || f->node->get_field_bool("VpiConstantVariable"))
                return reject(f->node,"expected mutable rand fields");
            if (!value && f->sgn && f->w==32 && f->node->object_type()==OT::IntVar) value=f;
            else if (!bit && !f->sgn && f->w==1 && f->node->object_type()==OT::BitVar) bit=f;
            else return reject(f->node,"expected signed int and optional bit");
        }
        for (auto* v:lst(type->node,"Variables")) if (v->object_type()==OT::ArrayVar) {
            auto* a=type->find_arr_field(v->name());
            auto leaf=lst(v,"Variables");
            if (v->get_field_int("VpiRandType")!=1 || !a || a->static_prop || a->akind!=2 ||
                !a->axes.empty() || a->ew!=32 || !a->esgn || leaf.size()!=1 ||
                leaf[0]->object_type()!=OT::IntVar) return reject(v,"expected state queue of int");
        }
        auto* block=blocks.front();
        if (!value || lst(block,"Attributes").size()!=1 || !block->get_field_bool("VpiIsConstraintEnabled"))
            return reject(block,"missing int field or inactive rule");
        std::string code;
        bool loop_seen=false;
        unsigned budget=256;
        auto visit=[&](auto&& self,Node* owner,const char* list,Node* binder,Node* array,unsigned depth)->bool {
            auto items=lst(owner,list);
            if (depth>10 || items.empty()) return false;
            for (auto* n:items) {
                if (!n || !budget) return false;
                --budget;
                if (!binder && (n->object_type()==OT::ConstrIf || n->object_type()==OT::ConstrIfElse)) {
                    auto* guard=ref1(n,"Condition");
                    if (!bit || !guard || guard->object_type()!=OT::Operation ||
                        guard->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
                    auto args=lst(guard,"Operands");
                    if (args.size()!=2 || relation_field(type,args[0],true)!=bit) return false;
                    auto k=interval_bound(args[1]);
                    if (!k || *k>1) return false;
                    code+="        if (_sel=="+std::to_string(*k)+") {\n";
                    if (!self(self,n,"Constraint_exprs",nullptr,nullptr,depth+1)) return false;
                    if (n->object_type()==OT::ConstrIfElse) {
                        code+="        } else {\n";
                        if (!self(self,n,"Else_constraint_exprs",nullptr,nullptr,depth+1)) return false;
                    }
                    code+="        }\n";
                    continue;
                }
                if (!binder && n->object_type()==OT::ConstrForeach) {
                    auto vars=lst(n,"VpiLoopVars");
                    auto* ref=ref1(n,"Variable");
                    auto* decl=ref1(ref,"Actual_group");
                    if (!ref || !decl || ref->object_type()!=OT::RefObj || decl->parent!=type->node ||
                        decl->object_type()!=OT::ArrayVar || ref->name()!=decl->name() ||
                        vars.size()!=1 || !vars[0] || vars[0]->object_type()!=OT::IntVar) return false;
                    auto* q=type->find_arr_field(decl->name());
                    if (!q) return false;
                    loop_seen=true;
                    code+="        for (int64_t _i=0;_i<static_cast<int64_t>("+q->cpp+".size());++_i) {\n";
                    if (!self(self,n,"Constraint_exprs",vars[0],decl,depth+1)) return false;
                    code+="        }\n";
                    continue;
                }
                auto pair=lst(n,"Operands");
                auto kind=n->get_field_int("VpiOpType");
                if (n->object_type()!=OT::Operation || pair.size()!=2 || !pair[0] ||
                    (kind!=V::VpiLtOp && kind!=V::VpiGtOp)) return false;
                auto index=[&](Node* x) {
                    return binder && x && x->object_type()==OT::RefObj && x->name()==binder->name() &&
                           ref1(x,"Actual_group")==binder;
                };
                std::string rhs;
                if (index(pair[1])) rhs="_i";
                else if (auto k=interval_bound(pair[1],true)) rhs="("+std::to_string(*k)+"LL)";
                else return false;
                if (relation_field(type,pair[0],true)==value) {
                    if (kind==V::VpiLtOp) code+="        _hi=std::min<int64_t>(_hi,"+rhs+"-1);\n";
                    else code+="        _lo=std::max<int64_t>(_lo,"+rhs+"+1);\n";
                } else {
                    if (!array || pair[0]->object_type()!=OT::BitSelect || ref1(pair[0],"Actual_group")!=array ||
                        pair[0]->name()!=array->name() || !index(ref1(pair[0],"VpiIndex"))) return false;
                    code+="        if (!(vsim_sext("+type->find_arr_field(array->name())->cpp+"[_i],32)"+
                          (kind==V::VpiLtOp?" < ":" > ")+rhs+")) return false;\n";
                }
            }
            return true;
        };
        if (!visit(visit,block,"Constraint_items",nullptr,nullptr,0) || !loop_seen)
            return reject(block,"invalid queue binding or comparator");
        std::string enabled=bit ? "_rand_enabled_"+bit->cpp : "false";
        std::string current=bit ? bit->cpp : "0";
        std::string publish=bit ? "      if ("+enabled+") "+current+"=static_cast<uint8_t>(_sel);\n" : "";
        const auto x=value->cpp;
        return "      const auto _bounds=[&](unsigned _sel,int64_t& _lo,int64_t& _hi) {\n"
               "        if (!"+enabled+" && _sel!="+current+") return false;\n"
               "        if (!_rand_enabled_"+x+") _lo=_hi=vsim_sext("+x+",32);\n"+code+
               "        return _lo<=_hi;\n"
               "      };\n"
               "      int64_t _lower[2]={-2147483648LL,-2147483648LL},_upper[2]={2147483647LL,2147483647LL};\n"
               "      uint64_t _count[2]={};\n"
               "      for (unsigned _s=0;_s<2;++_s) if (_bounds(_s,_lower[_s],_upper[_s]))\n"
               "        _count[_s]=static_cast<uint64_t>(_upper[_s]-_lower[_s]+1);\n"
               "      const auto _total=_count[0]+_count[1];\n"
               "      if (!_total) return false;\n"
               "      const auto _rank=std::uniform_int_distribution<uint64_t>(0,_total-1)(_rng);\n"
               "      unsigned _sel=_rank>=_count[0];\n"
               "      int64_t _v=_lower[_sel]+static_cast<int64_t>(_rank-(_sel?_count[0]:0));\n"
               "      int64_t _a=_v,_b=_v;\n"
               "      if (!_bounds(_sel,_a,_b)) return false;\n"+publish+
               "      if (_rand_enabled_"+x+") "+x+"=static_cast<uint32_t>(_v);\n"
               "      return true;\n";
    }

    // One aggregate has one backing value. Randomize a private copy,
    // respecting unpacked member qualifiers, then publish exactly once.
    // A packed union's views must never be drawn independently.
    // A whole unqualified structure inherits the enclosing field's
    // activity. Sample nested enum leaves by declaration, never by mask.
    std::string struct_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at) {
            unsupported(at,"RAND_STRUCT_VALUE: expected independent integral fields and plain structures");
            return std::string{};
        };
        if (type->base || !type->arr_fields.empty() || !lst(type->node,"Constraints").empty() ||
            type->fields.size()!=lst(type->node,"Variables").size()) return reject(call);
        for (auto& cls:classes_)
            if (cls.get()!=type && class_assignable(cls.get(),type)) return reject(call);
        std::string code;
        for (auto* f:type->fields) {
            auto* node=f->node;
            if (node->get_field_int("VpiRandType")==1) continue;
            if (f->static_prop || f->vkind || !f->w || node->get_field_int("VpiRandType")!=2 ||
                !node->get_field_bool("VpiIsRandomized") || !node->get_field_bool("VpiAutomatic") ||
                node->get_field_bool("VpiConstantVariable")) return reject(node);
            auto* ts=unwrap_ts(ref1(node,"Typespec"));
            if (!ts || ts_width(ts)!=f->w) return reject(node);
            if (ts->object_type()==OT::StructTypespec) {
                auto tags=lst(node,"Attributes");
                if (tags.size()!=1 || tags[0]->name()!="vfe.struct_value.1" ||
                    node->object_type()!=OT::StructVar) return reject(node);
            }
            code+="      if (_rand_enabled_"+f->cpp+") {\n        auto _word="+f->cpp+";\n";
            auto put=[&](unsigned offset,unsigned width,std::string value) {
                auto lo=std::to_string(offset);
                if (f->w>64)
                    code+="        _word=_word.put_bits("+lo+","+std::to_string(width)+","+value+");\n";
                else
                    code+="        _word=static_cast<"+stype(f->w)+">(uint64_t(_word) | (("+value+" & "+
                        lit(maskv(width))+") << "+lo+"));\n";
            };
            if (f->w<=64) code+="        _word=0;\n";
            std::function<bool(Node*,unsigned,unsigned,unsigned)> emit =
                [&](Node* t,unsigned lo,unsigned width,unsigned depth) {
                if (!t || !width || depth>10) return false;
                switch (t->object_type()) {
                case OT::StructTypespec: {
                    std::set<std::string> names;
                    unsigned high=width;
                    for (auto* m:lst(t,"Members")) {
                        if (!m || !names.insert(m->name()).second || m->get_field_bool("VpiRandType")) return false;
                        auto* child=unwrap_ts(ref1(m,"Typespec"));
                        auto w=ts_width(child);
                        if (!child || w<1 || w>high) return false;
                        high-=unsigned(w);
                        if (!emit(child,lo+high,unsigned(w),depth+1)) return false;
                    }
                    return high==0;
                }
                case OT::EnumTypespec: {
                    if (width>32) return false;
                    auto labels=lst(t,"Enum_consts");
                    if (labels.empty()) return false;
                    std::string values;
                    std::set<uint64_t> seen;
                    for (auto* label:labels) {
                        auto value=enum_number(label,width,ts_signed(t));
                        if (!value || !seen.insert(uint64_t(*value)&maskv(width)).second) return false;
                        values+=(values.empty() ? "" : ",")+lit(uint64_t(*value)&maskv(width));
                    }
                    put(lo,width,"std::array<uint64_t,"+std::to_string(labels.size())+">{"+values+
                        "}[std::uniform_int_distribution<unsigned>(0,"+std::to_string(labels.size()-1)+")(_rng)]");
                    return true;
                }
                case OT::BitTypespec: case OT::LogicTypespec: case OT::IntTypespec: case OT::LongIntTypespec:
                    for (unsigned i=0;i<width;i+=64) put(lo+i,std::min(64u,width-i),"_rng()");
                    return true;
                default: return false;
                }
            };
            if (!emit(ts,0,f->w,0)) return reject(node);
            code+="        "+f->cpp+"=_word;\n      }\n";
        }
        return code+"      return true;\n";
    }

    std::string member_draw(Cls* type,Node* call) {
        auto reject=[&](Node* at,const std::string& reason) {
            unsupported(at,"RAND_MEMBER_DOMAIN: "+reason);
            return std::string{};
        };
        if (type->base || !type->arr_fields.empty() || type->fields.size()!=1 ||
            lst(type->node,"Variables").size()!=1) return reject(call,"expected a single aggregate");
        for (auto& cls:classes_)
            if (cls.get()!=type && class_assignable(cls.get(),type)) return reject(call,"polymorphic class");
        auto* f=type->fields.front();
        auto* ts=unwrap_ts(ref1(f->node,"Typespec"));
        if (!ts || f->static_prop || f->vkind || !f->w || ts_width(ts)!=f->w ||
            f->node->get_field_int("VpiRandType")!=2 || !f->node->get_field_bool("VpiIsRandomized") ||
            f->node->get_field_bool("VpiConstantVariable")) return reject(call,"invalid random storage");
        const bool packed=ts->get_field_bool("VpiPacked");
        const bool overlay=ts->object_type()==OT::UnionTypespec;
        if (overlay ? !packed || ts->get_field_bool("VpiTagged") || f->node->object_type()!=OT::UnionVar :
            ts->object_type()!=OT::StructTypespec || f->node->object_type()!=OT::StructVar)
            return reject(call,"expected struct or untagged packed union");
        auto enabled="_rand_enabled_"+f->cpp;
        std::string code="      auto _pending="+f->cpp+";\n";
        auto put=[&](unsigned lo,unsigned w,const std::string& value) {
            auto shift=std::to_string(lo);
            if (f->w>64)
                return "_pending=_pending.put_bits("+shift+","+std::to_string(w)+","+value+");";
            auto mask=lit(maskv(w)<<lo);
            return "_pending=static_cast<"+stype(f->w)+">((static_cast<uint64_t>(_pending) & ~"+mask+
                   ") | ((static_cast<uint64_t>("+value+") << "+shift+") & "+mask+"));";
        };
        auto draw=[&](unsigned lo,unsigned width) {
            for (unsigned i=0;i<width;i+=64)
                code+="      if ("+enabled+") "+put(lo+i,std::min(64u,width-i),"_rng()")+"\n";
        };
        std::vector<std::pair<unsigned,unsigned>> writable;
        if (packed) writable.emplace_back(0,f->w);
        auto members=lst(ts,"Members");
        std::set<std::string> names;
        unsigned high=f->w;
        for (auto* member:members) {
            if (!member || !names.emplace(member->name()).second) return reject(call,"invalid member list");
            auto* spec=unwrap_ts(ref1(member,"Typespec"));
            auto w=ts_width(spec);
            if (!spec || w<1 || w>high || (overlay && w!=high) ||
                (spec->object_type()!=OT::BitTypespec && spec->object_type()!=OT::LogicTypespec &&
                 spec->object_type()!=OT::IntTypespec && !(packed && spec->get_field_bool("VpiPacked") &&
                 (spec->object_type()==OT::StructTypespec || spec->object_type()==OT::UnionTypespec))))
                return reject(member,"unsupported member layout");
            if (!overlay) high-=static_cast<unsigned>(w);
            if (!packed && member->get_field_bool("VpiRandType")) writable.emplace_back(high,high+static_cast<unsigned>(w));
        }
        if (members.empty() || (!overlay && high)) return reject(call,"incomplete member layout");
        std::vector<std::pair<unsigned,unsigned>> assigned;
        auto literal=[this](Node* node)->std::optional<uint64_t> {
            if (!node || node->object_type()!=OT::Constant) return {};
            const auto k=parse_const(node);
            if (!k.ok || !k.w || k.w>32 || k.fill || (!k.b4.empty() && k.b4[0]) ||
                (k.sgn && (k.v() & (1ULL<<(k.w-1))))) return {};
            return k.v();
        };
        for (auto* block:lst(type->node,"Constraints")) {
            auto tags=lst(block,"Attributes");
            if (tags.size()!=1 || tags[0]->name()!="vfe.member_domains.1" ||
                !block->get_field_bool("VpiIsConstraintEnabled") || lst(block,"Constraint_items").empty())
                return reject(block,"unsupported companion block");
            for (auto* op:lst(block,"Constraint_items")) {
                if (!op || op->object_type()!=OT::Operation) return reject(block,"missing predicate");
                auto args=lst(op,"Operands");
                auto kind=op->get_field_int("VpiOpType");
                if (args.size()<2 || !args[0] || args[0]->object_type()!=OT::HierPath ||
                    (kind!=V::VpiInsideOp && (kind!=V::VpiEqOp || args.size()!=2)))
                    return reject(op,"expected membership or equality");
                auto path=lst(args[0],"Path_elems");
                unsigned lo=0,w=0;
                bool sign=false;
                if (path.size()!=2 || !path[0] || !path[1] || path[0]->object_type()!=OT::RefObj ||
                    path[0]->name()!=f->sv_name || ref1(path[0],"Actual_group")!=f->node ||
                    !struct_slice(ts,path.subspan(1),lo,w,sign) || !w || lo+w>f->w)
                    return reject(op,"unresolved member path");
                auto it=std::find_if(members.begin(),members.end(),[&](auto* a){return a->name()==path[1]->name();});
                if (it==members.end()) return reject(op,"missing member");
                auto* m=*it;
                if (path[1]->object_type()==OT::PartSelect) {
                    auto* spec=unwrap_ts(ref1(m,"Typespec"));
                    auto ranges=lst(spec,"Ranges");
                    auto left=literal(ref1(path[1],"Left_range")),right=literal(ref1(path[1],"Right_range"));
                    if (!left || !right || *right>*left || *left>=w || ranges.size()!=1 ||
                        !path[1]->get_field_bool("VpiConstantSelect") ||
                        literal(ref1(ranges.front(),"Left_expr"))!=w-1 || literal(ref1(ranges.front(),"Right_expr"))!=0)
                        return reject(op,"expected descending zero-based member slice");
                    lo+=static_cast<unsigned>(*right);
                    w=static_cast<unsigned>(*left-*right+1);
                    sign=false;
                } else if (path[1]->object_type()!=OT::RefObj) return reject(op,"invalid member reference");
                if (w>64) return reject(op,"member wider than 64 bits");
                for (auto [a,b]:assigned) if (a<lo+w && lo<b) return reject(op,"overlapping member constraints");
                assigned.emplace_back(lo,lo+w);
                std::string test,pick;
                const auto max=maskv(w-sign);
                if (args.size()==2 && args[1] && args[1]->object_type()==OT::Range && kind==V::VpiInsideOp) {
                    auto l=literal(ref1(args[1],"Left_expr")),h=literal(ref1(args[1],"Right_expr"));
                    if (!l || !h || *l>*h || *h>max) return reject(op,"unrepresentable interval");
                    test="_value>="+lit(*l)+" && _value<="+lit(*h);
                    pick="std::uniform_int_distribution<uint64_t>("+lit(*l)+","+lit(*h)+")(_rng)";
                } else {
                    std::set<uint64_t> items;
                    for (auto* arg:args.subspan(1)) {
                        auto k=literal(arg);
                        if (!k || *k>max) return reject(op,"unrepresentable member set");
                        items.insert(*k);
                    }
                    std::string values;
                    for (auto k:items) {
                        if (!test.empty()) { test+=" || "; values+=","; }
                        test+="_value=="+lit(k);
                        values+=lit(k);
                    }
                    pick=items.size()==1 ? values : "std::array<uint64_t,"+std::to_string(items.size())+">{"+
                        values+"}[std::uniform_int_distribution<unsigned>(0,"+std::to_string(items.size()-1)+")(_rng)]";
                }
                code+="      {\n";
                if (packed || m->get_field_bool("VpiRandType"))
                    code+="        if ("+enabled+") "+put(lo,w,pick)+"\n";
                code+="        const auto _value="+slice_read("_pending",f->w,std::to_string(lo),w)+";\n"
                      "        if (!("+test+")) return false;\n      }\n";
            }
        }
        // Fill only unconstrained bits. A rejected state predicate or
        // a fully pinned member must not consume a second full-width draw.
        std::sort(assigned.begin(),assigned.end());
        for (auto [start,end]:writable) {
            for (auto [a,b]:assigned) {
                if (b<=start) continue;
                if (a>=end) break;
                if (a>start) draw(start,a-start);
                start=b;
            }
            if (start<end) draw(start,end-start);
        }
        return code+"      if ("+enabled+") "+f->cpp+"=_pending;\n      return true;\n";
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
