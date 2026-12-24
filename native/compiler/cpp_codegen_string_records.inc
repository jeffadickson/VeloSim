    // String records are values, never packed concatenations. Only use this
    // representation for a checked C# declaration. The owning class binds the
    // same nominal typespec on both its queue element and its input formal.
    static std::string string_record_type(Node* type) {
        return "std::array<std::string, "+std::to_string(lst(type,"Members").size())+">";
    }

    void bind_string_record(Node* decl,Arr* a) {
        for (auto* attr:lst(decl,"Attributes")) {
            if (attr->name()!="vfe.string_record.1" || a->elem_mixed_rec) continue;
            const auto fields=lst(a->ets,"Members");
            std::set<std::string> names;
            if (opts_.four_state || a->string_record || a->akind!=2 || a->bounded_queue || a->queue_limit ||
                !a->axes.empty() || fields.empty() || !a->ets || a->ets->object_type()!=OT::StructTypespec ||
                a->ets->get_field_bool("VpiPacked") || attr->get_field_string("VpiValue")!=std::to_string(fields.size())) {
                unsupported(decl,"invalid string record queue layout");
                return;
            }
            for (auto* field:fields) {
                auto* leaf=unwrap_ts(ref1(field,"Typespec"));
                if (!leaf || leaf->object_type()!=OT::StringTypespec || field->name().empty() ||
                    !names.emplace(field->name()).second || field->get_field_bool("VpiRandType") || ref1(field,"Default_value")) {
                    unsupported(decl,"invalid string record member");
                    return;
                }
            }
            a->string_record=a->ets;
        }
    }

    std::string string_record_value(Node* type,Node* value) {
        if (value->object_type()==OT::RefObj) {
            auto* src=resolve_ref(value).sig;
            if (src && src->string_record==type) return rd_raw(src);
        }
        auto fields=lst(type,"Members");
        auto items=lst(value,"Operands");
        auto attrs=lst(value,"Attributes");
        const int64_t op=value->object_type()==OT::Operation ? value->get_field_int("VpiOpType") : 0;
        // The front end puts the members of a typed pattern in declaration order.
        const bool typed=op==V::VpiAssignmentPatternOp;
        const bool positional=op==V::VpiConcatOp && attrs.size()==1 && attrs[0]->name()=="vfe.pattern.positional.1" &&
            attrs[0]->get_field_string("VpiValue")==std::to_string(items.size());
        if ((!typed && !positional) || items.size()!=fields.size()) {
            unsupported(value,"expected positional string record with "+std::to_string(fields.size())+" fields");
            return "{}";
        }
        // Brace initialization evaluates each item once, in declaration order.
        std::string result=string_record_type(type)+"{";
        for (auto* item:items) {
            if (!(item->object_type()==OT::Constant && item->get_field_string("VpiValue").starts_with("STRING:")) &&
                !is_str_expr(item)) {
                unsupported(item,"expected string record field");
                return "{}";
            }
            result+=gen_str_expr(item)+", ";
        }
        return result+"}";
    }

    // Render the object only when its entire visible layout is represented.
    // Preserve numeric handle conversions alongside %p and bind the receiver
    // once, so a function returning an object cannot execute twice.
    std::string string_record_object(Node* value,Cls* cls) {
        if (cls->base || !cls->fields.empty() || cls->arr_fields.empty() ||
            std::any_of(cls->arr_fields.begin(),cls->arr_fields.end(),
                [](auto* a){ return !a->string_record || a->static_prop; })) return {};
        std::string code="[&]() { const auto _obj="+gen_cls_expr(value,cls)+
            "; auto _arg=vsim_rt::FmtArg::u64(reinterpret_cast<uintptr_t>(_obj.get()),64,false); "
            "if (!_obj) { _arg.r=\"null\"; return _arg; } _arg.r=\"'{\"; ";
        bool first=true;
        for (auto* a:cls->arr_fields) {
            if (cur_rw_) cur_rw_->reads.insert(a->id);
            code+="_arg.r+=\""+std::string(first ? "" : ", ")+cstr(a->sv_name)+":'{\"; "
                "{ bool _first=true; for (const auto& _row:_obj->"+a->cpp+
                ") { if (!_first) _arg.r+=\", \"; _first=false; _arg.r+=\"'{\"; ";
            size_t index=0;
            for (auto* field:lst(a->string_record,"Members")) {
                code+="_arg.r+=\""+std::string(index ? ", " : "")+cstr(field->name())+
                    ":\"+vsim_rt::pattern_string(_row["+std::to_string(index)+"]); ";
                ++index;
            }
            code+="_arg.r+=\"}\"; } } _arg.r+=\"}\"; ";
            first=false;
        }
        return code+"_arg.r+=\"}\"; return _arg; }()";
    }

    struct StringMember {
        Arr* queue;
        Node* receiver;
        Node* index;
        size_t slot;
    };

    // Bind the receiver expression as well as the declaration. Objects of the
    // same class share a field descriptor but never the queue's live contents.
    std::optional<StringMember> string_member(Node* path) {
        auto chain=lst(path,"Path_elems");
        if (chain.size()!=2 || chain[0]->object_type()!=OT::BitSelect || chain[1]->object_type()!=OT::RefObj)
            return {};
        auto* base=ref1(chain[0],"Actual_group");
        auto* queue=resolve_arr_expr(base);
        if (!queue || !queue->string_record) return {};
        auto fields=lst(queue->string_record,"Members");
        auto* index=ref1(chain[0],"VpiIndex");
        for (size_t i=0; index && i<fields.size(); ++i)
            if (fields[i]->name()==chain[1]->name()) return StringMember{queue,base,index,i};
        unsupported(path,"unknown string record member "+chain[1]->name());
        return {};
    }

    std::string read_string_member(const StringMember& m) {
        if (cur_rw_) cur_rw_->reads.insert(m.queue->id);
        const auto receiver=arr_expr_cpp(m.receiver);
        return "vsim_seq_rd("+receiver+", "+as_i64(m.index)+")["+std::to_string(m.slot)+"]";
    }
