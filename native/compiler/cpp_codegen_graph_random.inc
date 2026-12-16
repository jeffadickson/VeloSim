// Emit this solver only for packed, cross-object signed-int constraints.
// Each invocation owns its candidates. No object storage changes during
// alias resolution, domain intersection or predicate verification.
    static std::string graph_solver() {
        return R"VSIM(
  template<size_t N> struct _GraphDraw {
    struct Cell {
      uint32_t* storage{};
      bool active{};
      size_t group{};
      int64_t lo = -2147483648LL, hi = 2147483647LL, next{};
    };
    struct Edge { size_t a, b; };
    struct Sum { size_t a, b; int64_t upper; };
    std::array<Cell,N> cells{};
    std::vector<Edge> order;
    std::vector<Sum> sums;
    size_t root(size_t i) const {
      while (cells[i].group != i) i = cells[i].group;
      return i;
    }
    void equal(size_t a, size_t b) {
      a=root(a); b=root(b);
      if (a!=b) cells[b].group=a;
    }
    void bind(size_t i, uint32_t& slot, bool enabled) {
      auto& c=cells[i];
      c.storage=&slot; c.active=enabled; c.group=i;
      for (size_t j=0;j<i;++j) if (cells[j].storage==&slot) {
        equal(j,i);
        // Two handle paths may activate the same physical field.
        c.active=cells[j].active=(c.active || cells[j].active);
        break;
      }
    }
    void range(size_t i,int64_t lo,int64_t hi) {
      auto& c=cells[i];
      c.lo=std::max(c.lo,lo);
      c.hi=std::min(c.hi,hi);
    }
    bool solve(std::mt19937_64& rng) {
      // Convert disabled and ordinary state to singleton domains only
      // after seeing all aliases. Equality does not activate a field.
      for (size_t i=0;i<N;++i) {
        auto& c=cells[i];
        if (!c.active) {
          bool alias=false;
          for (auto& d:cells) if (c.storage==d.storage && d.active) alias=true;
          if (!alias) {
            const auto value=std::bit_cast<int32_t>(*c.storage);
            range(i,value,value);
          }
        }
        range(root(i),c.lo,c.hi);
      }
      // Strict edges form a DAG after equality contraction. Propagate
      // both endpoints. A positive cycle has no integer solution.
      for (size_t pass=0;pass<N;++pass) {
        bool changed=false;
        for (auto edge:order) {
          auto& a=cells[root(edge.a)];
          auto& b=cells[root(edge.b)];
          if (a.lo>=b.lo) { b.lo=a.lo+1; changed=true; }
          if (b.hi<=a.hi) { a.hi=b.hi-1; changed=true; }
        }
        if (!changed) break;
        if (pass+1==N) return false;
      }
      for (auto& c:cells) {
        if (c.lo>c.hi) return false;
        c.next=c.lo;
      }
      for (auto s:sums) {
        const auto& a=cells[root(s.a)];
        const auto& b=cells[root(s.b)];
        // The source addition is signed int, not widened mathematical
        // arithmetic. Reject potentially wrapping domains before sampling.
        if (a.lo+b.lo < -2147483648LL || a.hi+b.hi > 2147483647LL) {
          std::fputs("VSIM_UNSUPPORTED RAND_OBJECT_SUM_OVERFLOW\n",stderr);
          _g_top->_record_task(true,true);
          return false;
        }
        if (a.lo+b.lo>s.upper) return false;
      }
      // Start with the least solution. Visit successors before operands,
      // raising each value only within bounds left by prior choices.
      std::array<bool,N> done{};
      for (size_t pass=0;pass<N;++pass) {
        bool progress=false;
        for (size_t i=0;i<N;++i) {
          if (done[i] || root(i)!=i) continue;
          auto& c=cells[i];
          bool ready=true;
          int64_t high=c.hi;
          for (auto e:order) if (root(e.a)==i) {
            if (!done[root(e.b)]) { ready=false; break; }
            high=std::min(high,cells[root(e.b)].next-1);
          }
          if (!ready) continue;
          for (auto s:sums) {
            const auto a=root(s.a), b=root(s.b);
            if (a==i && b==i) high=std::min(high,s.upper/2-(s.upper<0 && s.upper%2!=0));
            else if (a==i || b==i) high=std::min(high,s.upper-cells[a==i ? b:a].next);
          }
          if (high<c.lo) return false;
          c.next=high==c.lo ? high : std::uniform_int_distribution<int64_t>(c.lo,high)(rng);
          done[i]=true; progress=true;
        }
        if (!progress) break;
      }
      const auto value=[&](size_t i){ return cells[root(i)].next; };
      for (size_t i=0;i<N;++i)
        if (!done[root(i)] || value(i)<cells[i].lo || value(i)>cells[i].hi) return false;
      for (auto e:order) if (value(e.a)>=value(e.b)) return false;
      for (auto s:sums) if (value(s.a)+value(s.b)>s.upper) return false;
      for (size_t i=0;i<N;++i) if (cells[i].active)
        *cells[i].storage=static_cast<uint32_t>(value(i));
      return true;
    }
  };
)VSIM";
    }
    // Resolve all paths before emitting a draw. The same class can occur
    // under several paths and aliases are only knowable at simulation time.
    std::unordered_map<Cls*,std::string> graph_draws_;
    std::unordered_set<Cls*> graph_children_;

    bool graph_block(Node* block) {
        if (!block) return false;
        auto attrs=lst(block,"Attributes");
        return attrs.size()==1 && attrs.front()->name()=="vfe.object_graph.1";
    }

    bool needs_graph(Cls* type) {
        std::unordered_set<Cls*> seen;
        std::vector<Cls*> work{type};
        while (!work.empty()) {
            auto* c=work.back(); work.pop_back();
            if (!c || !seen.insert(c).second) continue;
            for (auto* block:lst(c->node,"Constraints")) if (graph_block(block)) return true;
            for (auto* f:c->fields)
                if (f->vkind==3 && f->node->get_field_int("VpiRandType")==2)
                    work.push_back(f->cls);
        }
        return false;
    }

    std::string graph_draw(Cls* type,Node* call,Node* extra) {
        struct Leaf { size_t id; };
        struct Rule { Node* block; std::vector<std::string> prefix; std::string active; };
        std::map<std::vector<std::string>,Leaf> leaves;
        std::vector<Rule> rules;
        std::string binds,clauses;
        auto reject=[&](Node* where,const std::string& why) {
            unsupported(where,"RAND_OBJECT_GRAPH: "+why);
            return std::string{};
        };
        // No polymorphic child, hook, unbounded recursion, array or
        // heterogeneous scalar storage may enter this int-only plan.
        std::unordered_set<Cls*> ancestors;
        size_t visits=0;
        std::function<bool(Cls*,std::vector<std::string>,std::string,std::string)> visit =
            [&](Cls* c,std::vector<std::string> path,std::string access,std::string active) {
            if (!c || c->base || c->is_interface || !c->arr_fields.empty() ||
                c->find_method("pre_randomize") || c->find_method("post_randomize") ||
                !ancestors.insert(c).second || path.size()>16 || ++visits>256) return false;
            for (auto& other:classes_)
                if (other.get()!=c && class_assignable(other.get(),c)) return false;
            bool marked=false;
            for (auto* attr:lst(c->node,"Attributes"))
                if (attr->name()=="vfe.random_fields" && attr->get_field_string("VpiValue")=="1") marked=true;
            if (!marked || lst(c->node,"Variables").size()!=c->fields.size()) return false;
            if (c!=type) graph_children_.insert(c);
            for (auto* f:c->fields) {
                auto key=path;
                key.push_back(f->sv_name);
                auto kind=f->node->get_field_int("VpiRandType");
                if (f->static_prop || (kind!=1 && kind!=2) ||
                    (kind==2)!=f->node->get_field_bool("VpiIsRandomized")) return false;
                const auto enabled=kind==2 ? "("+active+" && "+access+"_rand_enabled_"+f->cpp+")" : "false";
                if (f->vkind==3 && kind==2) {
                    binds+="      if (!"+access+f->cpp+") return false;\n";
                    if (!visit(f->cls,key,access+f->cpp+"->",enabled)) return false;
                } else {
                    if (f->vkind || f->node->object_type()!=OT::IntVar || !f->sgn || f->w!=32 ||
                        leaves.size()>=256) return false;
                    const auto i=leaves.size();
                    if (!leaves.emplace(key,Leaf{i}).second) return false;
                    binds+="      _graph.bind("+std::to_string(i)+","+access+f->cpp+","+enabled+");\n";
                }
            }
            for (auto* block:lst(c->node,"Constraints")) rules.push_back({block,path,active});
            ancestors.erase(c);
            return true;
        };
        if (!visit(type,{},"this->","true") || leaves.empty())
            return reject(call,"expected acyclic concrete signed int objects with active rand handles and no hooks");
        if (extra) rules.push_back({extra,{},"true"});
        for (const auto& rule:rules) {
            auto* block=rule.block;
            auto attrs=lst(block,"Attributes");
            if (attrs.size()!=1 || !block->get_field_bool("VpiIsConstraintEnabled") ||
                lst(block,"Constraint_items").empty() ||
                (!graph_block(block) && attrs[0]->name()!="vfe.hard_intervals.1" &&
                 attrs[0]->name()!="vfe.hard_intervals.4" && attrs[0]->name()!="vfe.field_order.1"))
                return reject(block,"unsupported block in joint draw");
            auto lookup=[&](Node* operand)->Leaf* {
                auto key=rule.prefix;
                auto append=[&](Node* part) {
                    if (!part || part->object_type()!=OT::RefObj || ref1(part,"Actual_group")) return false;
                    key.push_back(part->name());
                    return true;
                };
                if (operand && operand->object_type()==OT::HierPath) {
                    auto parts=lst(operand,"Path_elems");
                    if (parts.size()<2) return nullptr;
                    for (auto* p:parts) if (!append(p)) return nullptr;
                } else if (!append(operand)) return nullptr;
                auto it=leaves.find(key);
                return it==leaves.end() ? nullptr : &it->second;
            };
            auto id=[](Leaf* leaf){return std::to_string(leaf->id);};
            clauses+="      if ("+rule.active+") {\n";
            for (auto* op:lst(block,"Constraint_items")) {
                if (!op || op->object_type()!=OT::Operation) return reject(block,"expected predicate");
                auto pair=lst(op,"Operands");
                if (pair.size()!=2 || !pair[0] || !pair[1]) return reject(op,"expected binary relation");
                const auto kind=op->get_field_int("VpiOpType");
                auto bound=interval_bound(pair[1]);
                if (pair[0]->object_type()==OT::Operation && pair[0]->get_field_int("VpiOpType")==V::VpiAddOp) {
                    auto args=lst(pair[0],"Operands");
                    if (args.size()!=2 || !bound || kind!=V::VpiLtOp) return reject(op,"expected sum < decimal");
                    auto* a=lookup(args[0]); auto* b=lookup(args[1]);
                    if (!a || !b) return reject(op,"unresolved sum operand");
                    clauses+="        _graph.sums.push_back({"+id(a)+","+id(b)+","+std::to_string(*bound-1)+"LL});\n";
                    continue;
                }
                auto* a=lookup(pair[0]);
                if (!a) return reject(op,"unknown destination path");
                if (auto* b=lookup(pair[1])) {
                    if (kind==V::VpiEqOp) clauses+="        _graph.equal("+id(a)+","+id(b)+");\n";
                    else if (kind==V::VpiGtOp || kind==V::VpiLtOp) {
                        if (kind==V::VpiGtOp) std::swap(a,b);
                        clauses+="        _graph.order.push_back({"+id(a)+","+id(b)+"});\n";
                    } else return reject(op,"unsupported field comparator");
                    continue;
                }
                int64_t lo=-2147483648LL,hi=2147483647LL;
                if (kind==V::VpiInsideOp && pair[1]->object_type()==OT::Range) {
                    auto l=interval_bound(ref1(pair[1],"Left_expr")),h=interval_bound(ref1(pair[1],"Right_expr"));
                    if (!l || !h || *l>*h) return reject(op,"expected signed int interval");
                    lo=*l; hi=*h;
                } else {
                    if (!bound && kind==V::VpiEqOp && pair[1]->object_type()==OT::Constant &&
                        pair[1]->get_field_int("VpiSize")==32) {
                        auto text=pair[1]->get_field_string("VpiValue");
                        if (text.starts_with("UINT:")) {
                            int32_t n=0;
                            auto end=text.data()+text.size();
                            auto parsed=std::from_chars(text.data()+5,end,n);
                            if (parsed.ec==std::errc{} && parsed.ptr==end && n>=0) bound=n;
                        }
                    }
                    if (!bound) return reject(op,"expected an int endpoint or visible member");
                    if (kind==V::VpiEqOp) lo=hi=*bound;
                    else if (kind==V::VpiLtOp) hi=*bound-1;
                    else if (kind==V::VpiGtOp) lo=*bound+1;
                    else return reject(op,"unsupported scalar comparator");
                }
                clauses+="        _graph.range("+id(a)+","+std::to_string(lo)+"LL,"+std::to_string(hi)+"LL);\n";
            }
            clauses+="      }\n";
        }
        return "      _GraphDraw<"+std::to_string(leaves.size())+"> _graph;\n"+binds+clauses+
               "      return _graph.solve(_rng);\n";
    }
