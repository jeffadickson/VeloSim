// A solve-before projection chooses a weighted scalar first, then a
// feasible bounded key. Dependent flags and signed upper-bounded leaves
// cannot multiply the weight of the first scalar by their model count.
    static bool ordered_block(Node* block, bool pins=false) {
        if (!block || block->object_type()!=OT::Constraint || !block->get_field_bool("VpiIsConstraintEnabled")) return false;
        auto tags=lst(block,"Attributes");
        return tags.size()==1 && tags[0]->name()==(pins ? "vfe.ordered_dist.2" : "vfe.ordered_dist.1");
    }
    static std::optional<int64_t> ordered_literal(Node* n) {
        if (auto v=interval_bound(n)) return v;
        if (!n || n->object_type()!=OT::Constant || n->get_field_int("VpiSize")!=32) return {};
        auto text=n->get_field_string("VpiValue");
        if (!text.starts_with("UINT:")) return {};
        int32_t x=0;
        auto end=text.data()+text.size();
        auto r=std::from_chars(text.data()+5,end,x);
        if (r.ec!=std::errc{} || r.ptr!=end || x<0) return {};
        return x;
    }
    std::string ordered_draw(Cls* c,const Domains& d) {
        auto fail=[&](std::string why) {
            unsupported(d.invocation,"RAND_ORDERED: "+why);
            return std::string{};
        };
        if (c->base || c->find_method("pre_randomize") || d.handles || !d.wide.empty() ||
            d.arrays.size()>1 || d.address || d.distributed || !d.order.empty()) return fail("unsupported dependent domains");
        std::map<Sig*,RandDomain> limits;
        for (auto* f:c->fields) {
            if (f->node->get_field_int("VpiRandType")==1) continue;
            if (f->static_prop || f->vkind || f->node->get_field_int("VpiRandType")!=2 ||
                !((f->w==1 && !f->sgn) || (f->w==32 && f->sgn)) || enum_type(f))
                return fail("expected signed int or bit");
            limits.emplace(f,integral_domain(f->w,f->sgn));
        }
        auto field=[&](Node* n)->Sig* {
            if (!n || n->object_type()!=OT::RefObj || ref1(n,"Actual_group")) return nullptr;
            auto* f=c->find_field(n->name());
            return limits.contains(f) ? f : nullptr;
        };
        auto* array=d.arrays.empty() ? nullptr : d.arrays.begin()->first;
        if (array && (array->akind!=0 || array->ew!=32 || !array->esgn || !array->axes.empty() ||
            array->fixed_axes.size()>1 || array->depth<1 || array->depth>256)) return fail("expected fixed int vector");
        Sig *first=nullptr,*second=nullptr;
        Node* dist=nullptr;
        std::vector<Node*> relations,guards;
        std::set<int64_t> members,indices;
        for (auto* block:lst(c->node,"Constraints")) {
            if (!ordered_block(block)) return fail("mixed constraint contracts");
            for (auto* node:lst(block,"Constraint_items")) {
                if (!node) return fail("missing operand");
                switch (node->object_type()) {
                    case OT::Distribution:
                        if (dist || node->get_field_bool("VpiSoft")) return fail("expected one hard distribution");
                        dist=node;
                        break;
                    case OT::ConstraintOrdering: {
                        auto x=lst(node,"Solve_befores"),y=lst(node,"Solve_afters");
                        if (first || x.size()!=1 || y.size()!=1 || !(first=field(x[0])) || !(second=field(y[0])) ||
                            first==second || first->w!=32 || second->w!=32) return fail("expected one ordered int pair");
                        break;
                    }
                    case OT::SoftDisable:
                        if (!field(ref1(node,"Expr"))) return fail("unknown disabled soft field");
                        break;
                    case OT::ConstrIf: case OT::ConstrIfElse: guards.push_back(node);break;
                    case OT::ConstrForeach: {
                        auto* ref=ref1(node,"Variable");
                        auto vars=lst(node,"VpiLoopVars"),terms=lst(node,"Constraint_exprs");
                        if (!array || !ref || ref->name()!=array->sv_name || !members.empty() || terms.size()!=1 ||
                            vars.size()!=1 || terms[0]->get_field_int("VpiOpType")!=V::VpiInsideOp)
                            return fail("expected one foreach inside set");
                        auto args=lst(terms[0],"Operands");
                        if (args.size()<2 || args[0]->object_type()!=OT::BitSelect || args[0]->name()!=ref->name() ||
                            !ref1(args[0],"VpiIndex") || ref1(ref1(args[0],"VpiIndex"),"Actual_group")!=vars[0]) return fail("wrong foreach index");
                        for (auto* item:args.subspan(1)) {
                            auto value=ordered_literal(item);
                            if (!value) return fail("expected decimal membership element");
                            members.insert(*value);
                        }
                        break;
                    }
                    case OT::Operation:
                        if (node->get_field_int("VpiOpType")!=V::VpiListOp) relations.push_back(node);
                        else {
                            if (!array || !indices.empty() || lst(node,"Operands").empty()) return fail("invalid unique list");
                            for (auto* item:lst(node,"Operands")) {
                                auto pos=ordered_literal(ref1(item,"VpiIndex"));
                                if (item->object_type()!=OT::BitSelect || item->name()!=array->sv_name || !pos ||
                                    *pos<array->lo || *pos>=array->lo+array->depth || !indices.insert(*pos).second)
                                    return fail("expected distinct fixed array indices");
                            }
                        }
                        break;
                    default:return fail("unexpected factor");
                }
            }
        }
        if (c->find_method("randomize") || !first || !dist || field(ref1(dist,"Expr"))!=first || lst(dist,"Dist_items").empty())
            return fail("weight must belong to first solve variable");
        std::set<Sig*> dependents;
        auto restrict_factor=[&](auto&& self,Node* op)->bool {
            if (!op || op->object_type()!=OT::Operation) return false;
            auto args=lst(op,"Operands");
            if (args.size()!=2) return false;
            auto kind=op->get_field_int("VpiOpType");
            if (kind==V::VpiLogAndOp) return self(self,args[0]) && self(self,args[1]);
            auto* f=field(args[0]);
            if (!f || f->w!=32) return false;
            if (auto k=ordered_literal(args[1])) return restrict_interval(limits.at(f),op,*k);
            auto* g=field(args[1]);
            if (kind==V::VpiGeOp) std::swap(f,g);
            else if (kind!=V::VpiLeOp) return false;
            if (!f || f==first || f->w!=32 || g!=first) return false;
            dependents.insert(f);
            return true;
        };
        for (auto* op:relations) if (!restrict_factor(restrict_factor,op)) return fail("unsupported comparison");
        auto key=limits.at(second);
        if (key.hi-key.lo>255) return fail("second solve variable needs a bounded interval of up to 256 values");
        auto enabled=[](auto* f){return "_rand_enabled_"+f->cpp;};
        auto old=[](Sig* f){return "vsim_sext("+f->cpp+",32)";};
        auto id=[](Sig* f){return "_v_"+f->cpp;};
        auto num=[](int64_t n){return std::to_string(n)+"LL";};
        // Restrict every candidate against the same pinned and disabled
        // fields. An infeasible first value is removed, not resampled.
        std::string filter,draw,verify,publish,declare;
        auto check=[&](Sig* f,const std::string& v){
            auto guard="("+enabled(f)+" || "+old(f)+"=="+v+")";
            if (auto it=d.captures.find(f);it!=d.captures.end())
                for (const auto& pin:it->second) guard+=" && ("+pin+"=="+v+")";
            return guard;
        };
        std::string condition;
        auto test=[&](auto&& self,Node* op)->std::string {
            if (!op || op->object_type()!=OT::Operation) return {};
            auto args=lst(op,"Operands");
            if (args.size()!=2) return {};
            const auto kind=op->get_field_int("VpiOpType");
            if (kind==V::VpiLogOrOp || kind==V::VpiLogAndOp) {
                auto a=self(self,args[0]),b=self(self,args[1]);
                if (a.empty() || b.empty()) return {};
                return "("+a+(kind==V::VpiLogOrOp ? " || " : " && ")+b+")";
            }
            auto k=ordered_literal(args[1]);
            auto* f=field(args[0]);
            if (!k || (f!=first && f!=second)) return {};
            std::string cmp;
            switch (kind) {
                case V::VpiEqOp:cmp="==";break;
                case V::VpiLtOp:cmp="<";break;
                case V::VpiGtOp:cmp=">";break;
                case V::VpiLeOp:cmp="<=";break;
                case V::VpiGeOp:cmp=">=";break;
                default:return {};
            }
            return "("+id(f)+cmp+num(*k)+")";
        };
        for (auto* row:guards) {
            auto pred=test(test,ref1(row,"Condition"));
            if (pred.empty()) return fail("unsupported branch condition");
            auto branch=[&](auto items,const std::string& active) {
                if (items.size()!=1 || items[0]->object_type()!=OT::Operation ||
                    items[0]->get_field_int("VpiOpType")!=V::VpiEqOp) return false;
                auto args=lst(items[0],"Operands");
                auto* f=args.size()==2 ? field(args[0]) : nullptr;
                if (!f || f->w!=1 || args[1]->object_type()!=OT::Constant ||
                    args[1]->get_field_int("VpiSize")!=1) return false;
                auto bits=args[1]->get_field_string("VpiValue");
                if (bits!="UINT:0" && bits!="UINT:1") return false;
                auto value=bits.substr(5);
                condition+="          if ("+active+") _mask"+id(f)+"&=1U<<"+value+";\n";
                verify+="      if (("+active+") && "+id(f)+"!="+value+") return false;\n";
                return true;
            };
            if (!branch(lst(row,"Constraint_exprs"),pred) ||
                (row->object_type()==OT::ConstrIfElse && !branch(lst(row,"Else_constraint_exprs"),"!"+pred)))
                return fail("expected bit equality branch");
        }
        std::string masks;
        for (auto* f:c->fields) {
            if (!limits.contains(f)) continue;
            auto v=id(f);
            const auto& range=limits.at(f);
            if (f->w==1) {
                auto m="_mask"+v;
                masks+="          unsigned "+m+"="+enabled(f)+" ? 3U : (1U<<"+f->cpp+");\n";
                if (auto it=d.captures.find(f);it!=d.captures.end())
                    for (const auto& pin:it->second) masks+="          "+m+"&=1U<<("+pin+");\n";
                filter+="          if (!"+m+") continue;\n";
                draw+="      const uint32_t "+v+"="+m+"==3 ? uint32_t(_rng()&1U) : "+m+"-1;\n";
            } else if (f==first || f==second) {
                filter+="          if (!("+check(f,v)+")) continue;\n";
                if (f==second && dependents.contains(second))
                    filter+="          if ("+v+">"+id(first)+") continue;\n";
                verify+="      if (!("+check(f,v)+")) return false;\n";
            } else {
                if (d.captures.contains(f)) return fail("pin on dependent leaf");
                std::string hi=num(range.hi);
                if (dependents.contains(f)) hi="std::min<int64_t>("+hi+","+id(first)+")";
                filter+="          if ("+num(range.lo)+">"+hi+" || (!"+enabled(f)+" && ("+old(f)+"<"+
                    num(range.lo)+" || "+old(f)+">"+hi+"))) continue;\n";
                draw+="      const int64_t "+v+"="+enabled(f)+" ? std::uniform_int_distribution<int64_t>("+
                    num(range.lo)+","+hi+")(_rng) : "+old(f)+";\n";
            }
            if (f->w==32) verify+="      if ("+v+"<"+num(range.lo)+" || "+v+">"+num(range.hi)+") return false;\n";
            if (dependents.contains(f)) verify+="      if ("+v+">"+id(first)+") return false;\n";
            publish+="      if ("+enabled(f)+") "+f->cpp+"=static_cast<"+stype(f->w)+">("+v+");\n";
        }
        if (array) {
            if (members.empty() || indices.size()!=size_t(array->depth)) return fail("expected complete all-different group");
            std::string list;
            for (auto v:members) list+=num(v)+",";
            auto name=array->cpp;
            declare+="      std::vector<int64_t> _pool{"+list+"};\n"
                     "      if (_pool.size()<"+name+".size()) return false;\n"
                     "      if (!"+enabled(array)+") { auto _left=_pool; for (auto v:"+name+") {\n"
                     "        auto i=std::find(_left.begin(),_left.end(),vsim_sext(v,32));\n"
                     "        if (i==_left.end()) return false; _left.erase(i); } }\n";
            draw+="      if ("+enabled(array)+") std::shuffle(_pool.begin(),_pool.end(),_rng);\n";
            publish+="      if ("+enabled(array)+") for (size_t i=0;i<"+name+".size();++i) "+
                     name+"[i]=static_cast<uint32_t>(_pool[i]);\n";
        }
        auto root=limits.at(first);
        std::map<int64_t,std::string> weights;
        for (auto* part:lst(dist,"Dist_items")) {
            auto* r=ref1(part,"Value_range");
            if (!r || r->object_type()!=OT::Range) return fail("expected range");
            auto lo=ordered_literal(ref1(r,"Left_expr")),hi=ordered_literal(ref1(r,"Right_expr"));
            auto mass=ordered_literal(ref1(part,"Weight"));
            auto kind=part->get_field_int("VpiDistType");
            if (!lo || !hi || !mass || *hi<*lo || *hi-*lo>255 || (kind!=1 && kind!=2))
                return fail("expected decimal weighted ranges of up to 256 values");
            for (int64_t i=*lo;i<=*hi;++i) {
                if (i<root.lo || i>root.hi || *mass==0) continue;
                weights[i]+="+"+std::to_string(*mass)+".0/"+std::to_string(kind==2 ? *hi-*lo+1 : 1)+".0";
            }
        }
        if (weights.size()>256) return fail("more than 256 first-variable values");
        std::string rows;
        for (auto& [v,w]:weights) rows+="{"+num(v)+",0.0"+w+"},";
        auto x=id(first),y=id(second);
        // Feasibility is deterministic and consumes no random bits. The
        // same masks are recomputed after selecting a feasible pair.
        return declare+
            "      std::vector<std::pair<int64_t,double>> _support{"+rows+"};\n"
            "      std::vector<std::vector<int64_t>> _keys(_support.size());\n"
            "      std::vector<double> _masses(_support.size()); bool _any=false;\n"
            "      for (size_t _i=0;_i<_support.size();++_i) {\n"
            "        const auto "+x+"=_support[_i].first;\n"
            "        for (int64_t "+y+"="+num(key.lo)+";"+y+"<="+num(key.hi)+";++"+y+") {\n"+
            masks+condition+filter+
            "          _keys[_i].push_back("+y+");\n        }\n"
            "        if (!_keys[_i].empty()) { _masses[_i]=_support[_i].second; _any=true; }\n"
            "      }\n      if (!_any) return false;\n"
            "      const size_t _p=std::discrete_distribution<size_t>(_masses.begin(),_masses.end())(_rng);\n"
            "      if (_p>=_keys.size() || _keys[_p].empty()) return false;\n"
            "      const int64_t "+x+"=_support[_p].first;\n"
            "      const int64_t "+y+"=_keys[_p][std::uniform_int_distribution<size_t>(0,_keys[_p].size()-1)(_rng)];\n"+
            masks+condition+draw+verify+publish+"      return true;\n";
    }
