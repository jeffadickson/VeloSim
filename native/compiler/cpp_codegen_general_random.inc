// Draws for classes that the front end marks with vfe.general_draw.1. Each class lists its active
// random fields and its constraints for the solver in velosim_solver.hpp, and a draw gathers them
// from every object that takes part, so nested objects are solved together (18.5.8).
    std::unordered_map<Cls*,std::string> general_rules_;
    std::unordered_map<Cls*,std::string> general_fields_;
    std::unordered_map<Cls*,std::string> general_hooks_;
    std::unordered_map<Node*,std::string> receivers_; // Object of an inline constraint, by its variable.
    size_t general_serial_ = 0;

    bool general_class(const Cls* c) const {
        return c && c->node && (has_attr(c->node,"vfe.general_draw.1") || (chosen_ && chosen_->contains(c->node)));
    }

    // Classes whose specialized plan refused a draw.
    std::unordered_set<const Node*> refused_;
    void note_refusal(const Cls* c) { if (c && c->node && !general_class(c)) refused_.insert(c->node); }

    // The front end keeps the solver's form of a constraint next to the specialized one.
    std::unordered_map<const Node*,Node*> spares_;
    Node* spare(const Node* block) {
        if (spares_.empty())
            for (auto* term:db_.get_factory(OT::SysFuncCall)) if (term->name()=="vfe.c.spare") spares_.emplace(term->parent,term);
        const auto it=spares_.find(block);
        return it==spares_.end() ? nullptr : it->second;
    }
    std::span<Node* const> general_terms(Node* block) {
        if (!block) return {};
        if (has_attr(block,"vfe.general_constraint.1")) return lst(block,"Constraint_items");
        auto* terms=spare(block);
        return terms ? lst(terms,"Tf_call_args") : std::span<Node* const>{};
    }

    // Adds everything that is solved together with the refused classes. False if some constraint has no such form.
    // A finished model only has draws that stop the simulation, in classes of a package.
    bool choose_general(std::unordered_set<const Node*>& chosen, bool finished) {
        const auto extends=[](const Cls* c, const Cls* base) { for (;c;c=c->base) if (c==base) return true; return false; };
        std::vector<Cls*> queue;
        const auto family=[&](const Cls* base) {
            for (auto& entry:classes_)
                if (entry->node && extends(entry.get(),base) && chosen.insert(entry->node).second) queue.push_back(entry.get());
        };
        std::vector<std::pair<const Cls*,const Cls*>> handles;
        for (auto& entry:classes_) if (entry->node) {
            for (auto* f:entry->fields) if (f->vkind==3 && f->cls && random_kind(f->node)) handles.emplace_back(entry.get(),f->cls);
            for (auto* v:lst(entry->node,"Variables"))
                if (auto* a=v->object_type()==OT::ArrayVar && random_kind(v) ? entry->find_arr_field(v->name()) : nullptr; a && a->elem_cls)
                    handles.emplace_back(entry.get(),a->elem_cls);
        }
        const size_t before=chosen.size();
        for (auto& entry:classes_) if (entry->node && refused_.contains(entry->node) && (!finished || undrawn_.contains(entry.get()))) family(entry.get());
        while (!queue.empty()) {
            const auto* c=queue.back();
            queue.pop_back();
            for (auto* at=c;at;at=at->base)
                for (auto* block:lst(at->node,"Constraints"))
                    if (!has_attr(block,"vfe.general_constraint.1") && !spare(block)) return false;
            for (auto* at=c->base;at;at=at->base) if (!lst(at->node,"Constraints").empty()) family(at);
            for (const auto& [owner,child]:handles) {
                if (extends(c,owner)) family(child);
                else if (extends(c,child)) family(owner);
            }
        }
        return chosen.size()!=before;
    }

    static const char* solver() { return "vsim_solve::Solver::"; }

    // A path to storage, followed one step at a time from an object.
    struct RandomPlace {
        std::string expr;          // The scalar, or the container.
        Sig* sig = nullptr;
        Arr* arr = nullptr;
        Node* node = nullptr;      // Declaration of arr.
        Node* index = nullptr;     // Element of arr, or bit of the part.
        Node* range = nullptr;     // Part select of the value.
        int64_t low = 0;           // Declared index of the lowest bit.
        uint32_t w = 0, lo = 0;    // Width of the stored value, and the selected part.
        uint32_t part = 0;
        bool sgn = false, ok = false;
        bool random = false;       // Set even when the path is not supported, so that it is refused.
    };

    static bool random_kind(Node* v) {
        const auto kind=v ? v->get_field_int("VpiRandType") : 0;
        return kind==2 || kind==3;
    }

    // randomize(a, b) draws exactly the variables it lists, also those not declared rand (18.11).
    std::optional<std::unordered_set<Node*>> listed_;
    std::unordered_set<std::string> listed_names_;
    bool may_be_drawn(Node* v) {
        if (!listed_) {
            listed_.emplace();
            for (auto type:{OT::MethodFuncCall,OT::MethodTaskCall,OT::FuncCall,OT::TaskCall})
                for (auto* call:db_.get_factory(type)) if (call->name()=="randomize")
                    for (auto* arg:lst(call,"Tf_call_args")) {
                        if (auto* target=ref1(arg,"Actual_group")) listed_->insert(target);
                        else listed_names_.insert(std::string(arg->name()));
                    }
        }
        return v && (random_kind(v) || listed_->contains(v) || listed_names_.contains(std::string(v->name())));
    }

    static Node* array_node(Cls* c, Arr* a) {
        for (;c;c=c->base)
            for (auto* v:lst(c->node,"Variables"))
                if (v->object_type()==OT::ArrayVar && c->find_arr_field(v->name())==a) return v;
        return nullptr;
    }

    // The part select that a selection such as lanes[2][0] takes its bits from.
    static Node* part_of(Node* n) {
        const auto part=[](const Node* x) { return x->object_type()==OT::PartSelect || x->object_type()==OT::IndexedPartSelect; };
        if (n->object_type()!=OT::BitSelect && !part(n)) return nullptr;
        auto* inner=ref1(n,"Actual_group");
        return inner && part(inner) ? inner : nullptr;
    }

    static Node* selected_path(Node* n) {
        const auto kind=n->object_type();
        if (kind!=OT::BitSelect && kind!=OT::PartSelect && kind!=OT::IndexedPartSelect) return nullptr;
        auto* path=ref1(n,"Actual_group");
        return path && path->object_type()==OT::HierPath ? path : nullptr;
    }

    // The part of a scalar or packed structure that a path ends at. Step `at` names the variable, and outer selects bits of the last member.
    void place_in(RandomPlace& out, Sig* f, const std::string& expr, const std::vector<Node*>& steps, size_t at, Node* outer) {
        const auto part=[](const Node* step) { return step->object_type()==OT::PartSelect || step->object_type()==OT::IndexedPartSelect; };
        out.sig=f;
        out.expr=expr;
        out.w=out.part=f->w;
        out.sgn=f->sgn;
        auto* final=steps.back();
        if (outer) {
            if (final->object_type()!=OT::RefObj) return; // A bit of a bit.
            final=outer;
        }
        if (at+1==steps.size()) {
            // Bits are numbered from the right bound of one descending range.
            if (final->object_type()!=OT::RefObj && f->has_range && f->left_range<f->right_range) return;
            out.low=f->has_range ? f->right_range : 0;
        } else {
            const std::span<Node* const> rest(steps.data()+at+1,steps.size()-at-1);
            for (auto* member:rest) if (member!=steps.back() && member->object_type()!=OT::RefObj) return;
            if (!struct_slice(f->node->get_field_ref("Typespec"),rest,out.lo,out.part,out.sgn)) return;
            if (final->object_type()!=OT::RefObj && !zero_based(f->node->get_field_ref("Typespec"),rest)) return;
        }
        if (final->object_type()==OT::BitSelect) out.index=ref1(final,"VpiIndex");
        else if (part(final)) out.range=final;
        out.ok=true;
    }

    // Variables that std::randomize draws. The solver works on copies, which are stored if the draw succeeds.
    struct ScopeCopy { Sig* sig; Arr* arr; std::string name; };
    std::unordered_map<Node*,ScopeCopy> scope_copies_;
    bool solves_scope_=false;
    bool scope_place(RandomPlace& out, const std::vector<Node*>& steps, Node* outer) {
        const auto it=scope_copies_.find(ref1(steps[0],"Actual_group"));
        if (it==scope_copies_.end()) return false;
        const auto& [sig,arr,name]=it->second;
        out.random=true;
        if (sig) { place_in(out,sig,name,steps,0,outer); return true; }
        out.node=it->first;
        out.arr=arr;
        out.expr=name;
        out.w=out.part=arr->ew;
        out.sgn=arr->esgn;
        auto* step=steps.size()==1 ? outer ? outer : steps[0] : nullptr;
        if (!step || (step->object_type()!=OT::RefObj && step->object_type()!=OT::BitSelect)) return true;
        if (step->object_type()==OT::BitSelect) out.index=ref1(step,"VpiIndex");
        out.ok=true;
        return true;
    }

    RandomPlace random_place(Node* n) {
        RandomPlace out;
        const auto kind=n->object_type();
        const auto part=[](const Node* step) { return step->object_type()==OT::PartSelect || step->object_type()==OT::IndexedPartSelect; };
        if (kind!=OT::RefObj && kind!=OT::BitSelect && kind!=OT::HierPath && !part(n)) return out;
        if (auto* lane=part_of(n)) {
            out.random=random_place(lane).random;
            return out;
        }
        // `object.member[i]` can arrive as a selection whose operand is the whole path.
        Node* outer=selected_path(n) ? n : nullptr;
        auto steps=kind==OT::HierPath || outer ? path_elems(outer ? selected_path(n) : n) : std::vector<Node*>{n};
        // `(object.array)[i].member`: the first step can be a selection from a path of its own.
        for (unsigned depth=0;!steps.empty() && steps[0]->object_type()==OT::BitSelect && selected_path(steps[0]);++depth) {
            const auto inner=path_elems(selected_path(steps[0]));
            if (depth>64 || inner.empty() || inner.back()->object_type()!=OT::RefObj) return out;
            if (inner.back()->name()!=steps[0]->name()) return out;
            steps.insert(steps.begin(),inner.begin(),inner.end()-1);
        }
        if (steps.empty()) return out;
        if (!scope_copies_.empty() && scope_place(out,steps,outer)) return out;
        Cls* c=cur_cls_;
        std::string object="this->";
        size_t at=0;
        if (auto* target=ref1(steps[0],"Actual_group"); target && receivers_.contains(target)) {
            c=infer_cls(steps[0]);
            object=receivers_.at(target)+"->";
            at=1;
        } else if (steps[0]->name()=="this") at=1;
        else if (!c || (!c->find_field(steps[0]->name()) && !c->find_arr_field(steps[0]->name()))) {
            c=infer_cls(steps[0]);
            if (!c || steps.size()<2) return out;
            object=checked_instance(n,gen_cls_expr(steps[0]))+"->";
            at=1;
        } else if (auto ref=resolve_ref(steps[0]); ref.sig!=c->find_field(steps[0]->name()) ||
                   ref.arr!=c->find_arr_field(steps[0]->name())) return out; // A local hides the member.
        for (;c && at<steps.size();++at) {
            auto* step=steps[at];
            const bool last=at+1==steps.size();
            if (auto* a=c->find_arr_field(step->name())) {
                out.node=array_node(c,a);
                out.random=may_be_drawn(out.node);
                if (a->static_prop || !a->axes.empty() || !a->fixed_axes.empty() || a->akind==3) return out;
                out.arr=a;
                out.expr=object+a->cpp;
                out.w=a->ew;
                out.part=a->ew;
                out.sgn=a->esgn;
                if (last && outer) {
                    if (step->object_type()!=OT::RefObj) return out;
                    step=outer;
                }
                if (step->object_type()==OT::RefObj) { out.ok=last; return out; }
                if (step->object_type()!=OT::BitSelect) return out;
                out.index=ref1(step,"VpiIndex");
                if (last) { out.ok=!a->elem_cls && !a->elem_is_str && !a->elem_is_real; return out; }
                if (!a->elem_cls) return out;
                if (may_be_random(out.index)) { out.random=true; return out; }
                object=checked_instance(n,"vsim_solve::element("+out.expr+", "+as_i64(out.index)+" - "+std::to_string(a->lo)+")")+"->";
                c=a->elem_cls;
                out=RandomPlace{};
                continue;
            }
            auto* f=c->find_field(step->name());
            if (!f) return out;
            if (f->vkind!=3 || step->object_type()!=OT::RefObj) out.random=may_be_drawn(f->node);
            if (f->static_prop || (step->object_type()!=OT::RefObj && step->object_type()!=OT::BitSelect && !part(step))) return out;
            if (f->vkind==3 && !last) {
                object=checked_instance(n,object+f->cpp)+"->";
                c=f->cls;
                continue;
            }
            if (f->vkind) return out;
            place_in(out,f,object+f->cpp,steps,at,outer);
            return out;
        }
        return out;
    }

    // The type of a path in a general constraint. It can lead through elements that the ordinary resolvers do not follow.
    bool solving_=false;
    std::optional<SW> solved_place(Node* n) {
        if (!solving_) return {};
        const auto p=random_place(n);
        if (!p.ok && n->object_type()==OT::BitSelect && (part_of(n) || element_of(n))) return SW{1,false};
        if (!p.ok || p.range) return {};
        if (p.index && p.sig) return SW{1,false};
        if (p.arr && !p.index) return {};
        return SW{p.part,p.sgn};
    }

    // An ordinary expression inside a constraint. Its places are named if it is refused otherwise.
    std::string plain_value(Node* n, uint32_t w, bool s) {
        const size_t errors=res_.errors.size(), repeats=repeated_errors_;
        const auto forget=[&] {
            while (res_.errors.size()>errors) { errset_.erase(res_.errors.back()); res_.errors.pop_back(); }
        };
        const auto failed=[&] { return res_.errors.size()!=errors || repeated_errors_!=repeats; };
        auto value=gen(n,w,s);
        if (!failed()) return value;
        const std::vector<std::string> first(res_.errors.begin()+static_cast<std::ptrdiff_t>(errors),res_.errors.end());
        forget();
        repeated_errors_=repeats;
        // The item can be generated again with other names for the receiver and the loop variables.
        const size_t before=replaced_.size();
        bool changed=false;
        auto* named=name_places(n,ElementUse::read,0,changed);
        const bool usable=changed && !failed();
        self_memo_.clear();
        if (usable) value=gen(named,w,s);
        const bool done=usable && !failed();
        restore_design(before);
        self_memo_.clear();
        if (done) return value;
        forget();
        for (const auto& message:first) err(message);
        return value;
    }

    // Whether the last member of a path is a plain vector [n:0].
    bool zero_based(Node* type, std::span<Node* const> path) {
        for (auto* step:path) {
            type=unwrap_ts(type);
            if (!type) return false;
            Node* next=nullptr;
            for (auto* member:lst(type,"Members")) if (member->name()==step->name()) next=ref1(member,"Typespec");
            type=next;
        }
        type=unwrap_ts(type);
        if (!type) return false;
        const auto ranges=lst(type,"Ranges");
        if (ranges.size()!=1) return false;
        const auto left=parse_const(ref1(ranges[0],"Left_expr")),right=parse_const(ref1(ranges[0],"Right_expr"));
        return left.ok && right.ok && right.v()==0 && left.v()+1==static_cast<uint64_t>(ts_width(type));
    }

    // Whether the value can change during the draw. Anything else is an ordinary expression.
    bool may_be_random(Node* n, unsigned depth=0) {
        if (!n || too_deep(depth)) return false;
        switch (n->object_type()) {
            case OT::Constant: return false;
            case OT::RefObj: case OT::HierPath: case OT::BitSelect: case OT::PartSelect: case OT::IndexedPartSelect: {
                if (fold_iterator(n)) return true;
                if (random_place(n).random) return true;
                if (auto* path=selected_path(n); path && may_be_random(path,depth+1)) return true;
                if (auto* inner=ref1(n,"Actual_group"); inner && inner->object_type()==OT::BitSelect && may_be_random(inner,depth+1)) return true;
                const auto steps=n->object_type()==OT::HierPath ? path_elems(n) : std::vector<Node*>{n};
                for (auto* step:steps)
                    if (step->object_type()!=OT::RefObj && step->object_type()!=OT::HierPath)
                        for (const char* field:{"VpiIndex","Base_expr"}) if (may_be_random(ref1(step,field),depth+1)) return true;
                return false;
            }
            default: break;
        }
        for (const char* field:{"Operands","Tf_call_args"})
            for (auto* child:lst(n,field)) if (may_be_random(child,depth+1)) return true;
        for (const char* field:{"Prefix","Left_expr","Right_expr","With"})
            if (may_be_random(ref1(n,field),depth+1)) return true;
        return false;
    }

    std::string general_reject(Node* n, const std::string& why) {
        unsupported(n,"RAND_GENERAL: "+why);
        return std::string(solver())+"constant(0, 1)";
    }

    // The array element that a selection such as words[i][7:4] takes its bits from.
    Node* element_of(Node* n) {
        const auto kind=n->object_type();
        if (kind!=OT::BitSelect && kind!=OT::PartSelect && kind!=OT::IndexedPartSelect) return nullptr;
        auto* element=ref1(n,"Actual_group");
        if (!element || (element->object_type()!=OT::BitSelect && element->object_type()!=OT::HierPath)) return nullptr;
        const auto p=random_place(element);
        return p.ok && p.arr && p.index ? element : nullptr;
    }

    // Declared index of the lowest bit of an array's elements, which must be vectors with one descending range.
    std::optional<int64_t> element_low(Node* array) {
        const auto variables=lst(array,"Variables");
        auto* type=variables.empty() ? nullptr : unwrap_ts(ref1(variables[0],"Typespec"));
        if (!type) return {};
        const auto ranges=lst(type,"Ranges");
        if (ranges.empty() && lst(type,"Members").empty()) return 0;
        if (ranges.size()!=1) return {};
        const auto left=parse_const(ref1(ranges[0],"Left_expr")),right=parse_const(ref1(ranges[0],"Right_expr"));
        const auto top=static_cast<int64_t>(left.v()),bottom=static_cast<int64_t>(right.v());
        if (!left.ok || !right.ok || top<bottom) return {};
        return bottom;
    }

    static std::string width_text(uint32_t w) { return std::to_string(w); }

    std::string read_place(const RandomPlace& p, Node* n) {
        if (p.arr) {
            if (!p.index) return general_reject(n,"an array is used as a value");
            const auto w=width_text(p.w);
            if (!may_be_random(p.index))
                return "_s.element("+p.expr+", "+as_i64(p.index)+" - "+std::to_string(p.arr->lo)+", "+w+")";
            return "_s.element("+p.expr+", "+solve_value(p.index,32,self(p.index).s)+", "+std::to_string(p.arr->lo)+", "+w+")";
        }
        auto value="_s.read("+p.expr+", "+width_text(p.w)+")";
        if (p.lo || p.part!=p.w) value=std::string(solver())+"slice("+value+", "+std::to_string(p.lo)+", "+width_text(p.part)+")";
        return selected_bits(value,p.range,p.index,p.low,n);
    }

    // The bits that a part select or an index takes from a vector whose lowest bit has the index first.
    std::string selected_bits(const std::string& value, Node* range, Node* index, int64_t first, Node* n) {
        if (range) {
            Node* start=nullptr;
            std::string low;
            if (range->object_type()==OT::PartSelect) start=ref1(range,"Right_range") ? ref1(range,"Right_range") : ref1(range,"Right_expr");
            else start=ref1(range,"Base_expr");
            if (!start || may_be_random(start)) return general_reject(n,"a part select has a random or unknown position");
            low=as_i64(start)+" - "+std::to_string(first);
            const auto w=self(range).w;
            if (range->object_type()==OT::IndexedPartSelect && range->get_field_int("VpiIndexedPartSelectType")==V::VpiNegIndexed)
                low+=" - "+std::to_string(w-1);
            return std::string(solver())+"slice("+value+", "+low+", "+width_text(w)+")";
        }
        if (!index) return value;
        if (!may_be_random(index))
            return std::string(solver())+"slice("+value+", "+as_i64(index)+" - "+std::to_string(first)+", 1)";
        if (first) return general_reject(n,"a random index selects a bit of a vector that does not start at 0");
        return std::string(solver())+"slice(_s.shift("+value+", "+solve_value(index,32,self(index).s)+", false, false), 0, 1)";
    }

    std::string extended(const std::string& value, uint32_t from, uint32_t w, bool s) {
        return from==w ? value : std::string(solver())+"extend("+value+", "+width_text(w)+", "+(s ? "true" : "false")+")";
    }

    static bool condition_op(int64_t op) {
        switch (op) {
            case V::VpiEqOp: case V::VpiNeqOp: case V::VpiCaseEqOp: case V::VpiCaseNeqOp: case V::VpiWildEqOp: case V::VpiWildNeqOp:
            case V::VpiLtOp: case V::VpiLeOp: case V::VpiGtOp: case V::VpiGeOp: case V::VpiLogAndOp: case V::VpiLogOrOp:
            case V::VpiNotOp: case V::VpiInsideOp: case V::VpiImplyOp: case V::VpiUnaryAndOp: case V::VpiUnaryNandOp:
            case V::VpiUnaryOrOp: case V::VpiUnaryNorOp: case V::VpiUnaryXorOp: case V::VpiUnaryXNorOp: return true;
            default: return false;
        }
    }

    // The iterator of a with clause, while its method is being generated.
    static Node* fold_iterator(Node* n) {
        const auto kind=n->object_type();
        if (kind!=OT::RefObj && kind!=OT::BitSelect && kind!=OT::PartSelect && kind!=OT::IndexedPartSelect) return nullptr;
        auto* target=ref1(n,"Actual_group");
        return target && target->parent && target->parent->object_type()==OT::MethodFuncCall &&
            ref1(target->parent,"With") && !target->name().ends_with(".index") ? target : nullptr;
    }

    // sum, product, and, or, xor over the elements (7.12.3). Their number is known here.
    std::string solve_fold(Node* n, const RandomPlace& place, uint32_t w, bool s) {
        const std::string name(n->name());
        const char* step=name=="sum" ? "add" : name=="product" ? "mul" : name=="and" ? "bit_and" : name=="or" ? "bit_or" : name=="xor" ? "bit_xor" : nullptr;
        if (!step || !place.ok || !place.arr || place.index || !lst(n,"Tf_call_args").empty())
            return general_reject(n,"unsupported method of a random variable: "+name);
        const auto id=std::to_string(general_serial_++);
        auto* with=ref1(n,"With");
        std::unordered_set<Node*> seen;
        const std::function<void(Node*)> bind=[&](Node* at) {
            if (!at || !seen.insert(at).second) return;
            if (auto* target=ref1(at,"Actual_group"); target && target->parent==n) {
                const bool position=target->name().ends_with(".index");
                const auto cpp=(position ? "_fp" : "_fv")+id;
                if (auto it=sig_by_node_.find(target); it!=sig_by_node_.end()) it->second->cpp=cpp;
                else new_sig(target,cpp,position ? 32 : place.w,position || place.sgn,true);
            }
            for (const char* list:{"Operands","Path_elems","Tf_call_args"}) for (auto* child:lst(at,list)) bind(child);
            for (const char* one:{"VpiIndex","Left_range","Right_range","Base_expr","Width_expr","Prefix","With"}) bind(ref1(at,one));
        };
        bind(with);
        const auto shape=with ? self(with) : SW{place.w,place.sgn};
        const auto width=width_text(shape.w);
        const auto item=with ? solve_value(with,shape.w,shape.s) : "_fv"+id;
        const auto initial=std::string(solver())+(name=="and" ? "ones(" : name=="product" ? "constant(1ULL, " : "constant(0ULL, ")+width+")";
        return extended("[&]{ auto _fa"+id+" = "+initial+"; for (size_t _fi"+id+" = 0; _fi"+id+" < "+place.expr+
            ".size(); ++_fi"+id+") { const uint64_t _fp"+id+" = _fi"+id+" + "+std::to_string(place.arr->lo)+"; (void)_fp"+id+"; const auto _fv"+id+
            " = _s.read("+place.expr+"[_fi"+id+"], "+width_text(place.w)+"); (void)_fv"+id+"; _fa"+id+" = _s."+step+"(_fa"+id+", "+item+"); } return _fa"+id+"; }()",
            shape.w,w,s);
    }

    // The value at the width and signedness of its context, as gen does for ordinary expressions.
    std::string solve_value(Node* n, uint32_t w, bool s) {
        if (!n) return general_reject(n,"an expression is missing");
        if (!may_be_random(n)) return std::string(solver())+"constant("+plain_value(n,w,s)+", "+width_text(w)+")";
        const auto own=self(n);
        if (auto* iterator=fold_iterator(n)) {
            const auto& sig=*sig_by_node_.at(iterator);
            if (n->object_type()==OT::RefObj) return extended(sig.cpp,sig.w,w,s);
            auto* index=ref1(n,"VpiIndex");
            if (n->object_type()!=OT::BitSelect || !index || may_be_random(index)) return general_reject(n,"unsupported select of an iterator");
            return extended(std::string(solver())+"slice("+sig.cpp+", "+as_i64(index)+", 1)",1,w,s);
        }
        switch (n->object_type()) {
            case OT::RefObj: case OT::HierPath: case OT::BitSelect: case OT::PartSelect: case OT::IndexedPartSelect: {
                if (auto* element=element_of(n)) {
                    const auto p=random_place(element);
                    const auto first=element_low(p.node);
                    if (!first) return general_reject(n,"unsupported select of an array element");
                    const bool bit=n->object_type()==OT::BitSelect;
                    return extended(selected_bits(read_place(p,element),bit ? nullptr : n,bit ? ref1(n,"VpiIndex") : nullptr,*first,n),
                                    bit ? 1 : self(n).w,w,s);
                }
                if (auto* lane=part_of(n)) { // Its lowest bit is bit 0.
                    const bool bit=n->object_type()==OT::BitSelect;
                    return extended(selected_bits(solve_value(lane,self(lane).w,false),bit ? nullptr : n,bit ? ref1(n,"VpiIndex") : nullptr,0,n),
                                    bit ? 1 : self(n).w,w,s);
                }
                const auto p=random_place(n);
                if (!p.ok) return general_reject(n,"unsupported path to a random variable");
                return extended(read_place(p,n),p.range ? self(p.range).w : p.sig && p.index ? 1 : p.part,w,s);
            }
            case OT::SysFuncCall: {
                const auto args=lst(n,"Tf_call_args");
                const std::string name(n->name());
                if (args.size()==1 && (name=="$signed" || name=="$unsigned"))
                    return extended(solve_value(args[0],self(args[0]).w,self(args[0]).s),own.w,w,s);
                if (args.size()==1 && name=="$countones")
                    return extended("_s.count_ones("+solve_value(args[0],self(args[0]).w,false)+", 32)",32,w,s);
                if (args.size()==1 && (name=="$onehot" || name=="$onehot0"))
                    return std::string(solver())+"bit("+solve_test(n)+", "+width_text(w)+")";
                return general_reject(n,"unsupported function of a random variable: "+name);
            }
            case OT::MethodFuncCall: {
                const auto place=ref1(n,"Prefix") ? random_place(ref1(n,"Prefix")) : RandomPlace{};
                if (n->name()=="size" && place.ok && place.arr && !place.index && place.arr->akind)
                    return extended("_s.size("+place.expr+")",32,w,s);
                return solve_fold(n,place,w,s);
            }
            case OT::Operation: break;
            default: return general_reject(n,"unsupported expression of a random variable");
        }
        const auto op=n->get_field_int("VpiOpType");
        const auto args=lst(n,"Operands");
        if (condition_op(op)) return std::string(solver())+"bit("+solve_test(n)+", "+width_text(w)+")";
        const auto pair=[&](const char* call) {
            return "_s."+std::string(call)+"("+solve_value(args[0],w,s)+", "+solve_value(args[1],w,s);
        };
        if (args.size()==1) {
            if (op==V::VpiMinusOp) return "_s.negate("+solve_value(args[0],w,s)+")";
            if (op==V::VpiPlusOp) return solve_value(args[0],w,s);
            if (op==V::VpiBitNegOp) return std::string(solver())+"invert("+solve_value(args[0],w,s)+")";
            if (op==V::VpiCastOp) {
                const auto inner=self(args[0]);
                const auto wide=std::max(inner.w,own.w);
                auto value=solve_value(args[0],wide,inner.s);
                if (wide!=own.w) value=std::string(solver())+"slice("+value+", 0, "+width_text(own.w)+")";
                return extended(value,own.w,w,s);
            }
        }
        if (args.size()==2 && w>128 && (op==V::VpiMultOp || op==V::VpiDivOp || op==V::VpiModOp || op==V::VpiPowerOp) &&
            (op!=V::VpiMultOp || (may_be_random(args[0]) && may_be_random(args[1]))))
            return general_reject(n,"a product or quotient of random variables wider than 128 bits");
        if (args.size()==2) switch (op) {
            case V::VpiAddOp: return pair("add")+")";
            case V::VpiSubOp: return pair("sub")+")";
            case V::VpiMultOp: return pair("mul")+")";
            case V::VpiDivOp: return pair("divide")+", "+(s ? "true" : "false")+", false)";
            case V::VpiPowerOp: {
                const auto by=self(args[1]);
                if (by.w>32 || (may_be_random(args[0]) && may_be_random(args[1]) && by.w>8))
                    return general_reject(n,"a random base with a wide random exponent");
                return "_s.power("+solve_value(args[0],w,s)+", "+solve_value(args[1],by.w,by.s)+", "+(s ? "true" : "false")+", "+(by.s ? "true" : "false")+")";
            }
            case V::VpiModOp: return pair("divide")+", "+(s ? "true" : "false")+", true)";
            case V::VpiBitAndOp: return pair("bit_and")+")";
            case V::VpiBitOrOp: return pair("bit_or")+")";
            case V::VpiBitXorOp: return pair("bit_xor")+")";
            case V::VpiBitXNorOp: return std::string(solver())+"invert("+pair("bit_xor")+"))";
            case V::VpiLShiftOp: case V::VpiArithLShiftOp: case V::VpiRShiftOp: case V::VpiArithRShiftOp: {
                const bool left=op==V::VpiLShiftOp || op==V::VpiArithLShiftOp;
                return "_s.shift("+solve_value(args[0],w,s)+", "+solve_value(args[1],self(args[1]).w,false)+", "+
                       (left ? "true" : "false")+", "+(op==V::VpiArithRShiftOp && s ? "true" : "false")+")";
            }
            default: break;
        }
        if (op==V::VpiConditionOp && args.size()==3)
            return "_s.pick("+solve_test(args[0])+", "+solve_value(args[1],w,s)+", "+solve_value(args[2],w,s)+")";
        if (op==V::VpiConcatOp && !args.empty()) {
            std::string value;
            for (auto* part:args) {
                const auto item=solve_value(part,self(part).w,self(part).s);
                value=value.empty() ? item : std::string(solver())+"concat("+value+", "+item+")";
            }
            return extended(value,own.w,w,s);
        }
        return general_reject(n,"unsupported operator on a random variable");
    }

    // The condition as one literal of the solver.
    std::string solve_test(Node* n) {
        if (!n) return "vsim_solve::kTrue";
        const auto own=self(n);
        if (!may_be_random(n)) return "(("+nz(plain_value(n,own.w,own.s),own.w)+") ? vsim_solve::kTrue : vsim_solve::kFalse)";
        if (n->object_type()==OT::SysFuncCall && (n->name()=="$onehot" || n->name()=="$onehot0") && lst(n,"Tf_call_args").size()==1) {
            auto* arg=lst(n,"Tf_call_args")[0];
            const auto count="_s.count_ones("+solve_value(arg,self(arg).w,false)+", 24)";
            return n->name()=="$onehot" ? "_s.eq("+count+", "+solver()+"constant(1, 24))" :
                "_s.less("+count+", "+solver()+"constant(1, 24), false, true)";
        }
        const auto op=n->object_type()==OT::Operation ? n->get_field_int("VpiOpType") : 0;
        const auto args=n->object_type()==OT::Operation ? lst(n,"Operands") : std::span<Node* const>{};
        if (!condition_op(op)) return "_s.truth("+solve_value(n,own.w,own.s)+")";
        const auto flip=[](const std::string& test) { return "(("+test+") ^ 1)"; };
        const auto compare=[&](Node* a, Node* b, const char* call, std::string tail, bool swap=false) {
            const auto x=self(a),y=self(b);
            const auto w=std::max(x.w,y.w);
            const bool s=x.s && y.s;
            auto left=solve_value(a,w,s),right=solve_value(b,w,s);
            if (swap) std::swap(left,right);
            return "_s."+std::string(call)+"("+left+", "+right+(tail.empty() ? "" : ", "+std::string(s ? "true" : "false")+tail)+")";
        };
        const auto wildcard=[&](Node* a, Node* b) {
            if (b && b->object_type()==OT::Constant) {
                const auto k=parse_const(b);
                if (!k.ok || std::any_of(k.b4.begin(),k.b4.end(),[](auto x) { return x!=0; }))
                    return general_reject(b,"wildcard bits in a comparison"),std::string("vsim_solve::kTrue");
            }
            return compare(a,b,"eq","");
        };
        if (args.size()==1) switch (op) {
            case V::VpiNotOp: return flip(solve_test(args[0]));
            case V::VpiUnaryOrOp: return "_s.truth("+solve_value(args[0],self(args[0]).w,false)+")";
            case V::VpiUnaryNorOp: return flip("_s.truth("+solve_value(args[0],self(args[0]).w,false)+")");
            case V::VpiUnaryAndOp: case V::VpiUnaryNandOp: {
                const auto zero="_s.truth("+std::string(solver())+"invert("+solve_value(args[0],self(args[0]).w,false)+"))";
                return op==V::VpiUnaryAndOp ? flip(zero) : zero;
            }
            case V::VpiUnaryXorOp: return "_s.parity("+solve_value(args[0],self(args[0]).w,false)+")";
            case V::VpiUnaryXNorOp: return flip("_s.parity("+solve_value(args[0],self(args[0]).w,false)+")");
            default: break;
        }
        // A set with one item can arrive as `x ==? item`.
        const auto member=[&](Node* item) {
            const auto p=solved_list(item);
            if (!p.arr) return wildcard(args[0],item);
            const auto x=self(args[0]);
            const auto w=std::max(x.w,p.w);
            const bool s=x.s && p.sgn;
            return "_s.member("+solve_value(args[0],w,s)+", "+p.values+", "+width_text(p.w)+", "+(s ? "true" : "false")+")";
        };
        if (op==V::VpiInsideOp && args.size()>1) {
            std::string any="vsim_solve::kFalse";
            for (size_t i=1;i<args.size();++i) {
                std::string one;
                if (args[i]->object_type()==OT::Range) {
                    auto *lo=ref1(args[i],"Left_expr"),*hi=ref1(args[i],"Right_expr");
                    one="_s.both("+(lo ? compare(args[0],lo,"less",", true",true) : "vsim_solve::kTrue")+", "+
                        (hi ? compare(args[0],hi,"less",", true") : "vsim_solve::kTrue")+")";
                } else one=member(args[i]);
                any="_s.either("+any+", "+one+")";
            }
            return any;
        }
        if (args.size()==2) switch (op) {
            case V::VpiEqOp: case V::VpiCaseEqOp: return compare(args[0],args[1],"eq","");
            case V::VpiNeqOp: case V::VpiCaseNeqOp: return flip(compare(args[0],args[1],"eq",""));
            case V::VpiWildEqOp: return member(args[1]);
            case V::VpiWildNeqOp: return flip(wildcard(args[0],args[1]));
            case V::VpiLtOp: return compare(args[0],args[1],"less",", false");
            case V::VpiLeOp: return compare(args[0],args[1],"less",", true");
            case V::VpiGtOp: return compare(args[0],args[1],"less",", false",true);
            case V::VpiGeOp: return compare(args[0],args[1],"less",", true",true);
            case V::VpiLogAndOp: case V::VpiLogOrOp: case V::VpiImplyOp: {
                const bool all=op==V::VpiLogAndOp;
                auto left=solve_test(args[0]),right=solve_test(args[1]);
                if (op==V::VpiImplyOp) left=flip(left);
                // A side without random variables can decide alone. The other may then follow a null handle (18.5.13).
                const auto guarded=[&](const std::string& known, const std::string& other) {
                    return "([&] { const auto _k = "+known+"; return _k == vsim_solve::"+(all ? "kFalse" : "kTrue")+" ? _k : "+other+"; }())";
                };
                if (!may_be_random(args[0]) && right.find("_checked_instance(")!=std::string::npos) return guarded(left,right);
                if (!may_be_random(args[1]) && left.find("_checked_instance(")!=std::string::npos) return guarded(right,left);
                return std::string("_s.")+(all ? "both(" : "either(")+left+", "+right+")";
            }
            default: break;
        }
        general_reject(n,"unsupported condition on a random variable");
        return "vsim_solve::kTrue";
    }

    bool whole_array(Node* n) {
        const auto p=random_place(n);
        return p.ok && p.arr && !p.index;
    }

    // An array whose elements a rule lists: one of the object, or any other that no draw changes.
    struct SolvedList { Arr* arr=nullptr; std::string values; uint32_t w=0; bool sgn=false, drawn=false; };
    SolvedList solved_list(Node* n) {
        if (!n || (n->object_type()!=OT::RefObj && n->object_type()!=OT::HierPath && n->object_type()!=OT::BitSelect &&
                   n->object_type()!=OT::PartSelect && n->object_type()!=OT::IndexedPartSelect)) return {};
        if (const auto p=random_place(n); p.ok && p.arr && !p.index) return {p.arr,p.expr,p.w,p.sgn,p.random};
        else if (p.ok && p.arr && !p.arr->fixed_axes.size() && p.arr->axes.empty()) return {}; // One element.
        const auto [a,values]=member_values(n);
        if (!a) return {};
        if (may_be_random(n) || a->elem_is_str || a->elem_is_real || !a->ew) {
            general_reject(n,"unsupported array in a rule");
            return {};
        }
        return {a,values,a->ew,a->esgn,false};
    }

    // Elements exist only once the sizes are known.
    bool reads_element(Node* n, unsigned depth=0) {
        if (!n || too_deep(depth)) return false;
        const auto kind=n->object_type();
        if (kind==OT::RefObj || kind==OT::HierPath || kind==OT::BitSelect) {
            const auto p=random_place(n);
            return p.ok && p.arr && p.arr->akind && p.random;
        }
        if (kind==OT::MethodFuncCall && n->name()=="size") return false;
        for (const char* field:{"Operands","Tf_call_args"})
            for (auto* child:lst(n,field)) if (reads_element(child,depth+1)) return true;
        return kind==OT::MethodFuncCall && ref1(n,"Prefix") && reads_element(ref1(n,"Prefix"),depth+1);
    }

    // The rules of one block. A null handle in them makes the draw fail instead of stopping the simulation.
    std::string general_block(std::span<Node* const> items) {
        std::string text;
        general_items(items,"vsim_solve::kTrue",text,"        ");
        for (const std::string from:{"_g_top->_checked_instance(","_checked_instance("})
            for (size_t at=0;(at=text.find(from,at))!=std::string::npos;) text.replace(at,from.size(),"_s.instance(");
        return text;
    }

    void general_items(std::span<Node* const> items, const std::string& guard, std::string& out, const std::string& pad) {
        struct Solving { bool& flag; bool before; ~Solving() { flag=before; } } solving{solving_,std::exchange(solving_,true)};
        for (auto* item:items) {
            if (!item || item->object_type()!=OT::SysFuncCall || !item->name().starts_with("vfe.c.")) {
                general_reject(item,"a constraint has no general form");
                return;
            }
            const auto kind=item->name().substr(6);
            const auto args=lst(item,"Tf_call_args");
            if (kind=="receiver") continue;
            if (kind=="all") { general_items(args,guard,out,pad); continue; }
            if (kind=="expr" || kind=="soft") {
                out+=pad+(reads_element(args[0]) ? "if (!_s.sizing()) " : "")+"_s."+(kind=="expr" ? "hard(" : "soft(")+
                     guard+", "+solve_test(args[0])+");\n";
                continue;
            }
            if (kind=="if") {
                const auto id=std::to_string(general_serial_++);
                if (reads_element(args[0])) out+=pad+"if (!_s.sizing()) {\n"; else out+=pad+"{\n";
                out+=pad+"  const auto _c"+id+" = "+solve_test(args[0])+";\n";
                for (size_t i=1;i<args.size() && i<3;++i) {
                    const auto next="_g"+id+(i==1 ? "a" : "b");
                    out+=pad+"  if (const auto "+next+" = _s.both("+guard+", _c"+id+(i==1 ? "" : " ^ 1")+"); "+next+" != vsim_solve::kFalse) {\n";
                    general_items(args.subspan(i,1),next,out,pad+"    ");
                    out+=pad+"  }\n";
                }
                out+=pad+"}\n";
                continue;
            }
            if (kind=="each") {
                const auto p=solved_list(args[0]);
                auto* variable=ref1(args[1],"Actual_group");
                if (!p.arr || !variable) { general_reject(item,"unsupported foreach constraint"); return; }
                const auto name="_i"+std::to_string(general_serial_++);
                if (auto it=sig_by_node_.find(variable); it!=sig_by_node_.end()) it->second->cpp=name;
                else new_sig(variable,name,32,true,true);
                const auto count=p.arr->akind ? "("+p.values+").size()" : std::to_string(p.arr->depth);
                out+=pad+(p.arr->akind && p.drawn ? "if (!_s.sizing())\n"+pad : "")+"for (size_t "+name+"_at = 0; "+name+"_at < "+count+
                     "; ++"+name+"_at) {\n"+pad+"  const uint64_t "+name+" = static_cast<uint32_t>("+name+"_at + "+
                     std::to_string(p.arr->lo)+");\n"+pad+"  (void)"+name+";\n";
                general_items(args.subspan(2,1),guard,out,pad+"  ");
                out+=pad+"}\n";
                continue;
            }
            if (kind=="dist") {
                auto shape=self(args[0]);
                bool arrays=false;
                std::vector<SolvedList> lists(args.size());
                for (size_t i=1;i<args.size();++i) lists[i]=solved_list(lst(args[i],"Tf_call_args")[0]);
                for (size_t i=1;i<args.size();++i)
                    if (const auto& p=lists[i]; p.arr) {
                        if (args[i]->name()!="vfe.c.bin.each") { general_reject(args[i],"unsupported array in a dist"); return; }
                        shape.w=std::max(shape.w,p.w);
                        shape.s=shape.s && p.sgn;
                        arrays=true;
                    } else for (size_t k=0;k<2;++k) {
                        const auto end=self(lst(args[i],"Tf_call_args")[k]);
                        shape.w=std::max(shape.w,end.w);
                        shape.s=shape.s && end.s;
                    }
                std::string bins,extra;
                const auto list="_d"+std::to_string(general_serial_++);
                bool elements=reads_element(args[0]) || arrays;
                for (size_t i=1;i<args.size();++i) {
                    const auto bin=lst(args[i],"Tf_call_args");
                    if (may_be_random(bin[2])) { general_reject(bin[2],"a random weight"); return; }
                    if (const auto& p=lists[i]; p.arr) {
                        extra+=pad+"  for (const auto& _e : "+p.values+") { const auto _v = "+solver()+"extend(_s.read(_e, "+width_text(p.w)+"), "+
                               width_text(shape.w)+", "+(shape.s ? "true" : "false")+"); "+list+".push_back({_v, _v, "+
                               plain_value(bin[2],64,self(bin[2]).s)+", true}); }\n";
                        continue;
                    }
                    bins+=(bins.empty() ? "" : ", ")+std::string("{")+solve_value(bin[0],shape.w,shape.s)+", "+solve_value(bin[1],shape.w,shape.s)+
                          ", "+plain_value(bin[2],64,self(bin[2]).s)+", "+(args[i]->name()=="vfe.c.bin.each" ? "true" : "false")+"}";
                }
                const auto tail=std::string(", ")+(shape.s ? "true" : "false")+");\n";
                const auto call="_s.dist("+guard+", "+solve_value(args[0],shape.w,shape.s)+", ";
                if (arrays)
                    out+=pad+"if (!_s.sizing()) {\n"+pad+"  std::vector<vsim_solve::Weighted> "+list+"{"+bins+"};\n"+extra+
                         pad+"  "+call+"std::move("+list+")"+tail+pad+"}\n";
                else out+=pad+(elements ? "if (!_s.sizing()) " : "")+call+"{"+bins+"}"+tail;
                continue;
            }
            if (kind=="unique") {
                const auto list="_u"+std::to_string(general_serial_++);
                uint32_t w=1;
                bool elements=false, s=true;
                std::vector<SolvedList> lists;
                for (auto* arg:args) {
                    const auto& p=lists.emplace_back(solved_list(arg));
                    w=std::max(w,p.arr ? p.w : self(arg).w);
                    s=s && (p.arr ? p.sgn : self(arg).s);
                    elements=elements || p.arr || reads_element(arg);
                }
                out+=pad+(elements ? "if (!_s.sizing()) {\n" : "{\n")+pad+"  std::vector<vsim_solve::Val> "+list+";\n";
                for (size_t i=0;i<args.size();++i)
                    if (const auto& p=lists[i]; p.arr) {
                        out+=pad+"  for (const auto& _e : "+p.values+") "+list+".push_back("+solver()+"extend(_s.read(_e, "+width_text(p.w)+"), "+
                             width_text(w)+", "+(s ? "true" : "false")+"));\n";
                    } else out+=pad+"  "+list+".push_back("+solve_value(args[i],w,s)+");\n";
                out+=pad+"  _s.unique("+guard+", "+list+");\n"+pad+"}\n";
                continue;
            }
            if (kind=="order" && args.size()==2) {
                for (auto* first:lst(args[0],"Tf_call_args"))
                    for (auto* then:lst(args[1],"Tf_call_args")) {
                        const auto a=random_place(first),b=random_place(then);
                        if (!a.ok || !b.ok || !a.random || !b.random) { general_reject(item,"solve...before needs random variables"); return; }
                        const auto values=[&](const RandomPlace& p, Node* n) {
                            return p.arr && !p.index ? "_s.elements("+p.expr+", "+width_text(p.w)+")" : "{"+read_place(p,n)+"}";
                        };
                        out+=pad+(a.arr || b.arr ? "if (!_s.sizing()) " : "")+"_s.before("+values(a,first)+", "+values(b,then)+");\n";
                    }
                continue;
            }
            general_reject(item,"unknown constraint form "+kind);
            return;
        }
    }

    static std::string enum_labels(const std::vector<uint64_t>& values) {
        std::string out="{";
        for (auto v:values) out+=(out.size()>1 ? ", " : "")+std::to_string(v)+"ULL";
        return out+"}";
    }

    struct EnumLeaf { uint32_t lo, w; std::vector<uint64_t> names; };
    // The enumerated members of a structure. Members of a union share their bits, so they stay plain bits.
    void enum_leaves(Node* type, uint32_t low, std::vector<EnumLeaf>& out, unsigned depth=0) {
        type=unwrap_ts(type);
        if (!type || too_deep(depth)) return;
        if (type->object_type()==OT::EnumTypespec) {
            EnumLeaf leaf{low,static_cast<uint32_t>(std::max<int64_t>(ts_width(type),1)),{}};
            for (auto* label:lst(type,"Enum_consts")) if (auto k=enum_number(label,leaf.w,false)) leaf.names.push_back(static_cast<uint64_t>(*k));
            if (leaf.w<=62 && !leaf.names.empty()) out.push_back(std::move(leaf));
        } else if (type->object_type()==OT::StructTypespec) {
            const auto members=lst(type,"Members");
            for (size_t i=members.size();i-->0;) {
                enum_leaves(ref1(members[i],"Typespec"),low,out,depth+1);
                low+=static_cast<uint32_t>(std::max<int64_t>(ts_width(ref1(members[i],"Typespec")),1));
            }
        }
    }

    // One variable of a draw. A listed variable takes part whatever its rand_mode is.
    bool general_variable(Cls* owner, Node* v, Node* call, const std::string& object, bool listed,
                          std::string& fields, std::string& rules, std::string& hooks) {
        const auto rng=object.empty() ? std::string("_rng") : object+"_rng";
        const bool cyclic=v->get_field_int("VpiRandType")==3;
        if (auto* a=v->object_type()==OT::ArrayVar ? owner->find_arr_field(v->name()) : nullptr) {
            const auto on=listed ? std::string("true") : "_rand_enabled_"+a->cpp;
            const auto name=object+a->cpp;
            if (a->static_prop || cyclic || a->akind==3 || !a->axes.empty() || a->elem_is_str || a->elem_is_real ) {
                general_reject(v,"unsupported random array "+v->name());
                return false;
            }
            if (a->elem_cls) {
                if (!general_child(a->elem_cls,call)) return false;
                const auto visit="      if ("+on+") for (auto& _o : "+name+") if (_o) _o->";
                if (a->akind) fields+="      _s.length("+name+", "+on+");\n";
                fields+=visit+"_solve_fields(_s);\n";
                rules+=visit+"_solve_rules(_s);\n";
                hooks+=visit+"_solve_hook(_before, _seen);\n";
                return true;
            }
            fields+=general_array(a,v,name,on);
            return true;
        }
        auto* f=owner->find_field(v->name());
        if (!f || f->static_prop || (f->vkind && f->vkind!=3)) { general_reject(v,"unsupported random variable "+v->name()); return false; }
        const auto on=listed ? std::string("true") : "_rand_enabled_"+f->cpp;
        const auto name=object+f->cpp;
        if (f->vkind==3) {
            if (!f->cls || !general_child(f->cls,call)) return false;
            const auto visit="      if ("+on+" && "+name+") "+name+"->";
            fields+=visit+"_solve_fields(_s);\n";
            rules+=visit+"_solve_rules(_s);\n";
            hooks+=visit+"_solve_hook(_before, _seen);\n";
            return true;
        }
        return general_scalar(f,v,name,on,rng,object.empty() ? "this" : "&",cyclic ? ", &"+object+"_cycle_used_"+f->cpp : "",fields);
    }

    std::string general_array(Arr* a, Node* v, const std::string& name, const std::string& on) {
        std::vector<uint64_t> labels;
        if (auto element=lst(v,"Variables"); !element.empty() && element[0]->object_type()==OT::EnumVar)
            if (auto* type=unwrap_ts(ref1(element[0],"Typespec")))
                for (auto* label:lst(type,"Enum_consts")) if (auto k=enum_number(label,a->ew,false)) labels.push_back(static_cast<uint64_t>(*k));
        return "      _s.array("+name+", "+width_text(a->ew)+", "+(a->esgn ? "true" : "false")+", "+on+
               (labels.empty() ? "" : ", "+enum_labels(labels))+");\n";
    }

    // std::randomize with any constraint, or of variables that the plans don't take. No object, hooks or modes take part (18.12).
    std::string scope_general_call(Node* call) {
        const auto refuse=[&](const std::string& why) { unsupported(call,"RAND_SCOPE: "+why); return std::string("0ULL"); };
        if (!compat() || opts_.four_state || opts_.threads!=1) return refuse("requires single-thread two-state compatibility mode");
        auto* block=ref1(call,"With");
        if (block && !has_attr(block,"vfe.general_constraint.1") && !spare(block)) return refuse("the constraint has no general form");
        std::vector<Node*> targets;
        if (auto* first=ref1(call,"Prefix")) targets.push_back(first);
        if (call->name()!="vfe.std.guarded.1") for (auto* next:lst(call,"Tf_call_args")) targets.push_back(next);
        struct Restore { std::unordered_map<Node*,ScopeCopy>& copies; std::unordered_map<Node*,ScopeCopy> before; ~Restore() { copies=std::move(before); } }
            restore{scope_copies_,std::exchange(scope_copies_,{})};
        std::unordered_map<Node*,ScopeCopy> copies;
        std::string bind,fields,publish;
        for (auto* target:targets) {
            auto* declared=ref1(target,"Actual_group");
            if (target->object_type()!=OT::RefObj || !declared || copies.contains(declared)) return refuse("expected different names of variables");
            const auto found=resolve_ref(target);
            const auto name="_draw"+std::to_string(general_serial_++);
            if (auto* a=found.arr) {
                if (a->constant_storage || a->nba || a->static_prop || a->akind==3 || !a->axes.empty() || !a->fixed_axes.empty() || a->elem_cls || a->elem_is_str || a->elem_is_real || !a->ew)
                    return refuse("unsupported array "+declared->name());
                note_write(a->id);
                bind+="      auto "+name+" = "+acc_arr(a)+";\n";
                publish+="      "+acc_arr(a)+" = std::move("+name+");\n";
                fields+=general_array(a,declared,name,"true");
                copies.emplace(declared,ScopeCopy{nullptr,a,name});
                continue;
            }
            auto* s=found.sig;
            if (!s || !s->node || !s->w || s->vkind || s->is_net || s->forced || s->dir || s->nba || declared->get_field_bool("VpiConstantVariable"))
                return refuse("expected a writable integral variable");
            note_write(s->id);
            bind+="      "+stype(s->w)+" "+name+" = "+rd_raw(s)+";\n";
            publish+="      "+rd_raw(s)+" = "+name+";\n";
            if (!general_scalar(s,declared,name,"true","vsim_rt::sv_rng()","&","",fields)) return "0ULL";
            copies.emplace(declared,ScopeCopy{s,nullptr,name});
        }
        scope_copies_=std::move(copies);
        solves_scope_=true;
        const auto rules=block ? general_block(general_terms(block)) : std::string{};
        return "[&]() -> uint64_t {\n"+bind+"      if (!vsim_solve::draw(vsim_rt::sv_rng(), [&]([[maybe_unused]] auto& _s) {\n"+fields+
               "      }, [&]([[maybe_unused]] auto& _s) {\n"+rules+"      })) return 0ULL;\n"+publish+"      return 1ULL; }()";
    }

    // A scalar, or a packed structure whose enumerated members take their names. Cycle: the values a randc variable has used.
    bool general_scalar(Sig* f, Node* v, const std::string& name, const std::string& on, const std::string& rng,
                        const std::string& captures, const std::string& cycle, std::string& fields) {
        const bool cyclic=!cycle.empty();
        std::vector<EnumLeaf> leaves;
        if (f->enum_vals.empty()) enum_leaves(ref1(v,"Typespec"),0,leaves);
        // Two names of an enumeration cannot share a value (6.19).
        std::unordered_set<uint64_t> values;
        for (const auto& [value,label]:f->enum_vals)
            if (!values.insert(value & maskv(f->w)).second) { general_reject(v,"RAND_ENUM_VALUE: the names of an enumeration repeat a value"); return false; }
        if (f->w>64) {
            if (cyclic) { general_reject(v,"randc variable wider than 64 bits"); return false; }
            fields+="      if ("+on+") _s.wide("+name+", "+width_text(f->w)+", ["+captures+", &_f = "+name+"] { for (auto& _word : _f.w) _word = 0; for (unsigned _k = 0; _k < "+
                    std::to_string((f->w+63)/64)+"u; ++_k) _f.w[_k] = "+rng+"(); _f.norm();";
            for (const auto& leaf:leaves) {
                fields+=" { static constexpr uint64_t _names[]="+enum_labels(leaf.names)+"; const uint64_t _name = _names["+rng+"() % "+
                    std::to_string(leaf.names.size())+"]; for (unsigned _k = 0; _k < "+width_text(leaf.w)+"; ++_k) { auto& _word = _f.w[("+
                    width_text(leaf.lo)+" + _k) / 64]; const unsigned _at = ("+width_text(leaf.lo)+" + _k) % 64; "
                    "_word = (_word & ~(uint64_t{1} << _at)) | (((_name >> _k) & 1) << _at); } }";
            }
            fields+=" }";
            if (!leaves.empty()) {
                std::string places;
                for (const auto& leaf:leaves) places+=(places.empty() ? "{" : ", {")+width_text(leaf.lo)+", "+width_text(leaf.w)+", "+enum_labels(leaf.names)+"}";
                fields+=", {"+places+"}";
            }
            fields+=");\n";
            return true;
        }
        if (cyclic && f->w>16) { general_reject(v,"randc variable wider than 16 bits"); return false; }
        std::vector<uint64_t> labels;
        for (const auto& [value,label]:f->enum_vals) labels.push_back(value & maskv(f->w));
        fields+="      _s.field("+name+", "+width_text(f->w)+", "+(f->sgn ? "true" : "false")+", "+on+
                (labels.empty() && !cyclic ? "" : ", "+enum_labels(labels))+cycle+");\n";
        for (const auto& leaf:leaves)
            fields+="      if ("+on+") _s.labels("+solver()+"slice(_s.read("+name+", "+width_text(f->w)+"), "+width_text(leaf.lo)+", "+
                    width_text(leaf.w)+"), "+enum_labels(leaf.names)+");\n";
        return true;
    }

    // Prepares one class. Its rules are checked now, so that a refusal names the source line.
    bool prepare_general(Cls* c, Node* call) {
        if (general_rules_.contains(c)) return true;
        const size_t first=general_order_.size();
        general_rules_.emplace(c,"");
        general_order_.push_back(c);
        if (general_plan(c,call)) return true;
        // A second look at the same statement must find the refusal again, also in classes that reach this one.
        for (size_t i=first;i<general_order_.size();++i) general_rules_.erase(general_order_[i]);
        general_order_.resize(first);
        return false;
    }

    std::vector<Cls*> general_order_;
    std::string order_key(Node* n) {
        const auto p=random_place(n);
        if (!p.ok) return "";
        if (!p.arr || !p.index) return p.expr;
        const auto at=parse_const(p.index);
        return at.ok ? p.expr+"["+std::to_string(at.v())+"]" : "";
    }
    static bool cyclic(const std::map<std::string,std::set<std::string>>& later) {
        for (const auto& [start,unused]:later) {
            std::set<std::string> seen;
            std::vector<std::string> open{start};
            while (!open.empty()) {
                const auto it=later.find(open.back());
                open.pop_back();
                if (it==later.end()) continue;
                for (const auto& next:it->second) {
                    if (next==start) return true;
                    if (seen.insert(next).second) open.push_back(next);
                }
            }
        }
        return false;
    }

    bool general_plan(Cls* c, Node* call) {
        std::vector<Cls*> chain;
        for (auto* at=c;at;at=at->base) chain.insert(chain.begin(),at);
        std::string fields,rules,hooks;
        const size_t errors=res_.errors.size();
        for (auto* owner:chain) for (auto* v:lst(owner->node,"Variables"))
            if (random_kind(v) && !general_variable(owner,v,call,"",false,fields,rules,hooks)) return false;
        struct Restore {
            Gen& g; Cls* cls; Node* scope; Fn* fn;
            ~Restore() { g.cur_cls_=cls; g.cur_scope_=scope; g.cur_fn_=fn; }
        } restore{*this,cur_cls_,cur_scope_,cur_fn_};
        cur_fn_=nullptr;
        std::unordered_map<std::string,Node*> active; // A derived constraint replaces one of the same name.
        for (auto* owner:chain) for (auto* block:lst(owner->node,"Constraints")) active[block->name()]=block;
        std::map<std::string,std::set<std::string>> later; // solve...before over all constraints of the class.
        for (auto* owner:chain) {
            cur_cls_=owner;
            cur_scope_=owner->node;
            for (auto* block:lst(owner->node,"Constraints")) {
                if (active[block->name()]!=block) continue;
                if (!has_attr(block,"vfe.general_constraint.1") && !spare(block)) { general_reject(block,"constraint "+block->name()+" has no general form"); return false; }
                rules+="      if ("+rule_flag(block)+") {\n";
                rules+=general_block(general_terms(block));
                rules+="      }\n";
                for (auto* item:general_terms(block)) if (item->name()=="vfe.c.order" && lst(item,"Tf_call_args").size()==2) {
                    const auto sides=lst(item,"Tf_call_args");
                    for (auto* first:lst(sides[0],"Tf_call_args")) for (auto* then:lst(sides[1],"Tf_call_args")) {
                        const auto a=order_key(first),b=order_key(then);
                        if (!a.empty() && !b.empty()) later[a].insert(b);
                    }
                }
                if (cyclic(later)) { general_reject(block,"cyclic solve order"); return false; }
            }
        }
        if (res_.errors.size()!=errors) return false;
        general_fields_[c]=fields;
        general_hooks_[c]=hooks;
        general_rules_[c]=rules;
        return true;
    }

    bool general_child(Cls* c, Node* call) {
        if (c->is_interface || !general_class(c)) { general_reject(call,"random object of class "+c->sv_name+" has no general form"); return false; }
        return prepare_random(c,call);
    }

    static bool shared_rule(Node* block) { return block->get_field_int("VpiAllocScheme")==3 && !block->get_field_bool("VpiAutomatic"); }
    // Whether a constraint is on. All objects share the flag of a static constraint (18.5.11), which the model keeps.
    std::string rule_flag(Node* block, const std::string& receiver="") {
        for (auto& entry:classes_) if (entry->node==block->parent) {
            Cls* first=entry.get();
            for (Cls* at=first->base;at;at=at->base)
                for (auto* other:lst(at->node,"Constraints")) if (other->name()==block->name()) { first=at; block=other; }
            if (shared_rule(block)) return std::string(cur_cls_ ? "_g_top->" : "")+shared_flag(first,block);
        }
        return receiver+instance_flag(block);
    }
    static std::string instance_flag(Node* block) { return "_rule_on_"+member_identifier(block->name()); }
    static std::string shared_flag(Cls* c, Node* block) { return "_shared_rule_"+c->cpp+"_"+member_identifier(block->name()); }
    std::string shared_flags() {
        std::string out;
        std::unordered_set<Cls*> seen;
        for (auto* drawn:general_order_) for (auto* c=drawn;c && seen.insert(c).second;c=c->base)
            for (auto* block:lst(c->node,"Constraints"))
                if (shared_rule(block)) out+="  bool "+shared_flag(c,block)+" = true;\n";
        return out;
    }

    // The members that random_members adds to a class drawn this way.
    std::string general_members(Cls* c, std::string& mode) {
        std::string code;
        for (auto* v:lst(c->node,"Variables")) {
            if (!random_kind(v)) continue;
            auto* a=v->object_type()==OT::ArrayVar ? c->find_arr_field(v->name()) : nullptr;
            auto* f=a ? nullptr : c->find_field(v->name());
            if (!a && !f) continue;
            const auto& name=a ? a->cpp : f->cpp;
            code+="    bool _rand_enabled_"+name+" = true;\n";
            mode+="      _rand_enabled_"+name+" = on;\n";
            if (v->get_field_int("VpiRandType")==3) code+="    std::vector<bool> _cycle_used_"+name+";\n";
        }
        for (auto* block:lst(c->node,"Constraints"))
            if (!c->base || !general_rule(c->base,block->name())) code+="    bool "+instance_flag(block)+" = true;\n";
        const bool first=!c->base || !general_class(c->base);
        const auto tail=first ? std::string{} : std::string(" override");
        std::string flags,clear;
        struct Restore { Cls*& cls; Cls* before; ~Restore() { cls=before; } } restore{cur_cls_,std::exchange(cur_cls_,c)};
        for (auto* at=c;at;at=at->base) for (auto* block:lst(at->node,"Constraints"))
            if (!at->base || !general_rule(at->base,block->name())) flags+=(flags.empty() ? "" : ", ")+rule_flag(block);
        for (auto* at=c;at;at=at->base) for (auto* v:lst(at->node,"Variables")) if (v->get_field_int("VpiRandType")==3) if (auto* f=at->find_field(v->name()))
            clear+=" _cycle_used_"+f->cpp+".clear();";
        // A randc variable starts a new permutation when its constraints change (18.4.2).
        const bool restarts=!clear.empty() && !flags.empty();
        if (restarts)
            code+="    std::vector<bool> _cycle_rules_"+c->cpp+";\n    void _restart_"+c->cpp+"() {\n      std::vector<bool> _now{"+flags+"};\n"
                  "      if (_now != _cycle_rules_"+c->cpp+") {"+clear+" }\n      _cycle_rules_"+c->cpp+" = std::move(_now);\n    }\n";
        code+="    virtual void _solve_fields(vsim_solve::Solver& _s)"+tail+" {\n      if (!_s.visit(this)) return;\n"+(restarts ? "      _restart_"+c->cpp+"();\n" : "")+general_fields_[c]+"    }\n"
              "    virtual void _solve_rules(vsim_solve::Solver& _s)"+tail+" {\n      if (!_s.visited(this) || !_s.enter(this)) return;\n"+general_rules_[c]+"    }\n"
              "    virtual void _solve_hook(bool _before, std::unordered_set<const void*>& _seen)"+tail+" {\n"
              "      if (!_seen.insert(this).second) return;\n      if (_before) m_pre_randomize();\n"+general_hooks_[c]+
              "      if (!_before) m_post_randomize();\n    }\n";
        if (first) code+=
              "    template <class _Rules> int _solve_with(_Rules _rules) {\n"
              "      _pre_tree();\n"
              "      if (!vsim_solve::draw(_rng, [this](auto& _s) { _solve_fields(_s); }, [&](auto& _s) { _solve_rules(_s); _rules(_s); })) return 0;\n"
              "      _post_tree();\n      return 1;\n    }\n"
              "    template <class _Fields, class _Rules, class _Hooks> int _solve_listed(_Fields _fields, _Rules _rules, _Hooks _hooks) {\n"
              "      std::unordered_set<const void*> _first, _last;\n      m_pre_randomize();\n      _hooks(true, _first);\n"
              "      if (!vsim_solve::draw(_rng, [&](auto& _s) { _s.visit(dynamic_cast<const void*>(this)); _fields(_s); }, [&](auto& _s) { _solve_rules(_s); _rules(_s); })) return 0;\n"
              "      m_post_randomize();\n      _hooks(false, _last);\n      return 1;\n    }\n";
        code+="    void _pre_tree() override_if_derived { std::unordered_set<const void*> _seen; _solve_hook(true, _seen); }\n"
              "    void _post_tree() override_if_derived { std::unordered_set<const void*> _seen; _solve_hook(false, _seen); }\n";
        for (size_t at;(at=code.find("override_if_derived"))!=std::string::npos;) code.replace(at,19,c->base ? "override" : "");
        if (!c->base) for (const char* name:{"void _pre_tree()","void _post_tree()"}) code.insert(code.find(name),"virtual ");
        return code;
    }

    static Node* general_rule(Cls* c, const std::string& name) {
        for (;c;c=c->base) for (auto* block:lst(c->node,"Constraints")) if (block->name()==name) return block;
        return nullptr;
    }

    static std::string general_draw() {
        return "      return vsim_solve::draw(_rng, [this](auto& _s) { _solve_fields(_s); }, [this](auto& _s) { _solve_rules(_s); }) != 0;\n";
    }

    // The inline constraint is evaluated in the caller, where its other names belong.
    std::string general_call(Node* call, Cls* type, const std::string& receiver, Node* block, std::span<Node* const> listed, bool check) {
        const auto items=general_terms(block);
        auto* declared=items.empty() || items[0]->name()!="vfe.c.receiver" ? nullptr : ref1(lst(items[0],"Tf_call_args")[0],"Actual_group");
        if (block && !declared) { general_reject(call,"inline constraint has no general form"); return "0ULL"; }
        const auto name="_receiver"+std::to_string(general_serial_++);
        std::string fields,rules,hooks;
        for (auto* item:listed) {
            Cls* owner=type;
            Node* variable=nullptr;
            for (;owner && !variable;owner=variable ? owner : owner->base)
                for (auto* v:lst(owner->node,"Variables")) if (v->name()==item->name()) variable=v;
            if (item->object_type()!=OT::RefObj || !variable) { general_reject(item,"randomize takes names of the object's own variables"); return "0ULL"; }
            if (!general_variable(owner,variable,call,name+"->",true,fields,rules,hooks)) return "0ULL";
        }
        if (declared) {
            if (auto it=sig_by_node_.find(declared); it!=sig_by_node_.end()) it->second->cpp=name;
            else {
                auto* object=new_sig(declared,name,64,false,true);
                object->vkind=3;
                object->cls=type;
            }
            receivers_[declared]=name;
        }
        rules+=general_block(items);
        const auto lambda=[](const std::string& arguments, const std::string& body) { return "[&]("+arguments+") {\n"+body+"      }"; };
        const std::string solver_argument="[[maybe_unused]] vsim_solve::Solver& _s";
        return "[&]() -> uint64_t {\n      const auto "+name+" = std::static_pointer_cast<"+type->cpp+">("+receiver+"shared_from_this());\n"
               "      return static_cast<uint64_t>("+name+"->"+(listed.empty() && !check ? "_solve_with(" :
                   "_solve_listed("+lambda(solver_argument,fields)+", ")+lambda(solver_argument,rules)+
               (listed.empty() && !check ? "" : ", "+lambda("[[maybe_unused]] bool _before, [[maybe_unused]] std::unordered_set<const void*>& _seen",hooks))+"));\n    }()";
    }

    // constraint_mode on one constraint or on all of them (18.9).
    std::optional<std::string> general_mode(Cls* owner, const std::string& receiver, const std::string& name, Node* argument) {
        auto* block=general_rule(owner,name);
        if (!block) return std::nullopt;
        const auto flag=rule_flag(block,receiver);
        if (!argument) return "static_cast<uint64_t>("+flag+")";
        return "("+flag+" = ((" + gen(argument,32,false)+") & 1ULL) != 0)";
    }
