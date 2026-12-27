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
    // Recursive receivers stage independent local graphs. All storage
    // bindings remain live until every reachable receiver has a witness.
    void publish() const {
      for (size_t i=0;i<N;++i) if (cells[i].active)
        *cells[i].storage=static_cast<uint32_t>(cells[root(i)].next);
    }
    bool solve(std::mt19937_64& rng) {
      if (!prepare(rng)) return false;
      publish();
      return true;
    }
    bool prepare(std::mt19937_64& rng) {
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
          vsim_log::message(vsim_log::Level::error, "VSIM_UNSUPPORTED RAND_OBJECT_SUM_OVERFLOW\n");
          _g_top->_record_task(true,true);
          return false;
        }
        if (a.lo+b.lo>s.upper) return false;
      }
      // When only a few tuples exist, sampling the last variable
      // uniformly first would overweight values with fewer predecessors.
      // Rank independent storage groups once, even through aliases.
      uint64_t volume=1;
      constexpr uint64_t limit=4096;
      for (size_t i=0;i<N;++i) if (root(i)==i) {
        const auto width=static_cast<uint64_t>(cells[i].hi-cells[i].lo+1);
        if (width>limit/volume) { volume=limit+1; break; }
        volume*=width;
      }
      const auto value=[&](size_t i){ return cells[root(i)].next; };
      const auto legal=[&]() {
        for (auto e:order) if (value(e.a)>=value(e.b)) return false;
        for (auto s:sums) if (value(s.a)+value(s.b)>s.upper) return false;
        return true;
      };
      std::array<bool,N> done{};
      if (volume<=limit && (!order.empty() || !sums.empty())) {
        auto unpack=[&](uint64_t rank) {
          for (size_t i=0;i<N;++i) if (root(i)==i) {
            auto& c=cells[i];
            const auto width=static_cast<uint64_t>(c.hi-c.lo+1);
            c.next=c.lo+static_cast<int64_t>(rank%width);
            rank/=width;
          }
        };
        // Bound rejection cost without turning unlucky draws into UNSAT.
        // Both paths are uniform over legal ranks, including singleton sets.
        bool found=false;
        for (unsigned i=0;i<8 && !found;++i) {
          unpack(std::uniform_int_distribution<uint64_t>(0,volume-1)(rng));
          found=legal();
        }
        if (!found) {
          uint64_t count=0,choice=0;
          for (uint64_t rank=0;rank<volume;++rank) {
            unpack(rank);
            if (legal() && std::uniform_int_distribution<uint64_t>(1,++count)(rng)==1) choice=rank;
          }
          if (!count) return false;
          unpack(choice);
        }
        done.fill(true);
      } else {
        // Large products retain the existing constructive search.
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
      }
      for (size_t i=0;i<N;++i)
        if (!done[root(i)] || value(i)<cells[i].lo || value(i)>cells[i].hi) return false;
      for (auto e:order) if (value(e.a)>=value(e.b)) return false;
      for (auto s:sums) if (value(s.a)+value(s.b)>s.upper) return false;
      return true;
    }
  };
)VSIM";
    }
    // Resolve all paths before emitting a draw. The same class can occur
    // under several paths and aliases are only knowable at simulation time.
    std::unordered_map<Cls*,std::string> graph_draws_;
    std::unordered_set<Cls*> graph_children_;
    std::unordered_set<Arr*> graph_sequences_;

    // Conditional edges are Boolean. Project feasible bit assignments
    // exactly, keeping independent uint intervals symbolic. Each hard
    // pin and each accepted soft pin is checked before any publication.
    static std::string pin_solver() {
        return R"VSIM(
  template<size_t N> struct _PinDraw {
    struct Cell {
      void* key{};
      bool bit{}, active{};
      uint32_t old{}, lo{}, hi{}, candidate{};
      unsigned position{};
    };
    struct Pin { size_t target; uint32_t lo,hi; int guard; };
    std::array<Cell,N> cells{};
    std::array<size_t,N> index{};
    size_t count=0;
    unsigned bits=0;
    std::vector<Pin> hard, soft;
    template<typename T> void bind(size_t id,T& slot,bool enabled,bool bit,uint32_t maximum=UINT32_MAX) {
      for (size_t j=0;j<count;++j) if (cells[j].key==&slot) {
        index[id]=j;
        cells[j].active|=enabled;
        return;
      }
      index[id]=count;
      cells[count++]={&slot,bit,enabled,static_cast<uint32_t>(slot),0,bit?1u:maximum,0,bit?bits++:0};
    }
    bool solve(std::mt19937_64& rng) {
      for (size_t i=0;i<count;++i) {
        auto& c=cells[i];
        if (!c.active) c.lo=c.hi=c.old;
      }
      auto constrain=[&](Pin p) {
        auto& c=cells[index[p.target]];
        c.lo=std::max(c.lo,p.lo);
        c.hi=std::min(c.hi,p.hi);
        return c.lo<=c.hi;
      };
      for (auto p:hard) if (p.guard<0 && !constrain(p)) return false;
      auto bit=[&](uint32_t mask,size_t id) { return (mask>>cells[index[id]].position)&1u; };
      std::vector<uint32_t> live;
      for (uint32_t mask=0;mask<(1u<<bits);++mask) {
        bool ok=true;
        for (size_t i=0;i<count;++i) if (cells[i].bit) {
          const auto& c=cells[i];
          auto value=(mask>>c.position)&1u;
          if (value<c.lo || value>c.hi) { ok=false; break; }
        }
        if (ok) for (auto p:hard) if (p.guard>=0 && bit(mask,p.guard) && bit(mask,p.target)!=p.lo) {
          ok=false; break;
        }
        if (ok) live.push_back(mask);
      }
      if (live.empty()) return false;
      // Constraints arrive from children first, in source order. Try
      // outer and later preferences first, retaining feasibility.
      for (auto i=soft.rbegin();i!=soft.rend();++i) {
        auto p=*i;
        auto& c=cells[index[p.target]];
        if (c.bit) {
          auto satisfies=[&](uint32_t mask){return bit(mask,p.target)==p.lo;};
          if (std::any_of(live.begin(),live.end(),satisfies))
            std::erase_if(live,[&](uint32_t mask){return !satisfies(mask);});
        }
        if (p.lo>=c.lo && p.lo<=c.hi && (!c.bit || bit(live.front(),p.target)==p.lo))
          c.lo=c.hi=p.lo;
      }
      auto mask=live[std::uniform_int_distribution<size_t>(0,live.size()-1)(rng)];
      for (size_t j=0;j<count;++j) {
        auto& c=cells[j];
        c.candidate=c.bit ? (mask>>c.position)&1u : std::uniform_int_distribution<uint32_t>(c.lo,c.hi)(rng);
        if (c.candidate<c.lo || c.candidate>c.hi || (!c.active && c.candidate!=c.old)) return false;
      }
      for (auto p:hard) {
        if (p.guard>=0 && !cells[index[p.guard]].candidate) continue;
        auto v=cells[index[p.target]].candidate;
        if (v<p.lo || v>p.hi) return false;
      }
      return true;
    }
    uint32_t value(size_t i) const { return cells[index[i]].candidate; }
  };
)VSIM";
    }

    bool emit_pins_=false;
    static bool uses_pins(Cls* type) {
        std::vector<Cls*> todo{type};
        std::unordered_set<Cls*> seen;
        while (!todo.empty()) {
            auto* c=todo.back();
            todo.pop_back();
            if (!c || !seen.insert(c).second) continue;
            for (auto* rule:lst(c->node,"Constraints"))
                for (auto* tag:lst(rule,"Attributes"))
                    if (tag->name()=="vfe.soft_pins.1" || tag->name()=="vfe.object_pins.1" ||
                        tag->name()=="vfe.state_pins.1") return true;
            todo.push_back(c->base);
            for (auto* f:c->fields) if (f->vkind==3 && f->node->get_field_int("VpiRandType")==2)
                todo.push_back(f->cls);
        }
        return false;
    }

    bool prepare_pins(Cls* type,Node* call) {
        auto reject=[&](Node* where,const std::string& reason) {
            unsupported(where,"RAND_OBJECT_PINS: "+reason);
            return false;
        };
        if (ref1(call,"With") || (call->name()=="randomize" && !lst(call,"Tf_call_args").empty()))
            return reject(call,"inline or partial activation");
        if (graph_draws_.contains(type)) return true;
        using Path=std::vector<std::string>;
        struct Leaf { size_t index; bool bit; };
        struct Rule { Node* block; Path path; std::string active; size_t rank; };
        std::map<Path,Leaf> leaves;
        std::map<Path,std::pair<Node*,std::string>> states;
        std::vector<Rule> rules;
        std::unordered_map<Cls*,size_t> postorder;
        std::string binds,terms,commit;
        size_t visits=0,bits=0;
        std::unordered_set<Cls*> ancestors;
        std::function<bool(Cls*,Path,std::string,std::string)> visit =
            [&](Cls* cls,Path prefix,std::string access,std::string active) {
            if (!cls || cls->is_interface || !ancestors.insert(cls).second || ++visits>64 ||
                prefix.size()>16 || cls->find_method("pre_randomize") || cls->find_method("post_randomize") ||
                cls->find_method("randomize")) return false;
            // Permit inherited methods only. No subclass may introduce
            // extra storage or predicates that this draw would miss.
            for (const auto& entry:classes_) if (entry.get()!=cls && class_assignable(entry.get(),cls))
                for (auto* sub=entry.get();sub && sub!=cls;sub=sub->base)
                    if (!lst(sub->node,"Variables").empty() || !lst(sub->node,"Constraints").empty() ||
                        sub->find_method("pre_randomize") || sub->find_method("post_randomize")) return false;
            std::vector<Cls*> lineage;
            for (auto* c=cls;c;c=c->base) lineage.push_back(c);
            std::reverse(lineage.begin(),lineage.end());
            for (auto* c:lineage) {
                bool marked=false;
                for (auto* tag:lst(c->node,"Attributes"))
                    if (tag->name()=="vfe.random_fields" && tag->get_field_string("VpiValue")=="1") marked=true;
                if (!marked || c->fields.size()!=lst(c->node,"Variables").size()) return false;
                if (prefix.empty()) random_classes_.insert(c);
                else graph_children_.insert(c);
                for (auto* f:c->fields) {
                    auto* v=f->node;
                    if (v && v->object_type()==OT::BitVar && v->get_field_int("VpiRandType")==1 &&
                        !f->static_prop && !f->vkind && !f->sgn && f->w && f->w<=32 &&
                        !v->get_field_bool("VpiIsRandomized")) {
                        auto path=prefix;
                        path.push_back(f->sv_name);
                        if (leaves.contains(path) || !states.emplace(path,std::pair{v,access+f->cpp}).second) return false;
                        continue;
                    }
                    if (!v || f->static_prop || v->get_field_int("VpiRandType")!=2 ||
                        !v->get_field_bool("VpiIsRandomized") || v->get_field_bool("VpiConstantVariable")) return false;
                    auto path=prefix;
                    path.push_back(f->sv_name);
                    const auto slot=access+f->cpp;
                    const auto enabled="("+active+" && "+access+"_rand_enabled_"+f->cpp+")";
                    if (f->vkind==3) {
                        binds+="      if (!"+slot+") return false;\n";
                        if (!visit(f->cls,path,slot+"->",enabled)) return false;
                        continue;
                    }
                    bool bit=v->object_type()==OT::BitVar && f->w==1;
                    if (f->vkind || f->sgn || v->get_field_bool("VpiSigned") || leaves.size()>=64 ||
                        states.contains(path) || !f->w || f->w>32 ||
                        (v->object_type()!=OT::BitVar && (v->object_type()!=OT::IntVar || f->w!=32)) ||
                        (bit && ++bits>12)) return false;
                    auto index=leaves.size();
                    if (!leaves.emplace(path,Leaf{index,bit}).second) return false;
                    auto id=std::to_string(index);
                    binds+="      _pins.bind("+id+","+slot+","+enabled+","+(bit?"true":"false")+","+
                           std::to_string(maskv(f->w))+"u);\n";
                    commit+="      if ("+enabled+") "+slot+"=static_cast<decltype("+slot+")>(_pins.value("+id+"));\n";
                }
            }
            // Assign a single postorder rank per declaration, including
            // visits through aliases. A second path must not promote a
            // child's default above the preference of an enclosing object.
            std::unordered_set<std::string> labels;
            for (auto* c:lineage) {
                const auto rank=postorder.try_emplace(c,postorder.size()).first->second;
                for (auto* block:lst(c->node,"Constraints")) {
                    if (!labels.insert(block->name()).second) return false;
                    rules.push_back({block,prefix,active,rank});
                }
            }
            ancestors.erase(cls);
            return true;
        };
        if (!visit(type,{},"this->","true") || leaves.empty())
            return reject(call,"expected acyclic random bit and unsigned int fields, up to 12 selector bits");
        std::stable_sort(rules.begin(),rules.end(),[](const Rule& a,const Rule& b){return a.rank<b.rank;});
        for (const auto& rule:rules) {
            auto* block=rule.block;
            auto tags=lst(block,"Attributes"),items=lst(block,"Constraint_items");
            if (!block->get_field_bool("VpiIsConstraintEnabled") || tags.size()!=1 || items.empty() ||
                block->get_field_int("VpiAllocScheme")!=2)
                return reject(block,"expected active instance predicate");
            auto name=tags.front()->name();
            bool soft=name=="vfe.soft_pins.1" || name=="vfe.soft_intervals.4";
            const bool state_pins=name=="vfe.state_pins.1";
            if (!state_pins && !soft && name!="vfe.object_pins.1" && name!="vfe.object_graph.1" &&
                name!="vfe.hard_intervals.1" && name!="vfe.hard_intervals.4")
                return reject(block,"unsupported companion rule "+name);
            auto lookup=[&](Node* target)->Leaf* {
                Path path=rule.path;
                auto add=[&](Node* ref) {
                    if (!ref || ref->object_type()!=OT::RefObj || ref1(ref,"Actual_group")) return false;
                    path.push_back(ref->name());
                    return true;
                };
                if (target && target->object_type()==OT::HierPath) {
                    auto parts=lst(target,"Path_elems");
                    if (parts.size()<2) return nullptr;
                    for (auto* ref:parts) if (!add(ref)) return nullptr;
                } else if (!add(target)) return nullptr;
                auto found=leaves.find(path);
                return found==leaves.end()?nullptr:&found->second;
            };
            auto endpoint=[&](Node* n)->std::optional<uint32_t> {
                if (!n || n->object_type()!=OT::Constant) return {};
                auto k=parse_const(n);
                if (!k.ok || !k.w || k.w>32 || k.fill || (k.sgn && (k.v()>>(k.w-1))) ||
                    (!k.b4.empty() && k.b4[0])) return {};
                return static_cast<uint32_t>(k.v());
            };
            for (auto* op:items) {
                Leaf* condition=nullptr;
                std::string active=rule.active;
                if (state_pins) {
                    if (!op || op->object_type()!=OT::ConstrIf || lst(op,"Constraint_exprs").size()!=1)
                        return reject(block,"expected single guarded action");
                    auto* test=ref1(op,"Condition");
                    if (!test || test->object_type()!=OT::Operation) return reject(op,"missing state guard");
                    auto args=lst(test,"Operands");
                    auto code=test->get_field_int("VpiOpType");
                    if (args.size()!=2 || !args[0] || args[0]->object_type()!=OT::RefObj ||
                        (code!=V::VpiEqOp && code!=V::VpiNeqOp)) return reject(test,"invalid state guard");
                    auto path=rule.path;
                    path.push_back(args[0]->name());
                    auto state=states.find(path);
                    auto limit=endpoint(args[1]);
                    if (state==states.end() || state->second.first!=ref1(args[0],"Actual_group") || !limit ||
                        args[1]->get_field_int("VpiSize")!=state->second.first->get_field_int("VpiSize"))
                        return reject(test,"unbound state or width mismatch");
                    active+=" && "+state->second.second+(code==V::VpiEqOp?" == ":" != ")+std::to_string(*limit)+"u";
                    op=lst(op,"Constraint_exprs").front();
                    if (!op) return reject(block,"missing guarded action");
                    if (op->object_type()==OT::SoftDisable) {
                        auto* dest=lookup(ref1(op,"Expr"));
                        if (!dest) return reject(op,"unresolved disable target");
                        // Discard only earlier preferences, including those
                        // reached through aliases of the same storage.
                        terms+="      if ("+active+") std::erase_if(_pins.soft,[&](auto p) { return "
                               "_pins.index[p.target]==_pins.index["+std::to_string(dest->index)+"]; });\n";
                        continue;
                    }
                } else if (op->object_type()==OT::ConstrIf) {
                    auto rows=lst(op,"Constraint_exprs");
                    condition=lookup(ref1(op,"Condition"));
                    if (!condition || !condition->bit || soft || rows.size()!=1 || !lst(op,"Else_constraint_exprs").empty())
                        return reject(op,"expected single guarded bit pin");
                    op=rows.front();
                }
                auto pair=lst(op,"Operands");
                if (op->object_type()!=OT::Operation || pair.size()!=2 || !pair[1])
                    return reject(op,"expected binary predicate");
                auto* dest=lookup(pair[0]);
                if (!dest || (condition && !dest->bit)) return reject(op,"unresolved target or non-bit implication");
                std::optional<uint32_t> lo,hi;
                auto kind=op->get_field_int("VpiOpType");
                if (kind==V::VpiEqOp) lo=hi=endpoint(pair[1]);
                else if (kind==V::VpiInsideOp && !condition && !soft && pair[1]->object_type()==OT::Range) {
                    lo=endpoint(ref1(pair[1],"Left_expr"));
                    hi=endpoint(ref1(pair[1],"Right_expr"));
                }
                if (!lo || !hi || *lo>*hi) return reject(op,"expected unsigned pin or hard interval");
                terms+="      if ("+active+") _pins."+(soft?"soft":"hard")+".push_back({"+
                    std::to_string(dest->index)+","+std::to_string(*lo)+"u,"+std::to_string(*hi)+"u,"+
                    (condition?std::to_string(condition->index):"-1")+"});\n";
            }
        }
        emit_pins_=true;
        graph_draws_[type]="      _PinDraw<"+std::to_string(leaves.size())+"> _pins;\n"+binds+terms+
            "      if (!_pins.solve(_rng)) return false;\n"+commit+"      return true;\n";
        return true;
    }

    bool graph_block(Node* block) {
        if (!block) return false;
        auto attrs=lst(block,"Attributes");
        return attrs.size()==1 && (attrs.front()->name()=="vfe.object_graph.1" ||
                                  attrs.front()->name()=="vfe.field_order.3");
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
        struct Rule {
            Node* block;
            std::vector<std::string> prefix;
            std::string active;
            Cls* owner;
            std::string access;
        };
        // Only independent scalar receivers can be expanded at runtime.
        // Traversal follows enabled self handles. A predicate crossing a
        // recursive edge has no local leaf and is rejected by lookup.
        bool self_edge=false;
        bool local_only=type->arr_fields.empty();
        for (auto* f:type->fields) {
            if (f->vkind==3 && f->cls==type && f->node->get_field_int("VpiRandType")==2)
                self_edge=true;
            else if (f->vkind || f->node->object_type()!=OT::IntVar) local_only=false;
        }
        const bool walk=self_edge && local_only;
        const std::string root_access=walk ? "_current->" : "this->";
        std::string enqueue;
        std::map<std::vector<std::string>,Leaf> leaves;
        std::vector<Rule> rules;
        std::string binds,clauses;
        Domains sequences;
        sequences.invocation=call;
        auto reject=[&](Node* where,const std::string& why) {
            unsupported(where,"RAND_OBJECT_GRAPH: "+why);
            return std::string{};
        };
        // The equality solver owns signed int leaves. Independent root
        // sequences use the interval solver and a separate pending value.
        std::unordered_set<Cls*> ancestors;
        size_t visits=0;
        std::function<bool(Cls*,std::vector<std::string>,std::string,std::string)> visit =
            [&](Cls* c,std::vector<std::string> path,std::string access,std::string active) {
            // A base without storage or predicates contributes only
            // dispatch. Inherited hooks are still checked on the leaf.
            for (auto* p=c ? c->base : nullptr;p;p=p->base)
                if (p->is_interface || !lst(p->node,"Variables").empty() ||
                    !lst(p->node,"Constraints").empty()) return false;
            if (!c || c->is_interface || (c!=type && !c->arr_fields.empty()) ||
                c->find_method("pre_randomize") || c->find_method("post_randomize") ||
                !ancestors.insert(c).second || path.size()>16 || ++visits>256) return false;
            for (auto& other:classes_)
                if (other.get()!=c && class_assignable(other.get(),c)) return false;
            bool marked=false;
            for (auto* attr:lst(c->node,"Attributes"))
                if (attr->name()=="vfe.random_fields" && attr->get_field_string("VpiValue")=="1") marked=true;
            if (!marked || lst(c->node,"Variables").size()!=c->fields.size()+c->arr_fields.size()) return false;
            for (auto* v:lst(c->node,"Variables")) if (v->object_type()==OT::ArrayVar) {
                auto* a=c->find_arr_field(v->name());
                if (v->get_field_int("VpiRandType")!=2 || !random_sequence(v,a) ||
                    (a->akind!=1 && a->akind!=2 && a->akind!=3) || a->ew>32 ||
                    (!a->axes.empty() && (a->axes[0].kind!=V::VpiDynamicArray ||
                                           a->axes[1].kind!=V::VpiDynamicArray))) return false;
                sequences.arrays[a].each=integral_domain(a->ew,a->esgn);
                graph_sequences_.insert(a);
            }
            if (c!=type) graph_children_.insert(c);
            for (auto* f:c->fields) {
                auto key=path;
                key.push_back(f->sv_name);
                auto kind=f->node->get_field_int("VpiRandType");
                if (f->static_prop || (kind!=1 && kind!=2) ||
                    (kind==2)!=f->node->get_field_bool("VpiIsRandomized")) return false;
                const auto enabled=kind==2 ? "("+active+" && "+access+"_rand_enabled_"+f->cpp+")" : "false";
                // Non-rand handles are state. Bind only members actually
                // referenced by predicates, never walk an unused null handle.
                if (f->vkind==3 && kind==1 && c==type) continue;
                // Only referenced, read-only struct slices become graph cells.
                if (kind==1 && c==type && !f->vkind && f->node->object_type()==OT::StructVar) continue;
                if (f->vkind==3 && kind==2) {
                    // A null recursive edge contributes no object. Do not
                    // silently truncate a live subtree at declaration depth.
                    if (walk && f->cls==c) {
                        enqueue+="        if ("+enabled+" && "+access+f->cpp+") _work.push_back("+
                                 access+f->cpp+".get());\n";
                        continue;
                    }
                    if (f->cls==c) {
                        binds+="      if ("+enabled+" && "+access+f->cpp+") {\n"
                               "        vsim_log::message(vsim_log::Level::error, \"VSIM_UNSUPPORTED RAND_GRAPH_RECURSION "+cstr(f->node->file)+
                               ":"+std::to_string(f->node->line_no)+" "+f->cpp+"\\n\");\n"
                               "        _g_top->_record_task(true,true); return false;\n      }\n";
                        continue;
                    }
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
            for (auto* block:lst(c->node,"Constraints")) rules.push_back({block,path,active,c,access});
            ancestors.erase(c);
            return true;
        };
        if (!visit(type,{},root_access,"true") || leaves.empty())
            return reject(call,"expected concrete signed int objects without hooks or mutual recursion");
        if (extra) rules.push_back({extra,{},walk ? "_current==this" : "true",type,root_access});
        for (const auto& rule:rules) {
            auto* block=rule.block;
            auto attrs=lst(block,"Attributes");
            if (rule.prefix.empty() && attrs.size()==1 && attrs[0]->name()=="vfe.hard_intervals.3") {
                // Never pass an expression coupling the array to a graph
                // candidate into a solver that cannot see that candidate.
                for (auto* op:lst(block,"Constraint_items")) {
                    auto pair=lst(op,"Operands");
                    if (pair.size()!=2 || !pair[0] || !pair[1] ||
                        pair[0]->object_type()!=OT::SysFuncCall ||
                        (pair[0]->name()!="vfe.array.size" && pair[0]->name()!="vfe.array.row_size") ||
                        pair[1]->object_type()!=OT::Constant)
                        return reject(block,"expected independent literal size predicates");
                }
                if (!collect_block(block,type,type,sequences)) return reject(block,"invalid sequence bounds");
                continue;
            }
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
                if (auto it=leaves.find(key);it!=leaves.end()) return &it->second;
                if (key.size()!=2 || !rule.prefix.empty() || leaves.size()>=256) return nullptr;
                auto* handle=type->find_field(key[0]);
                if (handle && !handle->vkind && handle->node->object_type()==OT::StructVar &&
                    handle->node->get_field_int("VpiRandType")==1 && !handle->static_prop && handle->w<=64) {
                    auto* spec=unwrap_ts(ref1(handle->node,"Typespec"));
                    if (!spec || spec->object_type()!=OT::StructTypespec) return nullptr;
                    auto parts=lst(operand,"Path_elems");
                    uint32_t shift=0,width=0;
                    bool sign=false;
                    if (parts.size()!=2 || !struct_slice(spec,parts.subspan(1),shift,width,sign) ||
                        width!=32 || !sign || shift+width>handle->w) return nullptr;
                    // Bind a snapshot for the duration of this solve. Never
                    // alias a 32-bit lvalue onto the aggregate's backing store.
                    auto id=leaves.size();
                    auto slot="_member_"+std::to_string(id);
                    binds+="      uint32_t "+slot+"=static_cast<uint32_t>("+handle->cpp+">>"+std::to_string(shift)+");\n"
                           "      _graph.bind("+std::to_string(id)+","+slot+",false);\n";
                    return &leaves.emplace(key,Leaf{id}).first->second;
                }
                if (!handle || handle->vkind!=3 || !handle->cls ||
                    handle->node->get_field_int("VpiRandType")!=1) return nullptr;
                auto* field=handle->cls->find_field(key[1]);
                if (!field || field->static_prop || field->vkind || field->w!=32 || !field->sgn ||
                    field->node->object_type()!=OT::IntVar) return nullptr;
                // Storage identity handles aliases to another active path.
                auto id=leaves.size();
                binds+="      if (!"+handle->cpp+") return false;\n"
                       "      _graph.bind("+std::to_string(id)+","+handle->cpp+"->"+field->cpp+",false);\n";
                return &leaves.emplace(key,Leaf{id}).first->second;
            };
            auto id=[](Leaf* leaf){return std::to_string(leaf->id);};
            clauses+="      if ("+rule.active+") {\n";
            for (auto* op:lst(block,"Constraint_items")) {
                if (!op || op->object_type()!=OT::Operation) return reject(block,"expected predicate");
                auto pair=lst(op,"Operands");
                if (pair.size()!=2 || !pair[0] || !pair[1]) return reject(op,"expected binary relation");
                const auto kind=op->get_field_int("VpiOpType");
                if (attrs[0]->name()=="vfe.field_order.3") {
                    // State lives on the declaring receiver, which can be
                    // a nested object. Wrap at int width before widening.
                    const auto step=pair[1]->get_field_int("VpiOpType");
                    const bool lower=kind==V::VpiGtOp || kind==V::VpiGeOp;
                    if (pair[0]->object_type()!=OT::RefObj || pair[1]->object_type()!=OT::Operation ||
                        (step!=V::VpiAddOp && step!=V::VpiSubOp) ||
                        (!lower && kind!=V::VpiLtOp && kind!=V::VpiLeOp)) return reject(op,"expected signed state bound");
                    auto args=lst(pair[1],"Operands");
                    if (args.size()!=2 || !args[0] || args[0]->object_type()!=OT::RefObj || !args[1])
                        return reject(op,"expected state and int offset");
                    auto offset=interval_bound(args[1]);
                    if (!offset || *offset<0) return reject(op,"expected nonnegative int offset");
                    auto* state=rule.owner->find_field(args[0]->name());
                    auto* dest=lookup(pair[0]);
                    if (!dest || !state || state->node!=ref1(args[0],"Actual_group") ||
                        state->node->get_field_int("VpiRandType")!=1 ||
                        state->node->object_type()!=OT::IntVar || !state->sgn || state->w!=32)
                        return reject(op,"expected non-random signed int state");
                    const auto endpoint="vsim_sext(uint32_t("+rule.access+state->cpp+")"+
                        (step==V::VpiAddOp ? "+" : "-")+"uint32_t("+std::to_string(*offset)+"),32)";
                    const auto limit=endpoint+(kind==V::VpiLtOp ? "-1" : kind==V::VpiGtOp ? "+1" : "");
                    clauses+="        _graph.range("+id(dest)+","+(lower ?
                        limit+",2147483647LL" : "-2147483648LL,"+limit)+");\n";
                    continue;
                }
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
                    auto l=interval_bound(ref1(pair[1],"Left_expr"),true),h=interval_bound(ref1(pair[1],"Right_expr"),true);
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
                    else if (kind==V::VpiLeOp) hi=*bound;
                    else if (kind==V::VpiGeOp) lo=*bound;
                    else return reject(op,"unsupported scalar comparator");
                }
                clauses+="        _graph.range("+id(a)+","+std::to_string(lo)+"LL,"+std::to_string(hi)+"LL);\n";
            }
            clauses+="      }\n";
        }
        if (walk) {
            // Visit by identity in declaration order. Aliases and back
            // edges neither consume another draw nor publish twice.
            return "      std::vector<decltype(this)> _work{this};\n"
                   "      std::map<decltype(this),_GraphDraw<"+std::to_string(leaves.size())+">> _pending;\n"
                   "      for (size_t _i=0;_i<_work.size();++_i) {\n"
                   "        auto* _current=_work[_i];\n"
                   "        auto [_pos,_fresh]=_pending.try_emplace(_current);\n"
                   "        if (!_fresh) continue;\n"
                   "        auto& _graph=_pos->second;\n"+binds+clauses+
                   "        if (!_graph.prepare(_rng)) return false;\n"+enqueue+"      }\n"
                   "      for (const auto& _entry:_pending) _entry.second.publish();\n"
                   "      return true;\n";
        }
        if (!shape_domains(sequences)) return reject(call,"expected bounded independent sequence sizes");
        std::string check,sample,verify,commit;
        for (auto* a:type->arr_fields) {
            auto it=sequences.arrays.find(a);
            if (it==sequences.arrays.end()) return reject(call,"unbound array member");
            if (allowed_intervals(it->second.length).empty()) return "      return false;\n";
            sequence_code(a,it->second,check,sample,verify,commit);
        }
        // Graph solve is the last fallible operation before publishing
        // pending containers. The scalar solver commits only on success.
        return "      _GraphDraw<"+std::to_string(leaves.size())+"> _graph;\n"+binds+clauses+
               check+sample+verify+"      if (!_graph.solve(_rng)) return false;\n"+commit+"      return true;\n";
    }
