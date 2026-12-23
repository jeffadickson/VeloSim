    // A power-of-two divisor is context-sized by the dividend. The
    // shift amount is self determined. Keep it out of the address mask.
    bool collect_alignment(Node* block,Cls* scope,Cls* dynamic,Domains& d) {
        if (d.address || !block->get_field_bool("VpiIsConstraintEnabled")) return false;
        auto items=lst(block,"Constraint_items");
        if (items.size()!=1) return false;
        auto operation=[](Node* n,int kind) {
            return n && n->object_type()==OT::Operation && n->get_field_int("VpiOpType")==kind;
        };
        auto field=[&](Node* ref)->Sig* {
            if (!ref || ref->object_type()!=OT::RefObj || ref1(ref,"Actual_group")) return nullptr;
            auto* f=scope->find_field(ref->name());
            return f && f==dynamic->find_field(ref->name()) && !f->static_prop &&
                !f->vkind && f->node && f->node->get_field_int("VpiRandType")==2 ? f : nullptr;
        };
        auto* eq=items.front();
        if (operation(eq,V::VpiImplyOp)) {
            auto terms=lst(eq,"Operands");
            if (terms.size()!=2 || !operation(terms[0],V::VpiInsideOp)) return false;
            auto labels=lst(terms[0],"Operands");
            if (labels.size()<2 || !(d.selector=field(labels[0]))) return false;
            auto* type=enum_type(d.selector);
            if (!type) return false;
            auto members=lst(type,"Enum_consts");
            for (auto* ref:labels.subspan(1)) {
                auto* label=ref1(ref,"Actual_group");
                if (!label || label->name()!=ref->name() ||
                    std::find(members.begin(),members.end(),label)==members.end()) return false;
                auto value=enum_number(label,d.selector);
                if (!value) return false;
                d.guard_labels.emplace_back(*value,*value);
            }
            eq=terms[1];
        }
        if (!operation(eq,V::VpiEqOp)) return false;
        auto sides=lst(eq,"Operands");
        if (sides.size()!=2 || interval_bound(sides[1])!=0 || !operation(sides[0],V::VpiModOp)) return false;
        auto div=lst(sides[0],"Operands");
        if (div.size()!=2 || !(d.address=field(div[0])) || d.address->sgn || d.address==d.selector ||
            d.address->w<32 || d.address->w>64 || !operation(div[1],V::VpiLShiftOp)) return false;
        auto shift=lst(div[1],"Operands");
        if (shift.size()!=2 || interval_bound(shift[0])!=1) return false;
        if (auto k=interval_bound(shift[1])) {
            if (*k<0 || *k>=d.address->w) return false;
            d.shift_literal=static_cast<unsigned>(*k);
            return true;
        }
        d.amount=field(shift[1]);
        return d.amount && d.amount!=d.address && !enum_type(d.amount) && !d.amount->sgn && d.amount->w>0 && d.amount->w<=6 &&
               maskv(d.amount->w)<d.address->w && d.amount!=d.selector;
    }

    // Enumerate only guard and shift choices. This preserves feasibility
    // when the address is frozen, without enumerating wide addresses.
    std::string alignment_draw(Cls* c,const Domains& d) {
        auto reject=[&](){
            unsupported(d.invocation,"RAND_ALIGNMENT: unsupported dependent field or shape");
            return std::string{};
        };
        if (c->base || d.array_terms || !d.order.empty() || !d.order_bounds.empty() || !d.captures.empty() ||
            d.distributed || !d.solve_order.empty() || !d.arrays.empty() || !d.wide.empty() ||
            d.handles || d.scalars.contains(d.address)) return reject();
        for (auto* f:c->fields)
            if (f->node->get_field_int("VpiRandType")==2 && f!=d.address && f!=d.selector && f!=d.amount)
                return reject();
        const auto name=d.address->cpp;
        auto domain=[&](Sig* f) {
            auto it=d.scalars.find(f);
            return it==d.scalars.end() ? integral_domain(f->w,f->sgn) : it->second;
        };
        std::string body="      std::vector<std::pair<int64_t,unsigned>> _choices;\n";
        std::string condition="true", assign;
        if (d.selector) {
            auto* f=d.selector;
            auto it=d.enum_values.find(f);
            if (it==d.enum_values.end() || it->second.empty() || it->second.size()>256) return reject();
            auto ranges=allowed_intervals(domain(f));
            body+="      const int64_t _old_label="+(f->sgn ? "vsim_sext("+f->cpp+","+std::to_string(f->w)+")" :
                   "static_cast<int64_t>("+f->cpp+")")+";\n";
            body+="      int _index=0;\n      for (int64_t _label : std::array<int64_t,"+std::to_string(it->second.size()+1)+">{_old_label";
            for (auto [value,unused]:it->second) body+=","+std::to_string(value)+"LL";
            body+="}) {\n        if ((_index++==0)==_rand_enabled_"+f->cpp+") continue;\n        if (!"+contains_value(ranges,"_label")+") continue;\n";
            // Append the old selector only for a disabled field. An active
            // selector must have exactly one entry per declared value.
            condition=contains_value(d.guard_labels,"_label");
            assign+="      if (_rand_enabled_"+f->cpp+") "+f->cpp+"=static_cast<"+stype(f->w)+">(_label);\n";
        } else body+="      { const int64_t _label=0;\n";
        if (auto* f=d.amount) {
            auto choices=allowed_intervals(domain(f));
            body+="        for (unsigned _k=0; _k<="+std::to_string(maskv(f->w))+"; ++_k) {\n"
                  "          if ((!_rand_enabled_"+f->cpp+" && _k!="+f->cpp+") || !"+
                  contains_value(choices,"_k")+") continue;\n";
            assign+="      if (_rand_enabled_"+f->cpp+") "+f->cpp+"=static_cast<"+stype(f->w)+">(_k);\n";
        } else body+="        { const unsigned _k="+std::to_string(d.shift_literal)+";\n";
        body+="          if (_rand_enabled_"+name+" || !("+condition+") || ("+name+" % (1ULL<<_k))==0)\n"
              "            _choices.emplace_back(_label,_k);\n        }\n      }\n"
              "      if (_choices.empty()) return false;\n"
              "      const auto [_label,_k]=_choices[std::uniform_int_distribution<size_t>(0,_choices.size()-1)(_rng)];\n"
              "      const bool _align="+condition+";\n"
              "      const uint64_t _modulus=1ULL<<_k;\n"
              "      const uint64_t _address=_rand_enabled_"+name+" ? ((_rng() & "+lit(maskv(d.address->w))+
              ") & ~(_align ? _modulus-1 : 0ULL)) : "+name+";\n"
              "      if (_align && _address%_modulus!=0) return false;\n"
              "      if (_rand_enabled_"+name+") "+name+"=static_cast<"+stype(d.address->w)+">(_address);\n";
        return body+assign+"      return true;\n";
    }
